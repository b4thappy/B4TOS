// B4TOS - Apps.h : Settings, Notes, Calculator, Clock, Weather, Videos, Pong
#pragma once
#include "Config.h"
#include "TouchKeyboard.h"
#include "Portal.h"
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <AnimatedGIF.h>    // by Larry Bank
#include <new>

// =====================================================================
//  SETTINGS
// =====================================================================
enum SetView { SET_MAIN, SET_WIFI, SET_ABOUT };
static SetView  setView = SET_MAIN;
static SetView  setStartView = SET_MAIN;
static bool     brightDirty = false;
static uint32_t aboutLast = 0;
#define MAX_NETS 7
static char    netName[MAX_NETS][33];
static int     netRssi[MAX_NETS];
static bool    netOpen[MAX_NETS];
static int     netCount = 0;

static void setDrawSlider() {
  tft.fillRect(8, 128, 224, 30, theme().card);
  tft.fillRoundRect(20, 140, 200, 6, 3, theme().sub);
  int x = map(brightness, 10, 255, 20, 220);
  tft.fillRoundRect(20, 140, x - 20 + 1, 6, 3, theme().accent);
  tft.fillCircle(x, 143, 10, TFT_WHITE);
}

static void setDrawMain() {
  setView = SET_MAIN;
  clearContent();
  drawHeader("Settings");
  uint16_t c = theme().card, f = theme().fg;
  drawButton(8, 56, 224, 40, "Wi-Fi  >", c, f);
  tft.fillRoundRect(8, 104, 224, 56, 6, c);
  drawText("Brightness", 18, 109, 2, f, c);
  setDrawSlider();
  drawButton(8, 168, 224, 40, darkMode ? "Dark theme: ON" : "Dark theme: OFF", c, f);
  drawButton(8, 216, 224, 40, "About " OS_NAME "  >", c, f);
  drawButton(8, 262, 224, 30, "Phone / PC setup  >", theme().accent, TFT_WHITE);
}

static void setScan() {
  setView = SET_WIFI;
  clearContent();
  drawHeader("Wi-Fi");
  drawText("Scanning...", 120, 150, 2, theme().sub, theme().bg, MC_DATUM);
  bool wasConnected = WiFi.status() == WL_CONNECTED;
  if (!wasConnected) WiFi.disconnect();             // a pending connect blocks scanning
  int n = WiFi.scanNetworks();
  netCount = 0;
  for (int i = 0; i < n && netCount < MAX_NETS; i++) {
    String s = WiFi.SSID(i);
    if (!s.length()) continue;
    bool dup = false;
    for (int j = 0; j < netCount; j++) if (s == netName[j]) dup = true;
    if (dup) continue;
    strlcpy(netName[netCount], s.c_str(), 33);
    netRssi[netCount] = WiFi.RSSI(i);
    netOpen[netCount] = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
    netCount++;
  }
  WiFi.scanDelete();
  if (!wasConnected) wifiStart();                  // resume the saved connection
  clearContent();
  drawHeader("Wi-Fi");
  drawButton(4, 27, 44, 20, "<", theme().bg, theme().fg);
  drawButton(176, 27, 60, 20, "Rescan", theme().accent, TFT_WHITE);
  if (!netCount) drawText("No networks found", 120, 150, 2, theme().sub, theme().bg, MC_DATUM);
  for (int i = 0; i < netCount; i++) {
    int y = 54 + i * 34;
    char name[36], info[16];
    tft.fillRoundRect(6, y, 228, 31, 5, theme().card);
    fitText(netName[i], name, sizeof(name), 160, 2);
    drawText(name, 14, y + 8, 2, theme().fg, theme().card);
    snprintf(info, sizeof(info), "%s%d", netOpen[i] ? "open " : "", netRssi[i]);
    drawText(info, 228, y + 8, 2, theme().sub, theme().card, TR_DATUM);
  }
}

static void setJoin(int i) {
  char pass[65] = "";
  if (!netOpen[i] && !keyboardInput("Password", pass, sizeof(pass), false)) {
    if (!goHomeRequested) setScan();
    return;
  }
  clearContent();
  drawHeader("Wi-Fi");
  drawText("Connecting...", 120, 140, 4, theme().fg, theme().bg, MC_DATUM);
  wifiConnect(netName[i], pass);
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) { services(); delay(100); }
  bool ok = WiFi.status() == WL_CONNECTED;
  if (ok) {
    prefs.putString("ssid", netName[i]);
    prefs.putString("pass", pass);
  }
  drawText(ok ? "Connected and saved" : "Failed: check password", 120, 180, 2,
           ok ? TFT_GREEN : TFT_RED, theme().bg, MC_DATUM);
  delay(1500);
  if (!ok) wifiStart();                             // go back to the previous network
  setDrawMain();
}

static void setAboutValues() {
  char line[48];
  uint16_t b = theme().bg, f = theme().fg;
  tft.fillRect(0, 120, SCREEN_W, 130, b);
  snprintf(line, sizeof(line), "Free heap: %u B", (unsigned)ESP.getFreeHeap());
  drawText(line, 120, 130, 2, f, b, MC_DATUM);
  snprintf(line, sizeof(line), "Largest block: %u B", (unsigned)ESP.getMaxAllocHeap());
  drawText(line, 120, 152, 2, f, b, MC_DATUM);
  bool up = WiFi.status() == WL_CONNECTED;
  IPAddress ip = WiFi.localIP();
  if (up) snprintf(line, sizeof(line), "IP: %u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
  else strlcpy(line, "IP: not connected", sizeof(line));
  drawText(line, 120, 174, 2, f, b, MC_DATUM);
  snprintf(line, sizeof(line), "Uptime: %lu min", (unsigned long)(millis() / 60000));
  drawText(line, 120, 196, 2, f, b, MC_DATUM);
  aboutLast = millis();
}

static void setDrawAbout() {
  setView = SET_ABOUT;
  clearContent();
  drawHeader("About");
  drawButton(4, 27, 44, 20, "<", theme().bg, theme().fg);
  drawText(OS_NAME, 120, 76, 4, theme().accent, theme().bg, MC_DATUM);
  drawText("Version " OS_VERSION, 120, 100, 2, theme().sub, theme().bg, MC_DATUM);
  setAboutValues();
}

void settingsEnter() {
  if (setStartView == SET_ABOUT) setDrawAbout(); else setDrawMain();
  setStartView = SET_MAIN;
}

void settingsTick(const Touch& t) {
  if (setView == SET_MAIN) {
    if (t.down && inRect(t, 8, 126, 224, 34)) {
      uint8_t v = map(constrain(t.x, 20, 220), 20, 220, 10, 255);
      if (v != brightness) { brightness = v; setBrightness(v); setDrawSlider(); brightDirty = true; }
      return;
    }
    if (!t.down && brightDirty) { prefs.putUChar("bright", brightness); brightDirty = false; }
    if (hit(t, 8, 56, 224, 40)) { flashRect(8, 56, 224, 40, theme().card); setScan(); }
    else if (tapButton(t, 8, 168, 224, 40, theme().card)) {
      darkMode = !darkMode;
      prefs.putBool("dark", darkMode);
      setDrawMain();
    } else if (tapButton(t, 8, 262, 224, 30, theme().accent)) {
      runSetupPortal();
      if (!goHomeRequested) setDrawMain();
    } else if (hit(t, 8, 216, 224, 40)) { flashRect(8, 216, 224, 40, theme().card); setDrawAbout(); }
  } else if (setView == SET_WIFI) {
    if (tapButton(t, 4, 27, 44, 20, theme().bg)) setDrawMain();
    else if (tapButton(t, 176, 27, 60, 20, theme().accent)) setScan();
    else if (t.tapped && t.y >= 54) {
      int i = (t.y - 54) / 34;
      if (i < netCount) { flashRect(6, 54 + i * 34, 228, 31, theme().card); setJoin(i); }
    }
  } else {
    if (tapButton(t, 4, 27, 44, 20, theme().bg)) setDrawMain();
    else if (millis() - aboutLast > 2000) setAboutValues();
  }
}

// =====================================================================
//  NOTES
// =====================================================================
static char noteText[513] = "";
static bool noteClearArmed = false;

static void noteLoad() {
  noteText[0] = 0;
  if (!prefs.getBool("nvsNewer", false)) {
    SdSession sd;
    if (sd.ok && SD.exists("/notes.txt")) {
      File f = SD.open("/notes.txt", FILE_READ);
      if (f) {
        size_t n = f.read((uint8_t*)noteText, sizeof(noteText) - 1);
        noteText[n] = 0;
        return;
      }
    }
  }
  if (prefs.isKey("note")) prefs.getString("note", noteText, sizeof(noteText));
}

static const char* noteSave() {
  bool onSd = false;
  {
    SdSession sd;
    if (sd.ok) {
      File f = SD.open("/notes.txt", FILE_WRITE);
      if (f) onSd = f.print(noteText) == strlen(noteText);
    }
  }
  prefs.putString("note", noteText);                // backup copy
  prefs.putBool("nvsNewer", !onSd);
  return onSd ? "Saved to SD card" : "Saved to internal memory";
}

static void noteDraw(const char* status) {
  clearContent();
  drawHeader("Notes");
  drawWrapped(noteText[0] ? noteText : "Tap Edit to write a note.", 8, 56, 222, 12,
              theme().fg, theme().bg, false, false);
  drawText(status, 120, 264, 2, theme().sub, theme().bg, MC_DATUM);
  drawButton(8, 274, 108, 20, "Edit", theme().accent, TFT_WHITE);
  drawButton(124, 274, 108, 20, "Clear", theme().card, TFT_RED);
  noteClearArmed = false;
}

void notesEnter() { noteLoad(); noteDraw(""); }

void notesTick(const Touch& t) {
  if (tapButton(t, 8, 274, 108, 20, theme().accent)) {
    if (keyboardInput("Edit note", noteText, sizeof(noteText), true)) noteDraw(noteSave());
    else if (!goHomeRequested) noteDraw("Not changed");
  } else if (tapButton(t, 124, 274, 108, 20, theme().card)) {
    if (!noteClearArmed) {
      noteClearArmed = true;
      drawButton(124, 274, 108, 20, "Sure?", TFT_RED, TFT_WHITE);
    } else {
      noteText[0] = 0;
      noteDraw(noteSave());
    }
  }
}

// =====================================================================
//  CALCULATOR
// =====================================================================
static const char* const CALC_KEYS[5][4] = {
  { "C", "+/-", "DEL", "/" }, { "7", "8", "9", "*" }, { "4", "5", "6", "-" },
  { "1", "2", "3", "+" },     { "0", "0",  ".", "=" }
};
static char   calcDisp[20] = "0";
static double calcAcc = 0;
static char   calcOp = 0;
static bool   calcFresh = true;

static void calcShow() {
  tft.fillRect(0, STATUS_H, SCREEN_W, 74, theme().bg);
  bool big = strlen(calcDisp) <= 8 && !strpbrk(calcDisp, "Ee+");   // font 6 is digits only
  drawText(calcDisp, 230, 62, big ? 6 : 4, theme().fg, theme().bg, MR_DATUM);
}

static void calcKey(int r, int c, bool pressed) {
  int x = 4 + c * 59, y = 100 + r * 39, w = 55;
  if (r == 4 && c < 2) { x = 4; w = 114; }          // double-width zero
  uint16_t fill = c == 3 ? C565(255, 149, 0) : r == 0 ? C565(150, 150, 158) : theme().card;
  uint16_t fg = (c == 3 || r == 0) ? TFT_WHITE : theme().fg;
  if (pressed) { fill = TFT_WHITE; fg = TFT_BLACK; }
  drawButton(x, y, w, 36, CALC_KEYS[r][c], fill, fg, 4);
}

static void calcFormat(double v) {
  if (isnan(v) || isinf(v)) strcpy(calcDisp, "Error");
  else snprintf(calcDisp, sizeof(calcDisp), "%.10g", v);
}

static void calcApply() {
  double v = atof(calcDisp);
  if (calcOp == '+') calcAcc += v;
  else if (calcOp == '-') calcAcc -= v;
  else if (calcOp == '*') calcAcc *= v;
  else if (calcOp == '/') calcAcc = v == 0 ? NAN : calcAcc / v;
  else calcAcc = v;
}

static void calcPress(const char* k) {
  if (!strcmp(calcDisp, "Error") && k[0] != 'C') return;
  size_t len = strlen(calcDisp);
  if (isdigit((unsigned char)k[0]) || k[0] == '.') {
    if (calcFresh) { strcpy(calcDisp, k[0] == '.' ? "0." : k); calcFresh = false; }
    else if (len < 12 && !(k[0] == '.' && strchr(calcDisp, '.'))) {
      if (!strcmp(calcDisp, "0") && k[0] != '.') strcpy(calcDisp, k);
      else strcat(calcDisp, k);
    }
  } else if (k[0] == 'C') {
    strcpy(calcDisp, "0"); calcAcc = 0; calcOp = 0; calcFresh = true;
  } else if (!strcmp(k, "+/-")) {
    calcFormat(-atof(calcDisp));
    if (!strcmp(calcDisp, "-0")) strcpy(calcDisp, "0");
  } else if (!strcmp(k, "DEL")) {
    if (!calcFresh) {
      if (len > 1) calcDisp[len - 1] = 0;
      if (len <= 1 || !strcmp(calcDisp, "-")) strcpy(calcDisp, "0");
    }
  } else if (k[0] == '=') {
    if (calcOp) { calcApply(); calcFormat(calcAcc); calcOp = 0; }
    calcFresh = true;
  } else {                                           // + - * /
    if (!calcFresh || !calcOp) { calcApply(); calcFormat(calcAcc); }
    calcOp = k[0];
    calcFresh = true;
  }
}

void calcEnter() {
  clearContent();
  calcShow();
  for (int r = 0; r < 5; r++)
    for (int c = 0; c < 4; c++)
      if (!(r == 4 && c == 1)) calcKey(r, c, false);
}

void calcTick(const Touch& t) {
  if (!t.tapped || t.y < 100) return;
  int r = (t.y - 100) / 39, c = (t.x - 4) / 59;
  if (r > 4 || c < 0 || c > 3) return;
  if (r == 4 && c == 1) c = 0;
  calcKey(r, c, true);
  delay(60);
  calcKey(r, c, false);
  calcPress(CALC_KEYS[r][c]);
  calcShow();
}

// =====================================================================
//  CLOCK / STOPWATCH / TIMER
// =====================================================================
static int      clkTab = 0;
static bool     swRunning = false;
static uint32_t swStart = 0, swAccum = 0, clkLast = 0;
static char     clkShown[16] = "";

static void clkDraw() {
  clearContent();
  const char* tabs[3] = { "Clock", "Stopwatch", "Timer" };
  for (int i = 0; i < 3; i++)
    drawButton(2 + i * 79, 28, 77, 26, tabs[i], i == clkTab ? theme().accent : theme().card,
               i == clkTab ? TFT_WHITE : theme().fg);
  if (clkTab == 1) {
    drawButton(16, 200, 100, 44, swRunning ? "Stop" : "Start", swRunning ? TFT_RED : theme().accent, TFT_WHITE);
    drawButton(124, 200, 100, 44, "Reset", theme().card, theme().fg);
  } else if (clkTab == 2) {
    drawButton(8, 160, 70, 34, "+10 s", theme().card, theme().fg);
    drawButton(85, 160, 70, 34, "+1 min", theme().card, theme().fg);
    drawButton(162, 160, 70, 34, "+5 min", theme().card, theme().fg);
    drawButton(16, 210, 100, 44, cdRunning ? "Pause" : "Start", theme().accent, TFT_WHITE);
    drawButton(124, 210, 100, 44, cdAlarm ? "Stop alarm" : "Reset", cdAlarm ? TFT_RED : theme().card,
               cdAlarm ? TFT_WHITE : theme().fg);
  }
  clkShown[0] = 0;
}

static void clkValue() {
  char s[16], extra[32] = "";
  if (clkTab == 0) {
    clockString(s, sizeof(s), true);
    if (timeValid()) {
      time_t now = time(nullptr); struct tm tmv; localtime_r(&now, &tmv);
      strftime(extra, sizeof(extra), "%A, %B %d", &tmv);
    } else strcpy(extra, "Uptime (no network time)");
  } else if (clkTab == 1) {
    uint32_t ms = swAccum + (swRunning ? millis() - swStart : 0);
    snprintf(s, sizeof(s), "%02u:%02u.%u", (unsigned)(ms / 60000 % 100), (unsigned)(ms / 1000 % 60),
             (unsigned)(ms / 100 % 10));
  } else {
    uint32_t left = cdRemainMs;
    if (cdRunning) left = (int32_t)(cdEndMs - millis()) > 0 ? cdEndMs - millis() : 0;
    uint32_t sec = (left + 999) / 1000;
    snprintf(s, sizeof(s), "%02u:%02u", (unsigned)(sec / 60), (unsigned)(sec % 60));
  }
  if (!strcmp(s, clkShown)) return;
  strlcpy(clkShown, s, sizeof(clkShown));
  tft.setTextPadding(236);
  drawText(s, 120, 110, 6, cdAlarm && clkTab == 2 ? TFT_RED : theme().fg, theme().bg, MC_DATUM);
  if (clkTab == 0) drawText(extra, 120, 160, 2, theme().sub, theme().bg, MC_DATUM);
  tft.setTextPadding(0);
}

void clockEnter() {
  if (cdAlarm) clkTab = 2;
  clkDraw();
}

void clockTick(const Touch& t) {
  static bool alarmShown = false;
  if (cdAlarm != alarmShown) { alarmShown = cdAlarm; clkDraw(); }
  if (t.tapped && t.y >= 26 && t.y < 58) { clkTab = constrain(t.x / 80, 0, 2); clkDraw(); }
  else if (clkTab == 1) {
    if (tapButton(t, 16, 200, 100, 44, theme().bg)) {
      if (swRunning) swAccum += millis() - swStart; else swStart = millis();
      swRunning = !swRunning;
      clkDraw();
    } else if (tapButton(t, 124, 200, 100, 44, theme().card)) { swRunning = false; swAccum = 0; clkDraw(); }
  } else if (clkTab == 2) {
    uint32_t add = hit(t, 8, 160, 70, 34) ? 10000 : hit(t, 85, 160, 70, 34) ? 60000 :
                   hit(t, 162, 160, 70, 34) ? 300000 : 0;
    if (add) {
      flashRect(t.x < 80 ? 8 : t.x < 160 ? 85 : 162, 160, 70, 34, theme().card);
      if (cdRunning) cdEndMs += add;
      else cdRemainMs = min((uint32_t)(cdRemainMs + add), (uint32_t)5999000);
    } else if (tapButton(t, 16, 210, 100, 44, theme().accent)) {
      if (cdRunning) { cdRemainMs = cdEndMs - millis(); cdRunning = false; }
      else if (cdRemainMs) { cdEndMs = millis() + cdRemainMs; cdRunning = true; cdAlarm = false; }
      clkDraw();
    } else if (tapButton(t, 124, 210, 100, 44, theme().card)) {
      cdRunning = false; cdAlarm = false; cdRemainMs = 60000;
      clkDraw();
    }
  }
  if (millis() - clkLast >= 50) { clkLast = millis(); clkValue(); }
}

// =====================================================================
//  WEATHER  (Open-Meteo over plain HTTP: no key, no extra TLS memory)
// =====================================================================
static float    wxTemp = 0;
static int      wxCode = -1;
static uint32_t wxFetched = 0;

static const char* wxName(int c) {
  if (c == 0) return "Clear";
  if (c <= 2) return "Partly cloudy";
  if (c == 3) return "Overcast";
  if (c <= 48) return "Fog";
  if (c <= 57) return "Drizzle";
  if (c <= 67) return "Rain";
  if (c <= 77) return "Snow";
  if (c <= 82) return "Showers";
  if (c <= 86) return "Snow showers";
  return "Thunderstorm";
}

static void wxSun(int x, int y, int r) {
  uint16_t c = C565(255, 200, 0);
  tft.fillCircle(x, y, r, c);
  for (int a = 0; a < 360; a += 45) {
    float ca = cos(a * DEG_TO_RAD), sa = sin(a * DEG_TO_RAD);
    tft.drawWideLine(x + ca * (r + 5), y + sa * (r + 5), x + ca * (r + 14), y + sa * (r + 14), 3, c, theme().bg);
  }
}

static void wxCloud(int x, int y, uint16_t c) {
  tft.fillCircle(x - 22, y + 6, 18, c);
  tft.fillCircle(x + 2, y - 8, 26, c);
  tft.fillCircle(x + 26, y + 6, 18, c);
  tft.fillRect(x - 22, y + 6, 49, 19, c);
}

static void wxIcon(int code) {
  const int x = 120, y = 104;
  uint16_t white = C565(205, 210, 220), grey = C565(130, 135, 150);
  if (code == 0) wxSun(x, y, 24);
  else if (code <= 2) { wxSun(x + 20, y - 20, 16); wxCloud(x - 6, y + 6, white); }
  else if (code == 3) wxCloud(x, y, grey);
  else if (code <= 48) {
    for (int i = 0; i < 5; i++) tft.fillRoundRect(x - 45 + (i % 2) * 10, y - 28 + i * 13, 80, 6, 3, grey);
  } else {
    wxCloud(x, y - 14, grey);
    bool snow = (code >= 71 && code <= 77) || code == 85 || code == 86;
    if (code >= 95) {
      tft.fillTriangle(x + 4, y + 12, x - 12, y + 36, x + 2, y + 34, TFT_YELLOW);
      tft.fillTriangle(x + 8, y + 28, x - 6, y + 32, x - 6, y + 52, TFT_YELLOW);
    } else {
      for (int i = -1; i <= 1; i++) {
        if (snow) tft.fillCircle(x + i * 24, y + 28 + (i == 0) * 8, 4, TFT_WHITE);
        else tft.drawWideLine(x + i * 24, y + 18, x + i * 24 - 8, y + 36, 3, C565(60, 150, 255), theme().bg);
      }
    }
  }
}

static void wxDraw(const char* status) {
  clearContent();
  drawHeader(WEATHER_CITY);
  if (wxCode >= 0) {
    wxIcon(wxCode);
    char s[16];
    snprintf(s, sizeof(s), "%.0f %s", wxTemp, USE_FAHRENHEIT ? "F" : "C");
    drawText(s, 120, 188, 4, theme().fg, theme().bg, MC_DATUM);
    drawText(wxName(wxCode), 120, 218, 4, theme().sub, theme().bg, MC_DATUM);
  }
  drawText(status, 120, 246, 2, theme().sub, theme().bg, MC_DATUM);
  drawButton(70, 260, 100, 30, "Refresh", theme().accent, TFT_WHITE);
}

static void wxFetch() {
  if (WiFi.status() != WL_CONNECTED) { wxDraw("No Wi-Fi connection"); return; }
  wxDraw("Updating...");
  char url[200];
  snprintf(url, sizeof(url),
           "http://api.open-meteo.com/v1/forecast?latitude=%s&longitude=%s&current=temperature_2m,weather_code%s",
           WEATHER_LAT, WEATHER_LON, USE_FAHRENHEIT ? "&temperature_unit=fahrenheit" : "");
  WiFiClient client;
  HTTPClient http;
  http.useHTTP10(true);
  http.setTimeout(6000);
  bool ok = false;
  if (http.begin(client, url) && http.GET() == HTTP_CODE_OK) {
    StaticJsonDocument<96> filter;
    filter["current"]["temperature_2m"] = true;
    filter["current"]["weather_code"] = true;
    StaticJsonDocument<256> doc;
    if (!deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter)) &&
        !doc["current"]["temperature_2m"].isNull()) {
      wxTemp = doc["current"]["temperature_2m"].as<float>();
      wxCode = doc["current"]["weather_code"].as<int>();
      wxFetched = millis();
      ok = true;
    }
  }
  http.end();
  wxDraw(ok ? "Updated just now" : "Update failed");
}

void weatherEnter() {
  if (wxCode < 0 || millis() - wxFetched > 600000UL) wxFetch();
  else wxDraw("Updated recently");
}

void weatherTick(const Touch& t) {
  if (hit(t, 70, 258, 100, 36)) { flashRect(70, 260, 100, 30, theme().accent); wxFetch(); }
}

// =====================================================================
//  VIDEOS  (.gif files in /videos, up to 240x272)
// =====================================================================
#define MAX_VIDEOS 24
#define VIDEO_NAME 128           // longer file names are skipped
static char videoName[MAX_VIDEOS][VIDEO_NAME];
static int  videoCount = 0, videoPage = 0;

static bool videoScan() {
  videoCount = 0;
  SdSession sd;
  if (!sd.ok) return false;
  File dir = SD.open("/videos");
  if (!dir || !dir.isDirectory()) return true;
  for (File f = dir.openNextFile(); f && videoCount < MAX_VIDEOS; f = dir.openNextFile()) {
    const char* n = f.name();
    const char* slash = strrchr(n, '/');
    if (slash) n = slash + 1;
    size_t len = strlen(n);
    if (!f.isDirectory() && len > 4 && len < VIDEO_NAME && n[0] != '.' && !strcasecmp(n + len - 4, ".gif"))
      strcpy(videoName[videoCount++], n);
    else Serial.printf("[B4TOS] Videos: skipped %s\n", n);
  }
  return true;
}

static void videoList(bool sdOk) {
  clearContent();
  drawHeader("Videos");
  if (!videoCount) {
    drawText(sdOk ? "No .gif files in /videos" : "No SD card found", 120, 150, 2, theme().sub, theme().bg, MC_DATUM);
    return;
  }
  for (int i = 0; i < 6 && videoPage * 6 + i < videoCount; i++) {
    char name[VIDEO_NAME + 4];
    int y = 54 + i * 34;
    tft.fillRoundRect(6, y, 228, 31, 5, theme().card);
    fitText(videoName[videoPage * 6 + i], name, sizeof(name), 210, 2);
    drawText(name, 14, y + 8, 2, theme().fg, theme().card);
  }
  if (videoCount > 6) {
    drawButton(30, 264, 80, 28, "Prev", theme().card, theme().fg);
    drawButton(130, 264, 80, 28, "Next", theme().card, theme().fg);
  }
}

// Read touch while the SD card stays mounted: swap the shared SPI pins and swap back
static Touch touchDuringVideo() {
  digitalWrite(PIN_SD_CS, HIGH);
  vspi.end();
  vspi.begin(TP_CLK, TP_MISO, TP_MOSI, -1);
  Touch t = readTouch();
  vspi.end();
  vspi.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, -1);
  return t;
}

// ---------- AnimatedGIF callbacks ----------
static File gifFile;
static int  gifX = 0, gifY = 0;

static void* gifOpen(const char* name, int32_t* size) {
  gifFile = SD.open(name, FILE_READ);
  if (!gifFile) return nullptr;
  *size = gifFile.size();
  return &gifFile;
}
static void gifClose(void* handle) { gifFile.close(); }
static int32_t gifRead(GIFFILE* g, uint8_t* buf, int32_t len) {
  if (len > g->iSize - g->iPos) len = g->iSize - g->iPos;
  if (len <= 0) return 0;
  int32_t n = gifFile.read(buf, len);
  g->iPos = gifFile.position();
  return n;
}
static int32_t gifSeek(GIFFILE* g, int32_t pos) {
  gifFile.seek(pos);
  g->iPos = gifFile.position();
  return g->iPos;
}

// Called once per line of each frame
static void gifDraw(GIFDRAW* d) {
  static uint16_t line[SCREEN_W];
  int x = gifX + d->iX, y = gifY + d->iY + d->y, w = d->iWidth;
  if (x + w > SCREEN_W) w = SCREEN_W - x;
  if (w <= 0 || y >= HOMEBAR_Y) return;
  uint8_t* s = d->pPixels;
  bool clear = d->ucHasTransparency;
  if (d->ucDisposalMethod == 2 && clear) {          // "restore to background" frames
    for (int i = 0; i < w; i++) if (s[i] == d->ucTransparent) s[i] = d->ucBackground;
    clear = false;
  }
  int i = 0;
  while (i < w) {                                   // push runs, leaving transparent pixels alone
    while (clear && i < w && s[i] == d->ucTransparent) i++;
    int start = i, n = 0;
    while (i < w && !(clear && s[i] == d->ucTransparent)) line[n++] = d->pPalette[s[i++]];
    if (n) tft.pushImage(x + start, y, n, 1, line);
  }
}

// Loops one GIF. Returns true for "next video". err is set if it cannot play.
static bool videoPlay(const char* name, const char*& err) {
  err = nullptr;
  SdSession sd;
  if (!sd.ok) { err = "No SD card"; return false; }
  AnimatedGIF* gif = new (std::nothrow) AnimatedGIF;     // large, so only while playing
  if (!gif) { err = "Not enough memory"; return false; }
  char path[VIDEO_NAME + 10];
  snprintf(path, sizeof(path), "/videos/%s", name);
  gif->begin(LITTLE_ENDIAN_PIXELS);
  if (!gif->open(path, gifOpen, gifClose, gifRead, gifSeek, gifDraw)) {
    err = "Cannot read this GIF";
    delete gif;
    return false;
  }
  const int areaH = HOMEBAR_Y - STATUS_H;
  int w = gif->getCanvasWidth(), h = gif->getCanvasHeight();
  bool next = false;
  if (w > SCREEN_W || h > areaH) {
    err = "GIF too big: reconvert";
  } else {
    gifX = (SCREEN_W - w) / 2;
    gifY = STATUS_H + (areaH - h) / 2;
    bool swap = tft.getSwapBytes();
    tft.setSwapBytes(true);
    tft.fillRect(0, STATUS_H, SCREEN_W, areaH, TFT_BLACK);
    bool paused = false;
    int frames = 0;
    uint32_t due = millis();
    while (true) {
      services();
      Touch t = touchDuringVideo();
      if (t.tapped) {
        if (t.y >= HOMEBAR_Y) { goHomeRequested = true; break; }
        if (t.x < 80) break;                        // left: back to the list
        if (t.x > 160) { next = true; break; }      // right: next video
        paused = !paused;                           // middle: pause
        due = millis();
      }
      if (paused || (int32_t)(millis() - due) < 0) { delay(2); continue; }
      uint32_t start = millis();
      int wait = 0;
      int more = gif->playFrame(false, &wait);
      if (more < 0 || (more == 0 && !frames && gif->getLastError() != GIF_SUCCESS)) {
        err = "GIF is damaged";
        break;
      }
      frames++;
      due = start + (wait > 0 ? wait : 100);
      if (more == 0) { gif->reset(); frames = 0; }  // loop
    }
    tft.setSwapBytes(swap);
  }
  gif->close();
  delete gif;
  return next;
}

static void videoWatch(int i) {
  const char* err = nullptr;
  while (videoPlay(videoName[i], err) && !err) i = (i + 1) % videoCount;
  if (err) {
    clearContent();
    drawText(err, 120, 160, 2, TFT_RED, theme().bg, MC_DATUM);
    delay(2000);
  }
  if (!goHomeRequested) videoList(true);
}

void videosEnter() {
  videoPage = 0;
  clearContent();
  drawText("Reading SD card...", 120, 150, 2, theme().sub, theme().bg, MC_DATUM);
  bool ok = videoScan();
  videoList(ok);
}

void videosTick(const Touch& t) {
  if (!t.tapped) return;
  if (videoCount > 6 && t.y >= 260) {
    int pages = (videoCount + 5) / 6;
    flashRect(t.x < 120 ? 30 : 130, 264, 80, 28, theme().card);
    videoPage = (videoPage + (t.x < 120 ? pages - 1 : 1)) % pages;
    videoList(true);
  } else if (t.y >= 54 && t.y < 258) {
    int row = (t.y - 54) / 34, i = videoPage * 6 + row;
    if (i < videoCount) { flashRect(6, 54 + row * 34, 228, 31, theme().card); videoWatch(i); }
  }
}

// =====================================================================
//  PONG
// =====================================================================
#define PW     46
#define PY_CPU 46
#define PY_YOU 280
static float    bx, by, vx, vy, cpuX;
static int      youX, youOld, cpuOld, scoreYou, scoreCpu;
static bool     pongPlaying = false, pongOver = false;
static uint32_t pongLast = 0;

static void pongScore() {
  char s[24];
  snprintf(s, sizeof(s), "CPU %d    YOU %d", scoreCpu, scoreYou);
  tft.fillRect(0, STATUS_H, SCREEN_W, 18, TFT_BLACK);
  drawText(s, 120, 33, 2, TFT_WHITE, TFT_BLACK, MC_DATUM);
}

static void pongServe(int dir) {
  bx = 117; by = 160;
  vx = random(0, 2) ? 1.6f : -1.6f;
  vy = 2.4f * dir;
}

static void pongReset() {
  tft.fillRect(0, STATUS_H, SCREEN_W, HOMEBAR_Y - STATUS_H, TFT_BLACK);
  scoreYou = scoreCpu = 0;
  youX = youOld = cpuOld = 97; cpuX = 97;
  pongServe(1);
  pongPlaying = pongOver = false;
  pongScore();
  tft.fillRect(youX, PY_YOU, PW, 6, TFT_WHITE);
  tft.fillRect((int)cpuX, PY_CPU, PW, 6, TFT_WHITE);
  drawText("Tap to start, drag to move", 120, 190, 2, TFT_LIGHTGREY, TFT_BLACK, MC_DATUM);
}

void pongEnter() { pongReset(); }

void pongTick(const Touch& t) {
  if (t.down && t.y > 60) youX = constrain(t.x - PW / 2, 0, SCREEN_W - PW);
  if (!pongPlaying) {
    if (t.tapped) {
      if (pongOver) pongReset();
      tft.fillRect(0, 180, SCREEN_W, 20, TFT_BLACK);
      pongPlaying = true;
    }
    return;
  }
  if (millis() - pongLast < 16) return;              // about 60 fps
  pongLast = millis();

  tft.fillRect((int)bx, (int)by, 6, 6, TFT_BLACK);
  bx += vx; by += vy;
  if (bx <= 0)   { bx = 0;   vx = fabsf(vx); }
  if (bx >= 234) { bx = 234; vx = -fabsf(vx); }
  float target = bx + 3 - PW / 2;                    // CPU speed is capped, so it can miss
  cpuX = constrain(cpuX + constrain(target - cpuX, -1.9f, 1.9f), 0.0f, (float)(SCREEN_W - PW));

  if (vy > 0 && by + 6 >= PY_YOU && by < PY_YOU + 6 && bx + 6 >= youX && bx <= youX + PW) {
    vy = -min(fabsf(vy) * 1.05f, 5.0f);
    vx = (bx + 3 - (youX + PW / 2)) / 8.0f;
    by = PY_YOU - 6;
  }
  if (vy < 0 && by <= PY_CPU + 6 && by > PY_CPU && bx + 6 >= cpuX && bx <= cpuX + PW) {
    vy = fabsf(vy);
    by = PY_CPU + 6;
  }
  if (by > 290 || by < 42) {
    if (by > 290) { scoreCpu++; pongServe(-1); } else { scoreYou++; pongServe(1); }
    pongScore();
    if (scoreYou >= 7 || scoreCpu >= 7) {
      pongPlaying = false; pongOver = true;
      drawText(scoreYou > scoreCpu ? "You win! Tap" : "CPU wins. Tap", 120, 190, 2, TFT_YELLOW, TFT_BLACK, MC_DATUM);
      return;
    }
  }
  if (youX != youOld) { tft.fillRect(youOld, PY_YOU, PW, 6, TFT_BLACK); youOld = youX; }
  if ((int)cpuX != cpuOld) { tft.fillRect(cpuOld, PY_CPU, PW, 6, TFT_BLACK); cpuOld = (int)cpuX; }
  tft.fillRect(youOld, PY_YOU, PW, 6, TFT_WHITE);
  tft.fillRect(cpuOld, PY_CPU, PW, 6, TFT_WHITE);
  tft.fillRect((int)bx, (int)by, 6, 6, TFT_YELLOW);
}
