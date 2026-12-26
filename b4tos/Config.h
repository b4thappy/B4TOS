// B4TOS - Config.h : pins, shared hardware, theme, touch, UI helpers, Wi-Fi
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <FS.h>
#include <SD.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <time.h>

#define OS_NAME     "B4TOS"
#define OS_VERSION  "1.0"

// ---------- Pins (ESP32-2432S028R) ----------
#define PIN_BL      21
#define TP_CLK      25
#define TP_MISO     39
#define TP_MOSI     32
#define TP_CS       33
#define TP_IRQ      36   // unused: B4TOS polls, because GPIO36 can glitch while Wi-Fi is on
#define PIN_SD_CS    5
#define PIN_SD_MOSI 23
#define PIN_SD_MISO 19
#define PIN_SD_SCK  18
#define LED_R        4
#define LED_G       16
#define LED_B       17

// ---------- Touch calibration (watch Serial Monitor for raw values) ----------
#define TS_MINX  360
#define TS_MAXX 3680
#define TS_MINY  370
#define TS_MAXY 3800

// ---------- Region ----------
#define TZ_STRING       "EST5EDT,M3.2.0,M11.1.0"   // US Eastern: change to yours
#define WEATHER_CITY    "New York"
#define WEATHER_LAT     "40.71"
#define WEATHER_LON     "-74.01"
#define USE_FAHRENHEIT  1

// ---------- Layout ----------
#define SCREEN_W   240
#define SCREEN_H   320
#define STATUS_H    24
#define HOMEBAR_Y  296

#define C565(r,g,b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

struct Theme { uint16_t bg, card, fg, sub, accent, wallTop, wallBottom; };
const Theme DARK_THEME  = { C565(12,12,16),    C565(40,40,48),    C565(245,245,245), C565(140,140,150),
                            C565(10,132,255),  C565(28,36,80),    C565(4,4,10) };
const Theme LIGHT_THEME = { C565(238,238,243), C565(255,255,255), C565(20,20,24),    C565(100,100,110),
                            C565(0,112,240),   C565(90,150,220),  C565(30,60,120) };

// ---------- Shared objects (one of each, to protect the heap) ----------
TFT_eSPI tft;
SPIClass vspi(VSPI);                 // shared by touch and SD, see SdSession
XPT2046_Touchscreen ts(TP_CS);
Preferences prefs;
WiFiClientSecure secureClient;

bool    darkMode        = true;
uint8_t brightness      = 200;
bool    goHomeRequested = false;

// Countdown timer state (global so it keeps running in every app)
bool     cdRunning = false, cdAlarm = false;
uint32_t cdEndMs = 0, cdRemainMs = 60000;

inline const Theme& theme() { return darkMode ? DARK_THEME : LIGHT_THEME; }

// ---------- SD access ----------
// The ESP32 has only two free SPI peripherals. The TFT owns HSPI, so touch and SD
// take turns on VSPI: create an SdSession, do the file work, let it go out of scope.
// Declare it BEFORE any File object so the files are closed first.
struct SdSession {
  bool ok;
  SdSession() {
    digitalWrite(TP_CS, HIGH);
    vspi.end();
    vspi.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, -1);
    ok = SD.begin(PIN_SD_CS, vspi, 20000000);
  }
  ~SdSession() {
    SD.end();
    vspi.end();
    pinMode(PIN_SD_CS, OUTPUT); digitalWrite(PIN_SD_CS, HIGH);
    vspi.begin(TP_CLK, TP_MISO, TP_MOSI, -1);
    pinMode(TP_CS, OUTPUT); digitalWrite(TP_CS, HIGH);
  }
};

// ---------- Backlight ----------
inline void setBrightness(uint8_t v) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(PIN_BL, v);
#else
  ledcWrite(0, v);
#endif
}
inline void backlightBegin() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PIN_BL, 5000, 8);
#else
  ledcSetup(0, 5000, 8);
  ledcAttachPin(PIN_BL, 0);
#endif
  setBrightness(brightness);
}

// ---------- Touch ----------
struct Touch { bool down; bool tapped; int x; int y; };

inline void touchBegin() {
  vspi.begin(TP_CLK, TP_MISO, TP_MOSI, -1);
  ts.begin(vspi);
  ts.setRotation(1);   // raw axes are remapped to portrait below
}

Touch readTouch() {
  static bool wasDown = false;
  static uint32_t lastSeen = 0;
  static int lx = 0, ly = 0;
  Touch t = { false, false, 0, 0 };
  if (ts.touched()) {
    if (!wasDown) delay(12);                       // let the press settle
    TS_Point p = ts.getPoint();
    if (p.z > 300) {
      lx = constrain(map(p.y, TS_MINY, TS_MAXY, SCREEN_W - 1, 0), 0, SCREEN_W - 1);
      ly = constrain(map(p.x, TS_MINX, TS_MAXX, 0, SCREEN_H - 1), 0, SCREEN_H - 1);
      t.tapped = !wasDown;                         // one event per press
      if (t.tapped) Serial.printf("[B4TOS] touch raw=(%d,%d) screen=(%d,%d)\n", p.x, p.y, lx, ly);
      wasDown = true;
      lastSeen = millis();
    }
  }
  if (wasDown && millis() - lastSeen > 60) wasDown = false;   // release debounce
  t.down = wasDown; t.x = lx; t.y = ly;
  return t;
}

inline bool inRect(const Touch& t, int x, int y, int w, int h) {
  return t.x >= x && t.x < x + w && t.y >= y && t.y < y + h;
}
inline bool hit(const Touch& t, int x, int y, int w, int h) { return t.tapped && inRect(t, x, y, w, h); }

// ---------- Drawing helpers ----------
void drawText(const char* s, int x, int y, int font, uint16_t fg, uint16_t bg, uint8_t datum = TL_DATUM) {
  tft.setTextDatum(datum);
  tft.setTextColor(fg, bg);
  tft.drawString(s, x, y, font);
  tft.setTextDatum(TL_DATUM);
}

void drawButton(int x, int y, int w, int h, const char* label, uint16_t fill, uint16_t fg, int font = 2) {
  tft.fillRoundRect(x, y, w, h, 6, fill);
  drawText(label, x + w / 2, y + h / 2, font, fg, fill, MC_DATUM);
}

// Brief outline so every tap is visible
void flashRect(int x, int y, int w, int h, uint16_t restore) {
  tft.drawRoundRect(x, y, w, h, 6, TFT_WHITE);
  tft.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 6, TFT_YELLOW);
  delay(70);
  tft.drawRoundRect(x, y, w, h, 6, restore);
  tft.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 6, restore);
}

// hit() plus visual feedback; fill = the colour behind the button's edge
bool tapButton(const Touch& t, int x, int y, int w, int h, uint16_t fill) {
  if (!hit(t, x, y, w, h)) return false;
  flashRect(x, y, w, h, fill);
  return true;
}

void clearContent() { tft.fillRect(0, STATUS_H, SCREEN_W, HOMEBAR_Y - STATUS_H, theme().bg); }

void drawHeader(const char* title) {
  tft.fillRect(0, STATUS_H, SCREEN_W, 26, theme().card);
  drawText(title, SCREEN_W / 2, STATUS_H + 13, 2, theme().fg, theme().card, MC_DATUM);
}

// Copy src into dst, adding "..." if it is wider than maxW pixels
void fitText(const char* src, char* dst, size_t cap, int maxW, int font) {
  strlcpy(dst, src, cap);
  if (tft.textWidth(dst, font) <= maxW) return;
  size_t n = strlen(dst);
  if (n > cap - 4) n = cap - 4;
  while (n > 0) {
    strcpy(dst + n, "...");
    if (tft.textWidth(dst, font) <= maxW) return;
    n--;
  }
}

// The built-in fonts are ASCII only, so fold UTF-8 text (accents, curly quotes)
void asciiFold(const char* src, char* dst, size_t cap) {
  static const char latin1[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
  size_t o = 0;
  const uint8_t* s = (const uint8_t*)(src ? src : "");
  while (*s && o + 1 < cap) {
    if (*s < 0x80) { dst[o++] = *s++; continue; }
    char c = '?';
    if (*s == 0xC3 && s[1] >= 0x80 && s[1] <= 0xBF) c = latin1[s[1] - 0x80];
    else if (*s == 0xE2 && s[1] == 0x80 && s[2]) {
      if (s[2] == 0x98 || s[2] == 0x99) c = '\'';
      else if (s[2] == 0x9C || s[2] == 0x9D) c = '"';
      else if (s[2] == 0x93 || s[2] == 0x94) c = '-';
    }
    dst[o++] = c;
    s++;
    while ((*s & 0xC0) == 0x80) s++;               // skip continuation bytes
  }
  dst[o] = 0;
}

// Word-wrapped text. tail=true shows the LAST maxLines lines (for typing).
void drawWrapped(const char* text, int x, int y, int w, int maxLines, uint16_t fg, uint16_t bg,
                 bool tail, bool cursor) {
  int skip = 0;
  for (int pass = tail ? 0 : 1; pass < 2; pass++) {
    const char* p = text;
    int line = 0;
    char buf[64];
    int lastW = 0, lastLine = 0;
    while (true) {
      size_t n = 0, lastSpace = 0;
      buf[0] = 0;
      while (p[n] && p[n] != '\n' && n < sizeof(buf) - 1) {
        buf[n] = p[n]; buf[n + 1] = 0;
        if (tft.textWidth(buf, 2) > w) break;
        if (p[n] == ' ') lastSpace = n;
        n++;
      }
      bool overflow = p[n] && p[n] != '\n';
      size_t take = n;
      if (overflow && lastSpace > 0) take = lastSpace + 1;
      buf[take] = 0;
      if (pass == 1 && line >= skip && line < skip + maxLines) {
        lastW = tft.textWidth(buf, 2);
        lastLine = line - skip;
        drawText(buf, x, y + lastLine * 17, 2, fg, bg);
      }
      p += take;
      line++;
      if (*p == '\n') { p++; continue; }           // a trailing newline gives an empty line
      if (!*p) break;
    }
    if (pass == 0) skip = line > maxLines ? line - maxLines : 0;
    else if (cursor) tft.fillRect(x + lastW + 1, y + lastLine * 17, 2, 14, theme().accent);
  }
}

// ---------- Clock and status bar ----------
inline bool timeValid() { return time(nullptr) > 1700000000; }

void clockString(char* out, size_t cap, bool seconds) {
  if (timeValid()) {
    time_t now = time(nullptr);
    struct tm tmv;
    localtime_r(&now, &tmv);
    strftime(out, cap, seconds ? "%H:%M:%S" : "%H:%M", &tmv);
  } else {                                          // millis() fallback: uptime
    uint32_t s = millis() / 1000;
    if (seconds) snprintf(out, cap, "%02u:%02u:%02u", (unsigned)(s / 3600 % 24), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
    else         snprintf(out, cap, "%02u:%02u", (unsigned)(s / 3600 % 24), (unsigned)(s / 60 % 60));
  }
}

void drawStatusBar(bool force) {
  static char lastClock[8] = "";
  static int lastBars = -9;
  char clk[8];
  clockString(clk, sizeof(clk), false);
  int bars = -1;
  if (WiFi.status() == WL_CONNECTED) {
    int rssi = WiFi.RSSI();
    bars = rssi > -55 ? 4 : rssi > -67 ? 3 : rssi > -75 ? 2 : 1;
  }
  if (!force && bars == lastBars && !strcmp(clk, lastClock)) return;
  lastBars = bars;
  strlcpy(lastClock, clk, sizeof(lastClock));
  tft.fillRect(0, 0, SCREEN_W, STATUS_H, TFT_BLACK);
  for (int i = 0; i < 4; i++) {
    int h = 4 + i * 3;
    tft.fillRect(6 + i * 5, 18 - h, 3, h, i < bars ? TFT_WHITE : TFT_DARKGREY);
  }
  if (bars < 0) drawText("x", 28, 4, 2, TFT_RED, TFT_BLACK);
  drawText(clk, SCREEN_W / 2, 12, 2, TFT_WHITE, TFT_BLACK, MC_DATUM);
  tft.drawRect(206, 6, 26, 12, TFT_WHITE);          // mock battery
  tft.fillRect(232, 9, 2, 6, TFT_WHITE);
  tft.fillRect(208, 8, 18, 8, TFT_GREEN);
}

void drawHomeBar() {
  tft.fillRect(0, HOMEBAR_Y, SCREEN_W, SCREEN_H - HOMEBAR_Y, TFT_BLACK);
  tft.drawCircle(SCREEN_W / 2, 308, 10, TFT_DARKGREY);
  tft.drawRoundRect(SCREEN_W / 2 - 4, 304, 9, 9, 2, TFT_LIGHTGREY);
}

// Background jobs: call often, also from modal screens
void services() {
  static uint32_t last = 0;
  if (cdRunning && (int32_t)(millis() - cdEndMs) >= 0) {
    cdRunning = false; cdRemainMs = 0; cdAlarm = true;
  }
  digitalWrite(LED_R, (cdAlarm && (millis() / 300) % 2) ? LOW : HIGH);   // LED is active LOW
  if (millis() - last >= 1000) { last = millis(); drawStatusBar(false); }
}

// ---------- Wi-Fi ----------
void wifiConnect(const char* ssid, const char* pass) {
  WiFi.disconnect();
  delay(100);
  WiFi.begin(ssid, pass);
}

void wifiStart() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  char ssid[33] = "", pass[65] = "";
  if (prefs.isKey("ssid")) {
    prefs.getString("ssid", ssid, sizeof(ssid));
    prefs.getString("pass", pass, sizeof(pass));
  }
  if (ssid[0]) {
    Serial.printf("[B4TOS] Connecting to %s\n", ssid);
    WiFi.begin(ssid, pass);
  }
  configTzTime(TZ_STRING, "pool.ntp.org", "time.nist.gov");
}
