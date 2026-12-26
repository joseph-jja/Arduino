// Adafruit KB2040 (RP2040) - LX200-style USB Serial (CDC) LED Ring Controller
// Arduino IDE: Board = "Adafruit KB2040", USB Stack = "Adafruit TinyUSB"
// Library: "Adafruit NeoPixel"
//
// Framing:
//   Commands:  :<CMD><ARGS>#   (newlines/CR ignored)
//   Responses: <STATUS><PAYLOAD>:  (2-char prefix: OK or ER, always ends with ':')
//
// Supported commands:
//   :OFF#              -> turns ring off, replies "OKOFF:"
//   :BRTxxx#           -> sets brightness cap 000..255 (clamped to MAX_BRIGHT), replies "OKBRTxxx:"
//   :REDxxx#           -> sets red 000..255, replies "OKREDxxx:"
//   :GRNxxx#           -> sets green 000..255, replies "OKGRNxxx:"
//   :BLUxxx#           -> sets blue 000..255, replies "OKBLUxxx:"
//   :WHTxxx#           -> sets R=G=B=xxx, replies "OKWHTxxx:"
//   :RGBxxxyyyzzz#     -> sets R, G, B (3 digits each, 000..255), replies "OKRGBxxxyyyzzz:"
//
// Success responses: 
// OKOFF#  OKBRT077#  OKRED064#  OKGRN064#  OKBLU064#  OKWHT064#  OKRGB010080255#
// 
// Error responses:
//   ERSHORT#  ERLEN#  ERARG#  ERCMD#  EROVF#

#include <Adafruit_NeoPixel.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static const uint8_t  LED_PIN    = 2;     // KB2040 D2 (GPIO 2) -> 330-470 ohm -> DIN
static const uint16_t LED_COUNT  = 8;     // 27mm OD / 12mm ID ring
static const uint8_t  MAX_BRIGHT = 77;    // ~30% safety cap for USB/Pi power

Adafruit_NeoPixel ring(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

static uint8_t global_cap = MAX_BRIGHT;
static uint8_t cur_r = 0, cur_g = 0, cur_b = 0;

static void apply_ring() {
  uint8_t r = (uint16_t)cur_r * global_cap / 255;
  uint8_t g = (uint16_t)cur_g * global_cap / 255;
  uint8_t b = (uint16_t)cur_b * global_cap / 255;

  for (uint16_t i = 0; i < LED_COUNT; i++) {
    ring.setPixelColor(i, ring.Color(r, g, b));
  }
  ring.show();
}

static bool parse_u8_3(const char *p, uint8_t &out) {
  for (int i = 0; i < 3; i++) {
    if (!isdigit((unsigned char)p[i])) return false;
  }
  char tmp[4] = { p[0], p[1], p[2], '\0' };
  long v = strtol(tmp, nullptr, 10);
  if (v < 0 || v > 255) return false;
  out = (uint8_t)v;
  return true;
}

static void send_ok_u8(const char *cmd, uint8_t val) {
  char out[24];
  snprintf(out, sizeof(out), "OK%s%03u#", cmd, (unsigned)val);
  Serial.print(out);
}

static void handle_frame(const char *frame) {
  size_t n = strlen(frame);
  if (n < 3) {
    Serial.print("ERSHORT#");
    return;
  }

  char cmd[4] = { frame[0], frame[1], frame[2], '\0' };
  const char *args = frame + 3;
  size_t arg_len = n - 3;

  if (strcmp(cmd, "OFF") == 0) {
    if (arg_len != 0) { Serial.print("ERLEN#"); return; }
    cur_r = cur_g = cur_b = 0;
    apply_ring();
    Serial.print("OKOFF#");
    return;
  }

  if (strcmp(cmd, "BRT") == 0) {
    uint8_t val = 0;
    if (arg_len != 3 || !parse_u8_3(args, val)) { Serial.print("ERARG#"); return; }
    global_cap = (val > MAX_BRIGHT) ? MAX_BRIGHT : val;
    apply_ring();
    send_ok_u8("BRT", global_cap);
    return;
  }

  if (strcmp(cmd, "RED") == 0) {
    uint8_t val = 0;
    if (arg_len != 3 || !parse_u8_3(args, val)) { Serial.print("ERARG#"); return; }
    cur_r = val;
    apply_ring();
    send_ok_u8("RED", cur_r);
    return;
  }

  if (strcmp(cmd, "GRN") == 0) {
    uint8_t val = 0;
    if (arg_len != 3 || !parse_u8_3(args, val)) { Serial.print("ERARG#"); return; }
    cur_g = val;
    apply_ring();
    send_ok_u8("GRN", cur_g);
    return;
  }

  if (strcmp(cmd, "BLU") == 0) {
    uint8_t val = 0;
    if (arg_len != 3 || !parse_u8_3(args, val)) { Serial.print("ERARG#"); return; }
    cur_b = val;
    apply_ring();
    send_ok_u8("BLU", cur_b);
    return;
  }

  if (strcmp(cmd, "WHT") == 0) {
    uint8_t val = 0;
    if (arg_len != 3 || !parse_u8_3(args, val)) { Serial.print("ERARG#"); return; }
    cur_r = cur_g = cur_b = val;
    apply_ring();
    send_ok_u8("WHT", val);
    return;
  }

  if (strcmp(cmd, "RGB") == 0) {
    uint8_t r = 0, g = 0, b = 0;
    if (arg_len != 9 || !parse_u8_3(args, r) || !parse_u8_3(args + 3, g) || !parse_u8_3(args + 6, b)) {
      Serial.print("ERARG#");
      return;
    }
    cur_r = r; cur_g = g; cur_b = b;
    apply_ring();
    char out[32];
    snprintf(out, sizeof(out), "OKRGB%03u%03u%03u#", (unsigned)r, (unsigned)g, (unsigned)b);
    Serial.print(out);
    return;
  }

  Serial.print("ERCMD#");
}

void setup() {
  Serial.begin(115200);
  ring.begin();
  ring.clear();
  ring.show();
}

void loop() {
  static char buf[32];
  static size_t len = 0;
  static bool in_frame = false;

  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r' || c == '\n') continue;

    if (c == ':') {
      in_frame = true;
      len = 0;
      continue;
    }

    if (!in_frame) continue;

    if (c == '#') {
      buf[len] = '\0';
      handle_frame(buf);
      in_frame = false;
      len = 0;
    } else if (len < sizeof(buf) - 1) {
      buf[len++] = c;
    } else {
      in_frame = false;
      len = 0;
      Serial.print("EROVF#");
    }
  }
}
