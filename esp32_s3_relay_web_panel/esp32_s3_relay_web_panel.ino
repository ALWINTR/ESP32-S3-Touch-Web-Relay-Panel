#include <WiFi.h>
#include <WebServer.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

// =========================================================================
//  ESP32-S3 Smart Home: Luxury UI 2.8" TFT Touch + Dual Relay + Web Hub
// =========================================================================
//  Display Pins:
//    VCC       -> ESP32-S3 3.3V (or 5V/VIN)
//    GND       -> ESP32-S3 GND
//    CS        -> ESP32-S3 GPIO 10  (Display Chip Select)
//    RESET     -> ESP32-S3 GPIO 8   (Display Reset)
//    DC        -> ESP32-S3 GPIO 9   (Data/Command Select)
//    SDI(MOSI) -> ESP32-S3 GPIO 11  (Hardware SPI MOSI)
//    SCK       -> ESP32-S3 GPIO 12  (Hardware SPI SCK)
//    LED       -> ESP32-S3 3.3V     (Backlight)
//    (Display SDO must be UNPLUGGED!)
//
//  Touch Pins (XPT2046):
//    T_CLK     -> ESP32-S3 GPIO 12  (Shared with SCK)
//    T_IN      -> ESP32-S3 GPIO 11  (Shared with SDI/MOSI)
//    T_OUT     -> ESP32-S3 GPIO 13  (T_OUT / MISO - ONLY wire on GPIO 13!)
//    T_CS      -> ESP32-S3 GPIO 4   (Touch Chip Select)
//    T_IRQ     -> ESP32-S3 GPIO 5   (Touch Interrupt)
//
//  Relay Module Connections:
//    RELAY 1 (LIGHT) -> ESP32-S3 GPIO 1
//    RELAY 2 (FAN)   -> ESP32-S3 GPIO 2
//    RELAY VCC       -> ESP32-S3 5V (VIN)
//    RELAY GND       -> ESP32-S3 GND
// =========================================================================

#define TFT_CS    10
#define TFT_DC     9
#define TFT_RST    8
#define TFT_MOSI  11
#define TFT_SCLK  12
#define TFT_MISO  13

#define T_CS       4
#define T_IRQ      5

#define RELAY_LIGHT_PIN  1
#define RELAY_FAN_PIN    2

// Active HIGH relay configuration: HIGH = Relay ON, LOW = Relay OFF
#define RELAY_ON   HIGH
#define RELAY_OFF  LOW

// WiFi AP credentials
const char* apSSID = "ESP32-Smart-Home";
const char* apPass = "12345678";

WebServer server(80);
Adafruit_ILI9341 tft = Adafruit_ILI9341(TFT_CS, TFT_DC, TFT_RST);
static SPISettings touchSPISettings(2000000, MSBFIRST, SPI_MODE0);

// Modern RGB565 Color Palette
#define C_BLACK         0x0000
#define C_DARK_BG       0x0862  // Deep slate #0B0F19
#define C_HEADER_BG     0x10A3  // Dark header bar #111827
#define C_CARD_OFF      0x18C4  // Card off background #181E29
#define C_BORDER_OFF    0x2966  // Card border off #2B3342
#define C_CARD_LIGHT_ON 0x31E0  // Warm dark amber background
#define C_CARD_FAN_ON   0x0188  // Cool dark cyan background
#define C_GOLD          0xFDE0  // Bright Gold #FBBF24
#define C_AMBER         0xFD20  // Amber #F59E0B
#define C_CYAN          0x07FF  // Electric Cyan #06B6D4
#define C_GREEN         0x07E0  // Green #10B981
#define C_RED           0xF800  // Red #EF4444
#define C_WHITE         0xFFFF  // Pure White
#define C_GRAY          0x8410  // Mid Gray
#define C_DARK_GRAY     0x4208  // Dark Slate Gray
#define C_LIGHT_GRAY    0xCE59  // Light Slate Gray

// State
bool lightState = false;
bool fanState   = false;
float fanAngle  = 0.0f;
unsigned long lastFanAnim = 0;

// Low-level Hardware SPI read for XPT2046
uint16_t readXPT(uint8_t cmd) {
  digitalWrite(TFT_CS, HIGH);
  digitalWrite(T_CS, LOW);

  SPI.beginTransaction(touchSPISettings);
  SPI.transfer(cmd);
  uint8_t b1 = SPI.transfer(0x00);
  uint8_t b2 = SPI.transfer(0x00);
  SPI.endTransaction();

  digitalWrite(T_CS, HIGH);
  return (((uint16_t)b1 << 8) | b2) >> 3;
}

uint16_t readXPTAvg(uint8_t cmd) {
  uint32_t sum = 0;
  for (int i = 0; i < 3; i++) {
    sum += readXPT(cmd);
    delayMicroseconds(5);
  }
  return sum / 3;
}

void applyRelays() {
  digitalWrite(RELAY_LIGHT_PIN, lightState ? RELAY_ON : RELAY_OFF);
  digitalWrite(RELAY_FAN_PIN,   fanState   ? RELAY_ON : RELAY_OFF);
}

// -------------------------------------------------------------------------
//  TFT DISPLAY RENDERING (TWO LARGE LUXURY HALF-SCREEN CARDS)
// -------------------------------------------------------------------------

void drawHeader() {
  tft.fillRect(0, 0, 320, 36, C_HEADER_BG);
  tft.drawFastHLine(0, 36, 320, C_CYAN);

  // Modern Home Icon
  tft.fillTriangle(14, 20, 22, 12, 30, 20, C_CYAN);
  tft.fillRect(16, 20, 12, 10, C_CYAN);
  tft.fillRect(20, 24, 4, 6, C_HEADER_BG); // Door

  // Title
  tft.setTextColor(C_WHITE);
  tft.setTextSize(2);
  tft.setCursor(36, 11);
  tft.print("SMART HUB");

  // Right Status: Green Beacon & IP
  tft.fillCircle(208, 18, 4, C_GREEN);
  tft.drawCircle(208, 18, 6, 0x03E0);
  tft.setTextSize(1);
  tft.setTextColor(C_GREEN);
  tft.setCursor(220, 12);
  tft.print("ONLINE");

  tft.setTextColor(C_LIGHT_GRAY);
  tft.setCursor(208, 23);
  tft.print("192.168.4.1");
}

void drawLightIcon(int cx, int cy, bool state) {
  if (state) {
    // Glowing ambient rays
    for (int a = 0; a < 360; a += 45) {
      float rad = a * 0.01745329f;
      int x1 = cx + (int)(cos(rad) * 15);
      int y1 = cy + (int)(sin(rad) * 15);
      int x2 = cx + (int)(cos(rad) * 20);
      int y2 = cy + (int)(sin(rad) * 20);
      tft.drawLine(x1, y1, x2, y2, C_GOLD);
    }
    // Bulb Glass Body
    tft.fillCircle(cx, cy - 2, 12, C_GOLD);
    tft.fillCircle(cx, cy - 2, 6, C_WHITE);
    // Metal Base
    tft.fillRoundRect(cx - 5, cy + 9, 10, 4, 1, C_GRAY);
    tft.fillRoundRect(cx - 3, cy + 13, 6, 2, 1, C_AMBER);
  } else {
    // Unlit Bulb
    tft.drawCircle(cx, cy - 2, 12, C_GRAY);
    tft.fillCircle(cx, cy - 2, 11, C_CARD_OFF);
    tft.fillRoundRect(cx - 5, cy + 9, 10, 4, 1, C_DARK_GRAY);
    tft.fillRoundRect(cx - 3, cy + 13, 6, 2, 1, C_DARK_GRAY);
  }
}

void drawFanBlades(int cx, int cy, float angle, uint16_t color) {
  for (int i = 0; i < 4; i++) {
    float rad  = (angle + i * 90.0f) * 0.01745329f;
    float rad2 = (angle + i * 90.0f + 25.0f) * 0.01745329f;
    int x1 = cx + (int)(cos(rad)  * 15);
    int y1 = cy + (int)(sin(rad)  * 15);
    int x2 = cx + (int)(cos(rad2) * 10);
    int y2 = cy + (int)(sin(rad2) * 10);
    tft.fillTriangle(cx, cy, x1, y1, x2, y2, color);
  }
  // Center Hub
  tft.fillCircle(cx, cy, 4, C_WHITE);
  tft.drawCircle(cx, cy, 5, color);
}

void updateFanAnimation() {
  if (!fanState) return;
  int cx = 44, cy = 184;
  // Redraw ONLY the 44x44 icon boundary for zero flicker
  tft.fillRoundRect(cx - 22, cy - 22, 44, 44, 10, C_CARD_FAN_ON);
  drawFanBlades(cx, cy, fanAngle, C_CYAN);
}

void drawLightCard() {
  int x = 12, y = 44, w = 296, h = 88;
  uint16_t cardBg = lightState ? C_CARD_LIGHT_ON : C_CARD_OFF;
  uint16_t border = lightState ? C_GOLD : C_BORDER_OFF;

  tft.fillRoundRect(x, y, w, h, 12, cardBg);
  tft.drawRoundRect(x, y, w, h, 12, border);
  tft.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 11, border);

  // Icon Container
  tft.fillRoundRect(x + 12, y + 14, 48, 60, 10, lightState ? 0x4220 : 0x10A2);
  tft.drawRoundRect(x + 12, y + 14, 48, 60, 10, lightState ? C_AMBER : C_BORDER_OFF);
  drawLightIcon(x + 36, y + 44, lightState);

  // Typography
  tft.setTextColor(lightState ? C_GOLD : C_WHITE);
  tft.setTextSize(2);
  tft.setCursor(x + 68, y + 18);
  tft.print("ROOM LIGHT");

  tft.setTextSize(1);
  tft.setTextColor(C_LIGHT_GRAY);
  tft.setCursor(x + 68, y + 42);
  tft.print("Living Room - Relay 1 (GPIO 1)");

  // Status Badge
  tft.fillRoundRect(x + 68, y + 58, 80, 16, 4, lightState ? C_AMBER : C_BORDER_OFF);
  tft.setTextColor(lightState ? C_BLACK : C_LIGHT_GRAY);
  tft.setCursor(x + 74, y + 62);
  tft.print(lightState ? "* ACTIVE *" : "STANDBY");

  // iOS-style Pill Switch
  int pillX = x + 218;
  int pillY = y + 24;
  int pillW = 66;
  int pillH = 40;

  if (lightState) {
    tft.fillRoundRect(pillX, pillY, pillW, pillH, 20, C_AMBER);
    tft.fillCircle(pillX + pillW - 20, pillY + 20, 16, C_WHITE);
    tft.setTextColor(C_BLACK);
    tft.setTextSize(2);
    tft.setCursor(pillX + 11, pillY + 13);
    tft.print("ON");
  } else {
    tft.fillRoundRect(pillX, pillY, pillW, pillH, 20, C_BORDER_OFF);
    tft.drawRoundRect(pillX, pillY, pillW, pillH, 20, C_GRAY);
    tft.fillCircle(pillX + 20, pillY + 20, 16, C_GRAY);
    tft.setTextColor(C_LIGHT_GRAY);
    tft.setTextSize(2);
    tft.setCursor(pillX + 34, pillY + 13);
    tft.print("OFF");
  }
}

void drawFanCard() {
  int x = 12, y = 140, w = 296, h = 88;
  uint16_t cardBg = fanState ? C_CARD_FAN_ON : C_CARD_OFF;
  uint16_t border = fanState ? C_CYAN : C_BORDER_OFF;

  tft.fillRoundRect(x, y, w, h, 12, cardBg);
  tft.drawRoundRect(x, y, w, h, 12, border);
  tft.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 11, border);

  // Icon Container
  tft.fillRoundRect(x + 12, y + 14, 48, 60, 10, fanState ? 0x0252 : 0x10A2);
  tft.drawRoundRect(x + 12, y + 14, 48, 60, 10, fanState ? C_CYAN : C_BORDER_OFF);
  drawFanBlades(x + 36, y + 44, fanAngle, fanState ? C_CYAN : C_GRAY);

  // Typography
  tft.setTextColor(fanState ? C_CYAN : C_WHITE);
  tft.setTextSize(2);
  tft.setCursor(x + 68, y + 18);
  tft.print("CEILING FAN");

  tft.setTextSize(1);
  tft.setTextColor(C_LIGHT_GRAY);
  tft.setCursor(x + 68, y + 42);
  tft.print("Ceiling Fan - Relay 2 (GPIO 2)");

  // Status Badge
  tft.fillRoundRect(x + 68, y + 58, 80, 16, 4, fanState ? C_CYAN : C_BORDER_OFF);
  tft.setTextColor(fanState ? C_BLACK : C_LIGHT_GRAY);
  tft.setCursor(x + 74, y + 62);
  tft.print(fanState ? "* ROTATING *" : "STOPPED");

  // iOS-style Pill Switch
  int pillX = x + 218;
  int pillY = y + 24;
  int pillW = 66;
  int pillH = 40;

  if (fanState) {
    tft.fillRoundRect(pillX, pillY, pillW, pillH, 20, C_CYAN);
    tft.fillCircle(pillX + pillW - 20, pillY + 20, 16, C_WHITE);
    tft.setTextColor(C_BLACK);
    tft.setTextSize(2);
    tft.setCursor(pillX + 11, pillY + 13);
    tft.print("ON");
  } else {
    tft.fillRoundRect(pillX, pillY, pillW, pillH, 20, C_BORDER_OFF);
    tft.drawRoundRect(pillX, pillY, pillW, pillH, 20, C_GRAY);
    tft.fillCircle(pillX + 20, pillY + 20, 16, C_GRAY);
    tft.setTextColor(C_LIGHT_GRAY);
    tft.setTextSize(2);
    tft.setCursor(pillX + 34, pillY + 13);
    tft.print("OFF");
  }
}

// -------------------------------------------------------------------------
//  LUXURY WEB DASHBOARD (Glassmorphism, SVG Icons & Master Controls)
// -------------------------------------------------------------------------
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no">
  <title>Smart Home Hub</title>
  <style>
    :root {
      --bg: #090d16;
      --card-bg: rgba(22, 28, 42, 0.75);
      --card-border: rgba(255, 255, 255, 0.08);
      --amber: #f59e0b;
      --amber-glow: rgba(245, 158, 11, 0.35);
      --cyan: #06b6d4;
      --cyan-glow: rgba(6, 182, 212, 0.35);
      --text: #f1f5f9;
      --text-muted: #94a3b8;
    }
    * { box-sizing: border-box; margin: 0; padding: 0; font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, "Inter", sans-serif; -webkit-tap-highlight-color: transparent; }
    body {
      background: radial-gradient(circle at 50% 0%, #172033 0%, #090d16 100%);
      color: var(--text);
      min-height: 100vh;
      display: flex;
      flex-direction: column;
      align-items: center;
      padding: 24px 16px;
    }
    .wrapper { width: 100%; max-width: 440px; }
    
    /* Header Bar */
    .top-bar {
      display: flex;
      justify-content: space-between;
      align-items: center;
      margin-bottom: 20px;
      padding-bottom: 14px;
      border-bottom: 1px solid rgba(255, 255, 255, 0.08);
    }
    .brand { display: flex; align-items: center; gap: 10px; }
    .brand-icon {
      width: 38px; height: 38px;
      border-radius: 10px;
      background: linear-gradient(135deg, #0ea5e9, #3b82f6);
      display: flex; justify-content: center; align-items: center;
      font-size: 20px;
      box-shadow: 0 4px 14px rgba(14, 165, 233, 0.4);
    }
    .brand-title h1 { font-size: 19px; font-weight: 700; letter-spacing: -0.3px; }
    .brand-title span { font-size: 11px; color: var(--text-muted); display: block; }
    
    .status-pill {
      background: rgba(16, 185, 129, 0.15);
      border: 1px solid rgba(16, 185, 129, 0.35);
      color: #34d399;
      padding: 5px 12px;
      border-radius: 20px;
      font-size: 11px;
      font-weight: 600;
      display: flex;
      align-items: center;
      gap: 6px;
    }
    .status-dot {
      width: 7px; height: 7px;
      background: #10b981;
      border-radius: 50%;
      box-shadow: 0 0 8px #10b981;
      animation: pulse 1.8s infinite;
    }
    @keyframes pulse {
      0%, 100% { transform: scale(1); opacity: 1; }
      50% { transform: scale(1.3); opacity: 0.6; }
    }

    /* Master Quick Buttons */
    .quick-actions {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 12px;
      margin-bottom: 22px;
    }
    .action-btn {
      background: rgba(255, 255, 255, 0.05);
      border: 1px solid rgba(255, 255, 255, 0.1);
      border-radius: 12px;
      padding: 12px 14px;
      color: var(--text);
      font-size: 14px;
      font-weight: 700;
      cursor: pointer;
      display: flex;
      align-items: center;
      justify-content: center;
      gap: 8px;
      transition: all 0.2s ease;
    }
    .action-btn:active { transform: scale(0.96); background: rgba(255, 255, 255, 0.12); }
    .btn-all-on { border-color: rgba(245, 158, 11, 0.4); color: #fbbf24; background: rgba(245, 158, 11, 0.1); }
    .btn-all-off { border-color: rgba(148, 163, 184, 0.4); color: #cbd5e1; background: rgba(255, 255, 255, 0.05); }

    /* Interactive Appliance Cards */
    .cards-container { display: flex; flex-direction: column; gap: 16px; }
    .card {
      background: var(--card-bg);
      backdrop-filter: blur(16px);
      -webkit-backdrop-filter: blur(16px);
      border: 1px solid var(--card-border);
      border-radius: 18px;
      padding: 20px;
      display: flex;
      justify-content: space-between;
      align-items: center;
      transition: all 0.3s cubic-bezier(0.16, 1, 0.3, 1);
      box-shadow: 0 8px 24px rgba(0,0,0,0.3);
    }
    .card:active { transform: scale(0.985); }

    /* Active Lighting States */
    .card.light-on {
      border-color: var(--amber);
      background: linear-gradient(135deg, rgba(245, 158, 11, 0.15), rgba(22, 28, 42, 0.85));
      box-shadow: 0 10px 30px var(--amber-glow);
    }
    .card.fan-on {
      border-color: var(--cyan);
      background: linear-gradient(135deg, rgba(6, 182, 212, 0.15), rgba(22, 28, 42, 0.85));
      box-shadow: 0 10px 30px var(--cyan-glow);
    }

    .card-left { display: flex; align-items: center; gap: 16px; }
    .card-icon-box {
      width: 54px; height: 54px;
      border-radius: 14px;
      background: rgba(255, 255, 255, 0.05);
      border: 1px solid rgba(255, 255, 255, 0.1);
      display: flex; justify-content: center; align-items: center;
      transition: all 0.3s ease;
    }
    .card.light-on .card-icon-box {
      background: #f59e0b;
      box-shadow: 0 0 18px var(--amber);
    }
    .card.fan-on .card-icon-box {
      background: #06b6d4;
      box-shadow: 0 0 18px var(--cyan);
    }

    .card-icon-box svg { width: 28px; height: 28px; fill: #64748b; transition: all 0.3s ease; }
    .card.light-on .card-icon-box svg { fill: #000; filter: drop-shadow(0 0 4px #fff); }
    .card.fan-on .card-icon-box svg { fill: #000; }

    /* Spinning Fan Animation */
    .spinning {
      animation: spin 0.75s linear infinite !important;
    }
    @keyframes spin {
      100% { transform: rotate(360deg); }
    }

    .card-details h2 { font-size: 17px; font-weight: 700; margin-bottom: 4px; }
    .card-details .sub { font-size: 12px; color: var(--text-muted); margin-bottom: 6px; }
    .card-details .badge {
      font-size: 10px;
      font-weight: 700;
      padding: 2px 8px;
      border-radius: 6px;
      display: inline-block;
      text-transform: uppercase;
      letter-spacing: 0.5px;
    }
    .badge-off { background: rgba(255,255,255,0.08); color: #94a3b8; }
    .badge-light-on { background: rgba(245, 158, 11, 0.25); color: #f59e0b; }
    .badge-fan-on { background: rgba(6, 182, 212, 0.25); color: #06b6d4; }

    /* iOS Style Toggle Switch */
    .switch { position: relative; display: inline-block; width: 64px; height: 36px; cursor: pointer; }
    .switch input { opacity: 0; width: 0; height: 0; }
    .slider {
      position: absolute; top: 0; left: 0; right: 0; bottom: 0;
      background-color: #334155;
      border-radius: 36px;
      transition: 0.3s cubic-bezier(0.34, 1.56, 0.64, 1);
    }
    .slider:before {
      position: absolute; content: "";
      height: 28px; width: 28px;
      left: 4px; bottom: 4px;
      background-color: white;
      border-radius: 50%;
      box-shadow: 0 2px 6px rgba(0,0,0,0.3);
      transition: 0.3s cubic-bezier(0.34, 1.56, 0.64, 1);
    }
    #light-toggle:checked + .slider { background-color: var(--amber); }
    #fan-toggle:checked + .slider   { background-color: var(--cyan); }
    input:checked + .slider:before  { transform: translateX(28px); }

    /* Footer Info */
    .footer {
      margin-top: 32px;
      text-align: center;
      font-size: 11px;
      color: #64748b;
      line-height: 1.6;
    }
    .footer span { color: #38bdf8; font-weight: 600; }
  </style>
</head>
<body>
  <div class="wrapper">
    <!-- Header -->
    <div class="top-bar">
      <div class="brand">
        <div class="brand-icon">🏠</div>
        <div class="brand-title">
          <h1>Smart Control</h1>
          <span>ESP32-S3 Touch Hub</span>
        </div>
      </div>
      <div class="status-pill">
        <div class="status-dot"></div>
        LIVE SYNC
      </div>
    </div>

    <!-- Quick Master Actions -->
    <div class="quick-actions">
      <button class="action-btn btn-all-on" onclick="setMaster(1)">⚡ Turn All ON</button>
      <button class="action-btn btn-all-off" onclick="setMaster(0)">🌙 Turn All OFF</button>
    </div>

    <!-- Appliance Cards -->
    <div class="cards-container">
      <!-- Light Card -->
      <div class="card" id="card-light">
        <div class="card-left">
          <div class="card-icon-box" id="box-light">
            <svg viewBox="0 0 24 24">
              <path d="M12 2C8.13 2 5 5.13 5 9c0 2.38 1.19 4.47 3 5.74V17c0 .55.45 1 1 1h6c.55 0 1-.45 1-1v-2.26c1.81-1.27 3-3.36 3-5.74 0-3.87-3.13-7-7-7zm-2 18c0 .55.45 1 1 1h2c.55 0 1-.45 1-1v-1H10v1z"/>
            </svg>
          </div>
          <div class="card-details">
            <h2>Room Light</h2>
            <div class="sub">Relay 1 • GPIO 1</div>
            <div class="badge badge-off" id="badge-light">OFFLINE</div>
          </div>
        </div>
        <label class="switch">
          <input type="checkbox" id="light-toggle" onchange="toggleDevice('light')">
          <span class="slider"></span>
        </label>
      </div>

      <!-- Fan Card -->
      <div class="card" id="card-fan">
        <div class="card-left">
          <div class="card-icon-box" id="box-fan">
            <svg viewBox="0 0 24 24" id="fan-svg">
              <path d="M12 10c-1.1 0-2 .9-2 2s.9 2 2 2 2-.9 2-2-.9-2-2-2zm0-8c-.8 0-1.5.7-1.5 1.5V6c0 .8.7 1.5 1.5 1.5s1.5-.7 1.5-1.5V3.5C13.5 2.7 12.8 2 12 2zm0 14c-.8 0-1.5.7-1.5 1.5V20.5c0 .8.7 1.5 1.5 1.5s1.5-.7 1.5-1.5V17.5c0-.8-.7-1.5-1.5-1.5zm-6-4c0-.8-.7-1.5-1.5-1.5H3.5C2.7 12 2 12.7 2 13.5s.7 1.5 1.5 1.5H4.5c.8 0 1.5-.7 1.5-1.5zm14 0c0-.8-.7-1.5-1.5-1.5H17.5c-.8 0-1.5.7-1.5 1.5s.7 1.5 1.5 1.5h1.0c.8 0 1.5-.7 1.5-1.5z"/>
            </svg>
          </div>
          <div class="card-details">
            <h2>Ceiling Fan</h2>
            <div class="sub">Relay 2 • GPIO 2</div>
            <div class="badge badge-off" id="badge-fan">STOPPED</div>
          </div>
        </div>
        <label class="switch">
          <input type="checkbox" id="fan-toggle" onchange="toggleDevice('fan')">
          <span class="slider"></span>
        </label>
      </div>
    </div>

    <!-- Footer -->
    <div class="footer">
      Connected to <span>ESP32-Smart-Home</span> (192.168.4.1)<br>
      Real-Time Bi-Directional Sync with 2.8" SPI Touch Screen
    </div>
  </div>

  <script>
    function updateUI(light, fan) {
      document.getElementById('light-toggle').checked = light;
      document.getElementById('card-light').className = light ? 'card light-on' : 'card';
      const bLight = document.getElementById('badge-light');
      bLight.className = light ? 'badge badge-light-on' : 'badge badge-off';
      bLight.innerText = light ? 'ACTIVE • ON' : 'STANDBY • OFF';

      document.getElementById('fan-toggle').checked = fan;
      document.getElementById('card-fan').className = fan ? 'card fan-on' : 'card';
      const bFan = document.getElementById('badge-fan');
      bFan.className = fan ? 'badge badge-fan-on' : 'badge badge-off';
      bFan.innerText = fan ? 'SPINNING • 100%' : 'STOPPED • OFF';

      const fanSvg = document.getElementById('fan-svg');
      if (fan) {
        fanSvg.classList.add('spinning');
      } else {
        fanSvg.classList.remove('spinning');
      }
    }

    function toggleDevice(device) {
      if (navigator.vibrate) navigator.vibrate(25);
      fetch('/toggle?device=' + device)
        .then(res => res.json())
        .then(data => updateUI(data.light, data.fan))
        .catch(err => console.error(err));
    }

    function setMaster(state) {
      if (navigator.vibrate) navigator.vibrate(40);
      fetch('/all?state=' + state)
        .then(res => res.json())
        .then(data => updateUI(data.light, data.fan))
        .catch(err => console.error(err));
    }

    function syncStatus() {
      fetch('/status')
        .then(res => res.json())
        .then(data => updateUI(data.light, data.fan))
        .catch(err => console.error(err));
    }

    // Auto-sync every 650ms to keep phone and physical screen in instant sync!
    setInterval(syncStatus, 650);
    syncStatus();
  </script>
</body>
</html>
)rawliteral";

// -------------------------------------------------------------------------
//  WEB SERVER HANDLERS
// -------------------------------------------------------------------------
void handleRoot() {
  server.send(200, "text/html", index_html);
}

void handleStatus() {
  String json = "{\"light\":" + String(lightState ? "true" : "false") +
                ",\"fan\":" + String(fanState ? "true" : "false") + "}";
  server.send(200, "application/json", json);
}

void handleToggle() {
  if (server.hasArg("device")) {
    String dev = server.arg("device");
    if (dev == "light") {
      lightState = !lightState;
      drawLightCard();
    } else if (dev == "fan") {
      fanState = !fanState;
      drawFanCard();
    }
    applyRelays();
    Serial.printf("[WEB] Device '%s' toggled. Light=%d, Fan=%d\n", dev.c_str(), lightState, fanState);
  }
  handleStatus();
}

void handleAll() {
  if (server.hasArg("state")) {
    bool st = (server.arg("state") == "1");
    lightState = st;
    fanState   = st;
    applyRelays();
    drawLightCard();
    drawFanCard();
    Serial.printf("[WEB] Master All set to %d\n", st);
  }
  handleStatus();
}

// -------------------------------------------------------------------------
//  SETUP & MAIN LOOP
// -------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n=======================================================");
  Serial.println("  ESP32-S3 Smart Home: Restored Touch + Dual Relays    ");
  Serial.println("=======================================================");

  // Relay Output Pins
  pinMode(RELAY_LIGHT_PIN, OUTPUT);
  pinMode(RELAY_FAN_PIN,   OUTPUT);
  applyRelays();

  // Display & Touch Chip Selects
  pinMode(TFT_CS, OUTPUT); digitalWrite(TFT_CS, HIGH);
  pinMode(T_CS,   OUTPUT); digitalWrite(T_CS,   HIGH);
  pinMode(T_IRQ,  INPUT_PULLUP);

  // Initialize Hardware SPI
  SPI.begin(TFT_SCLK, TFT_MISO, TFT_MOSI);

  // Initialize 2.8" Display
  tft.begin();
  tft.setRotation(1); // Landscape (320x240)
  tft.fillScreen(C_DARK_BG);

  drawHeader();
  drawLightCard();
  drawFanCard();

  // Start WiFi Access Point
  Serial.println("Starting WiFi Access Point: " + String(apSSID));
  WiFi.mode(WIFI_AP);
  WiFi.softAP(apSSID, apPass);

  IPAddress myIP = WiFi.softAPIP();
  Serial.print("Access Point IP address: ");
  Serial.println(myIP);
  Serial.println("Connect phone/PC to 'ESP32-Smart-Home' and open: http://192.168.4.1\n");

  // Setup Web Server Routes
  server.on("/", handleRoot);
  server.on("/status", handleStatus);
  server.on("/toggle", handleToggle);
  server.on("/all", handleAll);
  server.begin();
  Serial.println("HTTP Web Server Started on Port 80!");
  Serial.println("Touch Panel Ready!\n");
}

void loop() {
  // 1. Handle Web Client Requests
  server.handleClient();

  // 2. Animate Fan Icon if ON (Redraws ONLY the 44x44 icon boundary for zero flicker)
  if (fanState && (millis() - lastFanAnim > 80)) {
    lastFanAnim = millis();
    fanAngle += 36.0f;
    if (fanAngle >= 360.0f) fanAngle = 0.0f;
    updateFanAnimation();
  }

  // 3. Physical Touch Detection (The proven working method)
  bool isTouched = (digitalRead(T_IRQ) == LOW);

  // Check pressure Z1 (works even if T_IRQ wire is floating or disconnected)
  if (!isTouched) {
    uint16_t z1 = readXPT(0xB0);
    if (z1 > 80 && z1 < 3900) {
      isTouched = true;
    }
  }

  if (isTouched) {
    uint16_t rawX = readXPTAvg(0xD0);
    uint16_t rawY = readXPTAvg(0x90);

    if (rawX > 180 && rawX < 3920 && rawY > 180 && rawY < 3920) {
      int screenX = map(rawX, 350, 3800, 0, 320);
      int screenY = map(rawY, 250, 3800, 0, 240);
      screenX = constrain(screenX, 0, 319);
      screenY = constrain(screenY, 0, 239);

      Serial.printf("[TOUCH] Registered: Screen[X=%3d, Y=%3d]\n", screenX, screenY);

      // Card 1: ROOM LIGHT (Top Half: y 38 to 135)
      if (screenY >= 38 && screenY <= 135 && screenX >= 8 && screenX <= 312) {
        lightState = !lightState;
        applyRelays();
        drawLightCard();
        Serial.printf("[TOUCH] LIGHT Toggled -> %s\n", lightState ? "ON" : "OFF");
        delay(280); // Debounce
        return;
      }

      // Card 2: CEILING FAN (Bottom Half: y 138 to 238)
      if (screenY >= 138 && screenY <= 238 && screenX >= 8 && screenX <= 312) {
        fanState = !fanState;
        applyRelays();
        drawFanCard();
        Serial.printf("[TOUCH] FAN Toggled -> %s\n", fanState ? "ON" : "OFF");
        delay(280); // Debounce
        return;
      }
    }
  }

  delay(10);
}
