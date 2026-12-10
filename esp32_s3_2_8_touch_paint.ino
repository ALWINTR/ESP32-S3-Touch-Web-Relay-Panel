#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <XPT2046_Touchscreen.h>

// =========================================================================
//  ESP32-S3 + 2.8" SPI TFT Touch Display (ILI9341 + XPT2046)
// =========================================================================
//  PIN WIRING:
//    Display Pins:
//      VCC         -> ESP32-S3 3.3V
//      GND         -> ESP32-S3 GND
//      CS          -> ESP32-S3 GPIO 10  (Display Chip Select)
//      RESET       -> ESP32-S3 GPIO 8   (Display Reset)
//      DC / RS     -> ESP32-S3 GPIO 9   (Data/Command Select)
//      SDI (MOSI)  -> ESP32-S3 GPIO 11  (Hardware SPI MOSI)
//      SCK (CLK)   -> ESP32-S3 GPIO 12  (Hardware SPI SCK)
//      LED         -> ESP32-S3 3.3V     (Backlight)
//      SDO (MISO)  -> ESP32-S3 GPIO 13  (Hardware SPI MISO)
//
//    Touch Pins:
//      T_CLK       -> ESP32-S3 GPIO 12  (Shared with SCK)
//      T_CS        -> ESP32-S3 GPIO 4   (Touch Chip Select)
//      T_DIN       -> ESP32-S3 GPIO 11  (Shared with MOSI)
//      T_DO        -> ESP32-S3 GPIO 13  (Shared with MISO)
//      T_IRQ       -> ESP32-S3 GPIO 5   (Touch Interrupt)
// =========================================================================

#define TFT_CS    10
#define TFT_DC     9
#define TFT_RST    8
#define TFT_MOSI  11
#define TFT_SCLK  12
#define TFT_MISO  13

#define TOUCH_CS   4

Adafruit_ILI9341 tft = Adafruit_ILI9341(TFT_CS, TFT_DC, TFT_RST);
// Note: We don't bind T_IRQ to avoid false-triggering when wire is unconnected
XPT2046_Touchscreen ts(TOUCH_CS);

// Default calibration bounds for 2.8" XPT2046 (Landscape 320x240)
#define TS_MINX 300
#define TS_MAXX 3800
#define TS_MINY 250
#define TS_MAXY 3750

// Palette Colors
#define C_BLACK   ILI9341_BLACK
#define C_NAVY    ILI9341_NAVY
#define C_RED     ILI9341_RED
#define C_GREEN   ILI9341_GREEN
#define C_BLUE    ILI9341_BLUE
#define C_YELLOW  ILI9341_YELLOW
#define C_CYAN    ILI9341_CYAN
#define C_MAGENTA ILI9341_MAGENTA
#define C_WHITE   ILI9341_WHITE
#define C_GREY    0x7BEF

uint16_t currentColor = C_RED;
int brushSize = 3;

struct Button {
  int x, y, w, h;
  uint16_t color;
  const char *label;
};

#define NUM_BTNS 7
Button buttons[NUM_BTNS] = {
  { 10,  205, 36, 30, C_RED,     "" },
  { 52,  205, 36, 30, C_GREEN,   "" },
  { 94,  205, 36, 30, C_BLUE,    "" },
  { 136, 205, 36, 30, C_YELLOW,  "" },
  { 178, 205, 36, 30, C_CYAN,    "" },
  { 220, 205, 36, 30, C_WHITE,   "" },
  { 262, 205, 50, 30, C_GREY, "CLR" }
};

void drawUI() {
  // Top Title & Status Banner
  tft.fillRect(0, 0, 320, 32, C_NAVY);
  tft.drawFastHLine(0, 32, 320, C_CYAN);

  tft.setTextColor(C_WHITE);
  tft.setTextSize(1);
  tft.setCursor(8, 6);
  tft.print("ESP32-S3 2.8\" TOUCH PAINT");

  tft.setCursor(8, 18);
  tft.setTextColor(C_YELLOW);
  tft.print("Tap colors & draw on screen!");

  // Draw Color Buttons at the bottom
  tft.fillRect(0, 200, 320, 40, 0x10A2); // Dark bar
  tft.drawFastHLine(0, 200, 320, C_CYAN);

  for (int i = 0; i < NUM_BTNS; i++) {
    tft.fillRoundRect(buttons[i].x, buttons[i].y, buttons[i].w, buttons[i].h, 4, buttons[i].color);
    tft.drawRoundRect(buttons[i].x, buttons[i].y, buttons[i].w, buttons[i].h, 4, C_WHITE);
    if (strlen(buttons[i].label) > 0) {
      tft.setTextColor(C_BLACK);
      tft.setTextSize(1);
      tft.setCursor(buttons[i].x + 14, buttons[i].y + 11);
      tft.print(buttons[i].label);
    }
  }

  // Active color indicator circle
  tft.fillCircle(304, 16, 8, currentColor);
  tft.drawCircle(304, 16, 9, C_WHITE);
}

void clearCanvas() {
  tft.fillRect(0, 33, 320, 167, C_BLACK);
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n=======================================================");
  Serial.println("  ESP32-S3 + 2.8\" SPI TFT Touch Paint & Calibration   ");
  Serial.println("=======================================================");

  // Initialize Hardware SPI with ESP32-S3 custom pins
  SPI.begin(TFT_SCLK, TFT_MISO, TFT_MOSI);

  // Initialize Display
  tft.begin();
  tft.setRotation(1); // Landscape 320x240
  tft.fillScreen(C_BLACK);

  // Initialize Touch Controller
  ts.begin();
  ts.setRotation(1); // Match display rotation

  Serial.println("Display & Touch initialized successfully!");

  clearCanvas();
  drawUI();
}

int lastX = -1, lastY = -1;
unsigned long lastSerialPrint = 0;

void loop() {
  if (ts.touched()) {
    TS_Point p = ts.getPoint();

    // Filter out disconnected or invalid touch spikes
    if (p.z < 150 || p.z > 3800 || (p.x == 0 && p.y == 0)) {
      delay(10);
      return;
    }

    // Map raw touch coordinates (0-4095) to screen pixels (320x240)
    int screenX = map(p.x, TS_MINX, TS_MAXX, 0, 320);
    int screenY = map(p.y, TS_MINY, TS_MAXY, 0, 240);

    // Keep within screen bounds
    screenX = constrain(screenX, 0, 319);
    screenY = constrain(screenY, 0, 239);

    // Live coordinate debug output on Serial (max 10 times per sec)
    if (millis() - lastSerialPrint > 100) {
      lastSerialPrint = millis();
      Serial.printf("Touch DETECTED: [X=%4d, Y=%4d, Z=%3d] -> Screen: [X=%3d, Y=%3d]\n",
                    p.x, p.y, p.z, screenX, screenY);
    }

    // Update Header coordinates display
    tft.fillRect(200, 5, 90, 22, C_NAVY);
    tft.setTextColor(C_CYAN);
    tft.setTextSize(1);
    tft.setCursor(205, 8);
    tft.printf("X: %3d  Y: %3d", screenX, screenY);
    tft.setCursor(205, 18);
    tft.printf("Pressure: %d", p.z);

    // Check if bottom button bar was tapped
    if (screenY >= 200) {
      for (int i = 0; i < NUM_BTNS; i++) {
        if (screenX >= buttons[i].x && screenX <= (buttons[i].x + buttons[i].w)) {
          if (i == 6) {
            // Clear Button tapped
            clearCanvas();
          } else {
            // Color Button tapped
            currentColor = buttons[i].color;
            tft.fillCircle(304, 16, 8, currentColor);
            tft.drawCircle(304, 16, 9, C_WHITE);
          }
          delay(120); // Debounce button tap
          lastX = -1;
          lastY = -1;
          return;
        }
      }
    }

    // Paint on Canvas (Between Top Banner Y=33 and Bottom Bar Y=199)
    if (screenY > 34 && screenY < 198) {
      if (lastX != -1 && lastY != -1) {
        // Draw continuous smooth line between consecutive points
        tft.drawLine(lastX, lastY, screenX, screenY, currentColor);
        tft.fillCircle(screenX, screenY, brushSize, currentColor);
      } else {
        tft.fillCircle(screenX, screenY, brushSize, currentColor);
      }
      lastX = screenX;
      lastY = screenY;
    }
  } else {
    // Finger released
    lastX = -1;
    lastY = -1;
  }

  delay(10);
}
