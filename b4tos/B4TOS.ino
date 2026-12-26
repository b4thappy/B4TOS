// B4TOS - an iPod Touch style mini OS for the ESP32-2432S028R "Cheap Yellow Display"
#include "Config.h"
#include "TouchKeyboard.h"
#include "SpotifyApp.h"
#include "Apps.h"

SET_LOOP_TASK_STACK_SIZE(12 * 1024);   // TLS handshakes need extra stack

enum AppId { APP_SPOTIFY, APP_SETTINGS, APP_NOTES, APP_CALC, APP_CLOCK,
             APP_WEATHER, APP_VIDEOS, APP_PONG, APP_ABOUT, APP_COUNT };

struct App { const char* name; uint16_t color; void (*enter)(); void (*tick)(const Touch&); };

static void aboutEnter() { setStartView = SET_ABOUT; settingsEnter(); }

static const App APPS[APP_COUNT] = {
  { "Spotify",  C565(30, 185, 84),   spotifyEnter,  spotifyTick  },
  { "Settings", C565(110, 112, 122), settingsEnter, settingsTick },
  { "Notes",    C565(240, 180, 20),  notesEnter,    notesTick    },
  { "Calc",     C565(255, 120, 0),   calcEnter,     calcTick     },
  { "Clock",    C565(45, 45, 52),    clockEnter,    clockTick    },
  { "Weather",  C565(30, 140, 235),  weatherEnter,  weatherTick  },
  { "Videos",   C565(190, 70, 160),  videosEnter,   videosTick   },
  { "Pong",     C565(120, 70, 210),  pongEnter,     pongTick     },
  { "About",    C565(0, 140, 150),   aboutEnter,    settingsTick }
};
static const uint8_t DOCK[4] = { APP_SPOTIFY, APP_NOTES, APP_CLOCK, APP_SETTINGS };

static int current = -1;   // -1 = home screen

// ---------- Icons (vector glyphs, no bitmaps) ----------
static void drawIcon(int id, int x, int y, int sz) {
  uint16_t bg = APPS[id].color, w = TFT_WHITE;
  int cx = x + sz / 2, cy = y + sz / 2;
  tft.fillRoundRect(x, y, sz, sz, 10, bg);
  switch (id) {
    case APP_SPOTIFY:
      tft.fillCircle(cx, cy, 15, w);
      for (int i = 0; i < 3; i++)
        tft.drawWideLine(cx - 9 + i, cy - 6 + i * 6, cx + 9 - i, cy - 4 + i * 6, 3, bg, w);
      break;
    case APP_SETTINGS:
      for (int a = 0; a < 360; a += 45)
        tft.fillCircle(cx + (int)(12 * cos(a * DEG_TO_RAD)), cy + (int)(12 * sin(a * DEG_TO_RAD)), 4, w);
      tft.fillCircle(cx, cy, 11, w);
      tft.fillCircle(cx, cy, 5, bg);
      break;
    case APP_NOTES:
      tft.fillRoundRect(cx - 12, cy - 15, 24, 30, 3, w);
      for (int i = 0; i < 4; i++) tft.drawFastHLine(cx - 8, cy - 8 + i * 6, 16, bg);
      break;
    case APP_CALC:
      tft.fillRect(cx - 13, cy - 15, 26, 8, w);
      for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) tft.fillRect(cx - 13 + c * 10, cy - 3 + r * 7, 6, 4, w);
      break;
    case APP_CLOCK:
      tft.fillCircle(cx, cy, 16, w);
      tft.drawWideLine(cx, cy, cx, cy - 11, 3, TFT_BLACK, w);
      tft.drawWideLine(cx, cy, cx + 8, cy + 3, 3, TFT_BLACK, w);
      break;
    case APP_WEATHER:
      tft.fillCircle(cx + 7, cy - 7, 8, TFT_YELLOW);
      tft.fillCircle(cx - 8, cy + 5, 7, w);
      tft.fillCircle(cx + 1, cy, 10, w);
      tft.fillCircle(cx + 9, cy + 5, 7, w);
      tft.fillRect(cx - 8, cy + 5, 18, 8, w);
      break;
    case APP_VIDEOS:
      tft.fillRoundRect(cx - 16, cy - 12, 32, 24, 4, w);
      tft.fillTriangle(cx - 5, cy - 7, cx - 5, cy + 7, cx + 8, cy, bg);
      break;
    case APP_PONG:
      tft.fillRect(cx - 14, cy - 12, 4, 16, w);
      tft.fillRect(cx + 10, cy - 4, 4, 16, w);
      tft.fillCircle(cx, cy, 4, w);
      break;
    default:
      drawText("i", cx, cy, 4, w, bg, MC_DATUM);
  }
}

// ---------- Home screen ----------
static uint16_t wallColor(int y) {
  return tft.alphaBlend((y - STATUS_H) * 255 / (HOMEBAR_Y - STATUS_H), theme().wallBottom, theme().wallTop);
}
static void gridPos(int i, int& x, int& y) { x = 17 + (i % 3) * 80; y = 30 + (i / 3) * 68; }
static int  dockX(int i) { return 13 + i * 57; }

static void drawHome() {
  current = -1;
  goHomeRequested = false;
  for (int y = STATUS_H; y < HOMEBAR_Y; y++) {
    uint16_t c = wallColor(y);
    if (y >= 238 && y < 292) {                        // translucent-style dock
      tft.drawFastHLine(0, y, 6, c);
      tft.drawFastHLine(234, y, 6, c);
      tft.drawFastHLine(6, y, 228, tft.alphaBlend(60, TFT_WHITE, c));
    } else {
      tft.drawFastHLine(0, y, SCREEN_W, c);
    }
  }
  for (int i = 0; i < APP_COUNT; i++) {
    int x, y;
    gridPos(i, x, y);
    drawIcon(i, x, y, 46);
    tft.setTextDatum(TC_DATUM);
    tft.setTextColor(TFT_WHITE);                      // no background: sits on the gradient
    tft.drawString(APPS[i].name, x + 23, y + 49, 2);
    tft.setTextDatum(TL_DATUM);
  }
  for (int i = 0; i < 4; i++) drawIcon(DOCK[i], dockX(i), 244, 42);
  drawHomeBar();
}

static void launch(int id) {
  current = id;
  clearContent();
  drawHomeBar();
  Serial.printf("[B4TOS] Open %s, free heap %u\n", APPS[id].name, (unsigned)ESP.getFreeHeap());
  APPS[id].enter();
}

static void homeTick(const Touch& t) {
  if (!t.tapped) return;
  for (int i = 0; i < APP_COUNT; i++) {
    int x, y;
    gridPos(i, x, y);
    if (inRect(t, x - 8, y - 2, 62, 68)) { flashRect(x - 2, y - 2, 50, 50, wallColor(y)); launch(i); return; }
  }
  for (int i = 0; i < 4; i++) {
    if (inRect(t, dockX(i) - 6, 238, 54, 56)) {
      flashRect(dockX(i) - 2, 242, 46, 46, tft.alphaBlend(60, TFT_WHITE, wallColor(264)));
      launch(DOCK[i]);
      return;
    }
  }
}

// ---------- Boot ----------
static void bootSplash() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextSize(2);
  drawText(OS_NAME, 120, 130, 4, TFT_WHITE, TFT_BLACK, MC_DATUM);
  tft.setTextSize(1);
  drawText("Starting Wi-Fi...", 120, 210, 2, TFT_DARKGREY, TFT_BLACK, MC_DATUM);
  tft.drawRoundRect(40, 180, 160, 10, 4, TFT_DARKGREY);
  wifiStart();
  for (int p = 1; p <= 100; p++) {
    tft.fillRoundRect(42, 182, p * 156 / 100 + 1, 6, 2, TFT_WHITE);
    bool connected = WiFi.status() == WL_CONNECTED;
    delay(connected || p < 20 || !prefs.isKey("ssid") ? 15 : 80);   // at most about 7 s
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("\n[B4TOS] Booting " OS_NAME " " OS_VERSION);
  const uint8_t leds[] = { LED_R, LED_G, LED_B };
  for (uint8_t pin : leds) { pinMode(pin, OUTPUT); digitalWrite(pin, HIGH); }  // active LOW: off
  pinMode(TP_CS, OUTPUT);     digitalWrite(TP_CS, HIGH);
  pinMode(PIN_SD_CS, OUTPUT); digitalWrite(PIN_SD_CS, HIGH);

  prefs.begin("b4tos", false);
  darkMode   = prefs.getBool("dark", true);
  brightness = max((int)prefs.getUChar("bright", 200), 10);

  tft.init();
  tft.setRotation(0);
  tft.fillScreen(TFT_BLACK);
  backlightBegin();
  touchBegin();
  secureClient.setInsecure();   // encrypted, but the server certificate is not verified
  spotifyApplyKeys();

  bootSplash();
  drawStatusBar(true);
  if (!prefs.isKey("ssid")) {   // first boot: open the setup page straight away
    drawHomeBar();
    runSetupPortal();
    drawStatusBar(true);
  }
  drawHome();
  Serial.printf("[B4TOS] Ready, free heap %u\n", (unsigned)ESP.getFreeHeap());
}

void loop() {
  static bool alarmSeen = false;
  services();
  Touch t = readTouch();

  if (cdAlarm && !alarmSeen) { alarmSeen = true; launch(APP_CLOCK); return; }
  alarmSeen = cdAlarm;

  if (t.tapped && t.y >= HOMEBAR_Y) {
    tft.drawCircle(SCREEN_W / 2, 308, 11, TFT_WHITE);
    delay(70);
    drawHome();
  } else if (current < 0) {
    homeTick(t);
  } else {
    APPS[current].tick(t);
  }
  if (goHomeRequested) drawHome();
  delay(2);
}
