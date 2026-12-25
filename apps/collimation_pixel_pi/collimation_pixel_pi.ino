// Adafruit KB2040 (RP2040) - USB Serial (CDC) controller for 8-LED WS2812B ring
// Arduino IDE: Board = "Adafruit KB2040", USB Stack = "Adafruit TinyUSB"
// Library: "Adafruit NeoPixel"
//
// Wiring:
//   KB2040 RAW  -> LED Ring 5V (via 500mA fuse/diode by default)
//   KB2040 G    -> LED Ring GND
//   KB2040 D2   -> 330-470 ohm resistor -> LED Ring DIN
//
// Serial commands (newline-terminated):
//   OFF
//   RED <0-255>
//   GREEN <0-255>
//   BLUE <0-255>
//   WHITE <0-255>
//   RGB <r> <g> <b>          (values 0-255)
//   BRIGHT <0-255>           (global cap, e.g. 64 for ~25% max)

#include <Adafruit_NeoPixel.h>

static const uint8_t  LED_PIN    = 2;     // KB2040 D2 (GPIO 2)
static const uint16_t LED_COUNT  = 8;     // 27mm OD / 12mm ID ring
static const uint8_t  MAX_BRIGHT = 77;    // ~30% cap to protect USB/Pi power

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

static uint8_t clamp_u8(long v) {
  if (v < 0) return 0;
  if (v > 255) return 255;
  return (uint8_t)v;
}

static void handle_command(char *line) {
  while (*line == ' ' || *line == '\t') line++;
  if (*line == '\0') return;

  if (strncasecmp(line, "OFF", 3) == 0) {
    cur_r = cur_g = cur_b = 0;
    apply_ring();
    Serial.println("OK OFF");
    return;
  }

  if (strncasecmp(line, "BRIGHT ", 7) == 0) {
    long v = strtol(line + 7, nullptr, 10);
    global_cap = clamp_u8(v);
    if (global_cap > MAX_BRIGHT) global_cap = MAX_BRIGHT;
    apply_ring();
    Serial.print("OK BRIGHT ");
    Serial.println(global_cap);
    return;
  }

  if (strncasecmp(line, "RED ", 4) == 0) {
    cur_r = clamp_u8(strtol(line + 4, nullptr, 10));
    cur_g = 0; cur_b = 0;
    apply_ring();
    Serial.println("OK RED");
    return;
  }

  if (strncasecmp(line, "GREEN ", 6) == 0) {
    cur_g = clamp_u8(strtol(line + 6, nullptr, 10));
    cur_r = 0; cur_b = 0;
    apply_ring();
    Serial.println("OK GREEN");
    return;
  }

  if (strncasecmp(line, "BLUE ", 5) == 0) {
    cur_b = clamp_u8(strtol(line + 5, nullptr, 10));
    cur_r = 0; cur_g = 0;
    apply_ring();
    Serial.println("OK BLUE");
    return;
  }

  if (strncasecmp(line, "WHITE ", 6) == 0) {
    uint8_t w = clamp_u8(strtol(line + 6, nullptr, 10));
    cur_r = cur_g = cur_b = w;
    apply_ring();
    Serial.println("OK WHITE");
    return;
  }

  if (strncasecmp(line, "RGB ", 4) == 0) {
    char *p = line + 4;
    long r = strtol(p, &p, 10);
    long g = strtol(p, &p, 10);
    long b = strtol(p, &p, 10);
    cur_r = clamp_u8(r);
    cur_g = clamp_u8(g);
    cur_b = clamp_u8(b);
    apply_ring();
    Serial.println("OK RGB");
    return;
  }

  Serial.println("ERR");
}

void setup() {
  Serial.begin(115200);
  ring.begin();
  ring.clear();
  ring.show();
}

void loop() {
  static char buf[96];
  static size_t len = 0;

  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      buf[len] = '\0';
      handle_command(buf);
      len = 0;
    } else if (len < sizeof(buf) - 1) {
      buf[len++] = c;
    }
  }
}
