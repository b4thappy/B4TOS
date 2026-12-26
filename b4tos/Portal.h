// B4TOS - Portal.h : WiFiManager setup page for Wi-Fi and Spotify keys (replaces secrets.h)
#pragma once
#include "Config.h"
#include "SpotifyApp.h"
#include <WiFiManager.h>      // by tzapu

#define PORTAL_SSID "B4TOS-Setup"

// Strip spaces and line breaks picked up while pasting. A blank field keeps the old value.
static void portalStore(const char* key, const char* value) {
  char clean[256];
  size_t n = 0;
  for (; *value && n < sizeof(clean) - 1; value++)
    if (!isspace((unsigned char)*value)) clean[n++] = *value;
  clean[n] = 0;
  if (n) prefs.putString(key, clean);
}

static void portalScreen(const char* password) {
  uint16_t f = theme().fg, s = theme().sub, b = theme().bg;
  char line[40];
  clearContent();
  drawHeader("Phone / PC setup");
  drawText("1. Join this Wi-Fi network:", 10, 58, 2, s, b);
  drawText(PORTAL_SSID, 120, 86, 4, theme().accent, b, MC_DATUM);
  snprintf(line, sizeof(line), "Password: %s", password);
  drawText(line, 120, 112, 2, f, b, MC_DATUM);
  drawText("2. Browse to 192.168.4.1", 10, 132, 2, s, b);
  drawText("3. Setup: Spotify keys, Save", 10, 156, 2, s, b);
  drawText("4. Back, then Configure WiFi", 10, 180, 2, s, b);
  drawButton(70, 258, 100, 32, "Done", theme().accent, TFT_WHITE);
}

// Runs until Wi-Fi connects, or Done / Home / the page's Exit button is pressed
void runSetupPortal() {
  WiFiManagerParameter fId("spid", "Spotify client ID (blank = keep)", "", 63);
  WiFiManagerParameter fSecret("spsec", "Spotify client secret (blank = keep)", "", 63, "type='password'");
  WiFiManagerParameter fToken("sptok", "Spotify refresh token (blank = keep)", "", 255, "type='password'");
  WiFiManagerParameter fMarket("spmkt", "Country code, e.g. US", "", 2);
  WiFiManager wm;
  wm.setDebugOutput(false);                 // keeps passwords out of the Serial Monitor
  wm.addParameter(&fId);
  wm.addParameter(&fSecret);
  wm.addParameter(&fToken);
  wm.addParameter(&fMarket);
  const char* menu[] = { "param", "wifi", "exit" };
  wm.setMenu(menu, 3);
  wm.setParamsPage(true);                   // keys get their own "Setup" page

  bool saved = false;
  wm.setSaveParamsCallback([&]() {
    portalStore("spid",  fId.getValue());
    portalStore("spsec", fSecret.getValue());
    portalStore("sptok", fToken.getValue());
    portalStore("spmkt", fMarket.getValue());
    spotifyApplyKeys();
    saved = true;
  });

  char password[9];                         // new each time, so the hotspot is not open
  snprintf(password, sizeof(password), "%08u", (unsigned)(esp_random() % 100000000u));
  portalScreen(password);

  if (WiFi.status() != WL_CONNECTED) WiFi.disconnect();   // stop retries upsetting the hotspot
  wm.setConfigPortalBlocking(false);
  wm.startConfigPortal(PORTAL_SSID, password);

  while (true) {
    bool connected = wm.process();
    if (saved) {
      saved = false;
      drawText(spHasKeys ? "Spotify keys saved" : "Some keys are still missing", 120, 224, 2,
               spHasKeys ? TFT_GREEN : TFT_RED, theme().bg, MC_DATUM);
    }
    services();
    Touch t = readTouch();
    if (t.tapped && t.y >= HOMEBAR_Y) { goHomeRequested = true; break; }
    if (tapButton(t, 70, 258, 100, 32, theme().accent)) break;
    if (connected || !wm.getConfigPortalActive()) break;
    delay(5);
  }
  if (wm.getConfigPortalActive()) wm.stopConfigPortal();

  if (WiFi.status() == WL_CONNECTED) {      // remember it the same way the on-screen Wi-Fi does
    prefs.putString("ssid", WiFi.SSID().c_str());
    prefs.putString("pass", WiFi.psk().c_str());
  }
  WiFi.mode(WIFI_STA);
  if (WiFi.status() != WL_CONNECTED) wifiStart();
}
