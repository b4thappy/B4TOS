// B4TOS - SpotifyApp.h : portrait Now Playing with album art, playlists and volume
// The Home bar (handled in B4TOS.ino) works from every view in here.
#pragma once
#include "Config.h"
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <SpotifyArduino.h>
#include <TJpg_Decoder.h>

#define SP_POLL_MS   4000
#define SP_ART_MAX  60000           // largest cover download accepted, in bytes
#define SP_ART_X       45
#define SP_ART_Y       28
#define SP_ART        150

#define SP_GREEN    C565(30, 215, 96)
#define SP_GREY     C565(179, 179, 179)
#define SP_DARKGREY C565(64, 64, 64)
#define SP_BG       C565(33, 49, 61)

SpotifyArduino spotify(secureClient);          // keys are loaded by spotifyApplyKeys()

// Entered on the setup page and kept in flash
static char spId[64], spSecret[64], spToken[256], spMarket[3] = "US";
static bool spHasKeys = false;

struct SpTrack {
  char title[101], artist[101], album[101], art[128];
  bool playing;
  long progress, duration;
};

static SpTrack  spNow = {};
static char     spShownTitle[101], spShownArtist[101], spShownSub[101], spShownArt[128];
static char     spMsg[48] = "";
static uint16_t spBg = SP_BG;
static bool     spAuthed = false, spShuffle = false, spInLists = false, spVolOpen = false;
static bool     spShownPlaying = false, spShownShuffle = false;
static int      spVolume = -1, spPolls = 0, spTitleW = 0, spOffset = 0;
static uint32_t spNextPoll = 0, spBase = 0, spNextAuth = 0, spLastBar = 0, spLastScroll = 0, spVolAt = 0;

static char spListName[6][48], spListUri[6][80];
static int  spListCount = 0;
static bool spListsOk = false;

static void spReadKey(const char* key, char* out, size_t cap) {
  if (prefs.isKey(key)) prefs.getString(key, out, cap);
}

void spotifyApplyKeys() {
  spId[0] = spSecret[0] = spToken[0] = 0;
  spReadKey("spid", spId, sizeof(spId));
  spReadKey("spsec", spSecret, sizeof(spSecret));
  spReadKey("sptok", spToken, sizeof(spToken));
  spReadKey("spmkt", spMarket, sizeof(spMarket));
  spHasKeys = spId[0] && spSecret[0] && spToken[0];
  if (spHasKeys) spotify.lateInit(spId, spSecret, spToken);
  spAuthed = spListsOk = false;                 // sign in again with the new keys
  spNextAuth = 0;
}

// ---------- Library callbacks: copy everything, the pointers die afterwards ----------
static void spOnPlaying(CurrentlyPlaying c) {
  asciiFold(c.trackName, spNow.title, sizeof(spNow.title));
  asciiFold(c.albumName, spNow.album, sizeof(spNow.album));
  char joined[160] = "";
  for (int i = 0; i < c.numArtists && i < SPOTIFY_MAX_NUM_ARTISTS; i++) {
    if (!c.artists[i].artistName) continue;
    if (joined[0]) strlcat(joined, ", ", sizeof(joined));
    strlcat(joined, c.artists[i].artistName, sizeof(joined));
  }
  asciiFold(joined, spNow.artist, sizeof(spNow.artist));
  int best = 100000;
  spNow.art[0] = 0;
  for (int i = 0; i < c.numImages; i++) {               // closest to 300 px
    int diff = abs(c.albumImages[i].width - 300);
    if (diff < best && c.albumImages[i].url) { best = diff; strlcpy(spNow.art, c.albumImages[i].url, sizeof(spNow.art)); }
  }
  spNow.playing  = c.isPlaying;
  spNow.progress = c.progressMs;
  spNow.duration = c.durationMs;
}

static void spOnDetails(PlayerDetails d) {
  spShuffle = d.shuffleState;
  spVolume  = d.device.volumePercent;
}

// ---------- Album art and background colour ----------
static bool     spSampling = false;
static uint32_t spSumR, spSumG, spSumB, spSumN;

static bool spJpegOut(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t* bmp) {
  if (y >= tft.height()) return false;
  if (spSampling) {
    for (uint32_t i = 0; i < (uint32_t)w * h; i++) {   // bmp is native RGB565 here
      spSumR += (bmp[i] >> 11) & 0x1F;
      spSumG += (bmp[i] >> 5) & 0x3F;
      spSumB += bmp[i] & 0x1F;
    }
    spSumN += (uint32_t)w * h;
  }
  tft.pushImage(x, y, w, h, bmp);
  return true;
}

// Same hue as the cover, fixed low brightness so white text stays readable
static uint16_t spDimColor(float r, float g, float b) {
  float mx = max(r, max(g, b)), mn = min(r, min(g, b)), d = mx - mn;
  if (d < 4) return SP_BG;
  float s = max(d / mx, 0.45f);
  int R = 61 * (1 - s * (mx - r) / d), G = 61 * (1 - s * (mx - g) / d), B = 61 * (1 - s * (mx - b) / d);
  return C565(R, G, B);
}

static void spPlaceholder() {
  tft.fillRoundRect(SP_ART_X, SP_ART_Y, SP_ART, SP_ART, 6, SP_DARKGREY);
  tft.fillCircle(106, 123, 9, SP_GREY);
  tft.fillRect(112, 73, 4, 50, SP_GREY);
  tft.fillRect(112, 73, 22, 8, SP_GREY);
}

// Called only between library requests, so just one TLS session is ever open
static bool spDrawArt(const char* url) {
  uint8_t* jpg = nullptr;
  int len = 0, got = 0;
  {
    HTTPClient http;
    http.useHTTP10(true);
    http.setTimeout(8000);
    if (http.begin(secureClient, url) && http.GET() == HTTP_CODE_OK) {
      len = http.getSize();
      if (len > 0 && len <= SP_ART_MAX) jpg = (uint8_t*)malloc(len);
      WiFiClient* stream = http.getStreamPtr();
      uint32_t last = millis();
      while (jpg && got < len && millis() - last < 5000) {
        int avail = stream->available();
        if (avail > 0) { got += stream->readBytes(jpg + got, min(avail, len - got)); last = millis(); }
        else delay(2);
      }
    }
    http.end();
  }
  secureClient.stop();

  uint16_t w = 0, h = 0;
  bool ok = jpg && got == len && TJpgDec.getJpgSize(&w, &h, jpg, len) == JDR_OK;
  if (ok) {
    int scale = w >= 500 ? 4 : w >= 250 ? 2 : 1;
    TJpgDec.setJpgScale(scale);
    spSumR = spSumG = spSumB = spSumN = 0;
    spSampling = true;
    bool swap = tft.getSwapBytes();
    tft.setSwapBytes(true);
    tft.setViewport(SP_ART_X, SP_ART_Y, SP_ART, SP_ART, false);   // clip, keep screen coordinates
    TJpgDec.drawJpg(SP_ART_X + (SP_ART - w / scale) / 2, SP_ART_Y + (SP_ART - h / scale) / 2, jpg, len);
    tft.resetViewport();
    tft.setSwapBytes(swap);
    spSampling = false;
    if (spSumN) spBg = spDimColor(spSumR * 8.0f / spSumN, spSumG * 4.0f / spSumN, spSumB * 8.0f / spSumN);
  } else {
    Serial.printf("[B4TOS] Art failed, got %d of %d, free heap %u\n", got, len, (unsigned)ESP.getFreeHeap());
  }
  free(jpg);
  return ok;
}

// ---------- Player drawing ----------
static void spDrawTitle() {
  const char* s = spNow.title[0] ? spNow.title : "Nothing playing";
  tft.setViewport(8, 182, 224, 26);
  if (spTitleW <= 224) {
    tft.fillRect(0, 0, 224, 26, spBg);
    drawText(s, 112, 0, 4, TFT_WHITE, spBg, TC_DATUM);
  } else {                                             // marquee, overdraws itself: no flicker
    drawText(s, -spOffset, 0, 4, TFT_WHITE, spBg);
    tft.fillRect(spTitleW - spOffset, 0, 32, 26, spBg);
    drawText(s, spTitleW - spOffset + 32, 0, 4, TFT_WHITE, spBg);
  }
  tft.resetViewport();
}

static const char* spSubLine() { return spMsg[0] ? spMsg : spNow.album; }

static void spDrawText() {
  spTitleW = tft.textWidth(spNow.title[0] ? spNow.title : "Nothing playing", 4);
  spOffset = 0;
  spDrawTitle();
  char line[104];
  tft.fillRect(0, 208, SCREEN_W, 27, spBg);
  fitText(spNow.artist, line, sizeof(line), 228, 2);
  drawText(line, 120, 216, 2, SP_GREY, spBg, MC_DATUM);
  fitText(spSubLine(), line, sizeof(line), 228, 1);
  drawText(line, 120, 230, 1, SP_GREY, spBg, MC_DATUM);
  strlcpy(spShownTitle, spNow.title, sizeof(spShownTitle));
  strlcpy(spShownArtist, spNow.artist, sizeof(spShownArtist));
  strlcpy(spShownSub, spSubLine(), sizeof(spShownSub));
}

static long spProgressNow() {
  long p = spNow.progress + (spNow.playing ? (long)(millis() - spBase) : 0);
  return p > spNow.duration ? spNow.duration : p;
}

static void spDrawProgress() {
  long p = spProgressNow();
  int px = spNow.duration > 0 ? (int)((int64_t)p * 220 / spNow.duration) : 0;
  tft.fillRect(10, 238, px, 4, TFT_WHITE);
  tft.fillRect(10 + px, 238, 220 - px, 4, SP_DARKGREY);
  char a[12], b[12];
  snprintf(a, sizeof(a), "%ld:%02ld", p / 60000, (p / 1000) % 60);
  snprintf(b, sizeof(b), "%ld:%02ld", spNow.duration / 60000, (spNow.duration / 1000) % 60);
  tft.setTextPadding(40);
  drawText(a, 10, 246, 1, SP_GREY, spBg);
  drawText(b, 230, 246, 1, SP_GREY, spBg, TR_DATUM);
  tft.setTextPadding(0);
}

static void spTriangle(int cx, int cy, int dir, int s) {
  tft.fillTriangle(cx - dir * s / 2, cy - s, cx - dir * s / 2, cy + s, cx + dir * s, cy, TFT_WHITE);
}

// Buttons: 0 shuffle, 1 previous, 2 play/pause, 3 next, 4 volume
static void spDrawButtonIcon(int i) {
  int cx = 24 + i * 48, cy = 276;
  tft.fillRect(cx - 22, cy - 18, 44, 36, spBg);
  if (i == 0) {
    uint16_t c = spShuffle ? SP_GREEN : TFT_WHITE;
    tft.drawWideLine(cx - 12, cy + 6, cx + 8, cy - 6, 2, c, spBg);
    tft.drawWideLine(cx - 12, cy - 6, cx + 8, cy + 6, 2, c, spBg);
    tft.fillTriangle(cx + 4, cy - 10, cx + 4, cy - 2, cx + 12, cy - 6, c);
    tft.fillTriangle(cx + 4, cy + 2, cx + 4, cy + 10, cx + 12, cy + 6, c);
    spShownShuffle = spShuffle;
  } else if (i == 1) {
    tft.fillRect(cx - 10, cy - 9, 3, 18, TFT_WHITE);
    spTriangle(cx + 2, cy, -1, 9);
  } else if (i == 2) {
    if (spNow.playing) {
      tft.fillRoundRect(cx - 9, cy - 11, 6, 22, 2, TFT_WHITE);
      tft.fillRoundRect(cx + 3, cy - 11, 6, 22, 2, TFT_WHITE);
    } else spTriangle(cx - 1, cy, 1, 12);
    spShownPlaying = spNow.playing;
  } else if (i == 3) {
    spTriangle(cx - 2, cy, 1, 9);
    tft.fillRect(cx + 8, cy - 9, 3, 18, TFT_WHITE);
  } else {
    tft.fillRect(cx - 13, cy - 5, 6, 10, TFT_WHITE);
    tft.fillTriangle(cx - 8, cy, cx + 1, cy - 11, cx + 1, cy + 11, TFT_WHITE);
    for (int r = 6; r <= 11; r += 5) {
      tft.drawWideLine(cx + r - 1, cy - r + 1, cx + r + 2, cy, 2, TFT_WHITE, spBg);
      tft.drawWideLine(cx + r + 2, cy, cx + r - 1, cy + r - 1, 2, TFT_WHITE, spBg);
    }
  }
}

// Everything except the cover itself
static void spDrawScreen() {
  tft.fillRect(0, STATUS_H, SCREEN_W, SP_ART_Y - STATUS_H, spBg);
  tft.fillRect(0, SP_ART_Y, SP_ART_X, SP_ART, spBg);
  tft.fillRect(SP_ART_X + SP_ART, SP_ART_Y, SCREEN_W - SP_ART_X - SP_ART, SP_ART, spBg);
  tft.fillRect(0, SP_ART_Y + SP_ART, SCREEN_W, HOMEBAR_Y - SP_ART_Y - SP_ART, spBg);
  tft.drawRoundRect(SP_ART_X - 3, SP_ART_Y - 3, SP_ART + 6, SP_ART + 6, 8, SP_DARKGREY);
  for (int i = 0; i < 3; i++) tft.fillRoundRect(212, 32 + i * 7, 18, 3, 1, TFT_WHITE);   // playlists
  spDrawText();
  spDrawProgress();
  for (int i = 0; i < 5; i++) spDrawButtonIcon(i);
}

// Redraw only what changed
static void spUpdate() {
  if (strcmp(spNow.art, spShownArt)) {
    strlcpy(spShownArt, spNow.art, sizeof(spShownArt));
    spBg = SP_BG;
    if (!spNow.art[0] || !spDrawArt(spNow.art)) spPlaceholder();
    spDrawScreen();
    return;
  }
  if (strcmp(spNow.title, spShownTitle) || strcmp(spNow.artist, spShownArtist) || strcmp(spSubLine(), spShownSub))
    spDrawText();
  if (spShuffle != spShownShuffle) spDrawButtonIcon(0);
  if (spNow.playing != spShownPlaying) spDrawButtonIcon(2);
  spDrawProgress();
}

static void spShowPlayer() {
  spInLists = spVolOpen = false;
  spShownArt[0] = 0;                 // the cover is fetched again after the next poll
  spBg = SP_BG;
  clearContent();
  spPlaceholder();
  spDrawScreen();
}

// ---------- Volume overlay ----------
static void spDrawVolume() {
  tft.fillRect(0, 236, SCREEN_W, HOMEBAR_Y - 236, spBg);
  char s[8];
  snprintf(s, sizeof(s), "%d%%", spVolume);
  drawText(s, 120, 246, 2, SP_GREY, spBg, MC_DATUM);
  drawButton(8, 256, 52, 36, "-", SP_DARKGREY, TFT_WHITE, 4);
  drawButton(180, 256, 52, 36, "+", SP_DARKGREY, TFT_WHITE, 4);
  tft.fillRoundRect(70, 268, 100, 12, 6, SP_DARKGREY);
  if (spVolume > 0) tft.fillRoundRect(70, 268, spVolume, 12, 6, SP_GREEN);
}

// ---------- Playlists ----------
// The library has no playlist call, so this uses its token (see the header edit in the guide)
static int spGet(const char* url, JsonDocument& doc, JsonDocument& filter) {
  spotify.checkAndRefreshAccessToken();
  int code = -1;
  {
    HTTPClient http;
    http.useHTTP10(true);
    http.setTimeout(8000);
    if (http.begin(secureClient, url)) {
      http.addHeader("Authorization", spotify._bearerToken);
      code = http.GET();
      if (code == 200 && deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter))) code = -2;
      http.end();
    }
  }
  secureClient.stop();
  return code;
}

static int spLoadLists() {
  spListCount = 0;
  {
    StaticJsonDocument<32> filter;
    filter["id"] = true;
    StaticJsonDocument<256> me;
    if (spGet("https://api.spotify.com/v1/me", me, filter) == 200 && !me["id"].isNull()) {
      strlcpy(spListName[0], "Liked Songs", sizeof(spListName[0]));
      snprintf(spListUri[0], sizeof(spListUri[0]), "spotify:user:%s:collection", me["id"].as<const char*>());
      spListCount = 1;
    }
  }
  StaticJsonDocument<128> filter;
  filter["items"][0]["name"] = true;
  filter["items"][0]["uri"] = true;
  DynamicJsonDocument doc(2048);
  int code = spGet("https://api.spotify.com/v1/me/playlists?limit=5", doc, filter);
  if (code != 200) return code;
  for (int i = 0; i < (int)doc["items"].size() && spListCount < 6; i++) {
    const char* uri = doc["items"][i]["uri"].as<const char*>();
    if (!uri) continue;
    asciiFold(doc["items"][i]["name"].as<const char*>(), spListName[spListCount], sizeof(spListName[0]));
    strlcpy(spListUri[spListCount++], uri, sizeof(spListUri[0]));
  }
  return 200;
}

static void spOpenLists() {
  spInLists = true;
  clearContent();
  drawText("Loading playlists...", 120, 150, 2, theme().sub, theme().bg, MC_DATUM);
  int code = spListsOk ? 200 : spLoadLists();           // cached after the first success
  spListsOk = code == 200;                              // otherwise retry next time
  clearContent();
  drawText("Playlists", 12, 30, 4, SP_GREEN, theme().bg);
  drawButton(200, 28, 34, 26, "X", theme().card, theme().fg);
  for (int i = 0; i < spListCount; i++) {
    int y = 62 + i * 38;
    char name[52];
    tft.fillRoundRect(6, y, 228, 34, 5, theme().card);
    fitText(spListName[i], name, sizeof(name), 212, 2);
    drawText(name, 14, y + 9, 2, theme().fg, theme().card);
  }
  if (code != 200) {
    char msg[40];
    snprintf(msg, sizeof(msg), code == 403 ? "No playlist permission (403)" : "Playlist error %d", code);
    drawText(msg, 120, 280, 2, TFT_RED, theme().bg, MC_DATUM);
  }
}

static void spListsTouch(const Touch& t) {
  if (tapButton(t, 200, 28, 34, 26, theme().card)) { spShowPlayer(); spNextPoll = millis(); return; }
  if (!t.tapped || t.y < 62) return;
  int i = (t.y - 62) / 38;
  if (i >= spListCount) return;
  flashRect(6, 62 + i * 38, 228, 34, theme().card);
  char body[120];
  snprintf(body, sizeof(body), "{\"context_uri\":\"%s\"}", spListUri[i]);
  spotify.playAdvanced(body);
  spShowPlayer();
  spNextPoll = millis() + 900;
  spPolls = 0;
}

// ---------- Polling and app entry points ----------
static void spPoll() {
  int code = spotify.getCurrentlyPlaying(spOnPlaying, spMarket);
  uint32_t wait = SP_POLL_MS;
  spMsg[0] = 0;
  if (code == 200) {
    spBase = millis();
  } else if (code == 204) {
    memset(&spNow, 0, sizeof(spNow));
    strlcpy(spMsg, "Start music on your phone", sizeof(spMsg));
  } else if (code == 429) {
    strlcpy(spMsg, "Rate limited, waiting 30 s", sizeof(spMsg));
    wait = 30000;
  } else {
    snprintf(spMsg, sizeof(spMsg), "Spotify error %d, retrying", code);
    if (code == 401) spAuthed = false;
  }
  if (code == 200 && spPolls++ % 4 == 0) spotify.getPlayerDetails(spOnDetails, spMarket);
  spNextPoll = millis() + wait;
  Serial.printf("[B4TOS] Spotify %d, free heap %u\n", code, (unsigned)ESP.getFreeHeap());
}

static void spStatus(const char* msg) {
  strlcpy(spMsg, msg, sizeof(spMsg));
  spDrawText();
}

void spotifyEnter() {
  static bool decoderReady = false;
  if (!decoderReady) {
    TJpgDec.setSwapBytes(false);     // keep pixels native so the colour average is right
    TJpgDec.setCallback(spJpegOut);
    decoderReady = true;
  }
  strlcpy(spMsg, WiFi.status() == WL_CONNECTED ? "Loading..." : "Waiting for Wi-Fi", sizeof(spMsg));
  spPolls = 0;
  spNextPoll = millis() + 100;
  spShowPlayer();
}

void spotifyTick(const Touch& t) {
  if (!spHasKeys) {
    const char* help = "No keys: Settings > Phone setup";
    if (strcmp(spMsg, help)) spStatus(help);
    return;
  }
  if (WiFi.status() != WL_CONNECTED) return;

  if (!spAuthed) {
    if ((int32_t)(millis() - spNextAuth) < 0) return;
    spStatus("Signing in to Spotify...");
    spAuthed = spotify.refreshAccessToken();
    if (!spAuthed) {
      spStatus("Sign-in failed: check token");
      Serial.println("[B4TOS] Sign-in failed. Check the keys in Phone setup; refresh tokens expire after 6 months.");
      spNextAuth = millis() + 30000;
      return;
    }
    spNextPoll = millis();
  }

  if (spInLists) { spListsTouch(t); return; }

  if (spVolOpen) {                   // no polling while the overlay is up
    int step = hit(t, 0, 250, 66, 46) ? -10 : hit(t, 174, 250, 66, 46) ? 10 : 0;
    if (step) {
      spVolume = constrain(spVolume + step, 0, 100);
      spDrawVolume();
      spotify.setVolume(spVolume);
      spVolAt = millis();
    } else if (millis() - spVolAt > 3000 || (t.tapped && t.y < 236)) {
      spVolOpen = false;
      tft.fillRect(0, 236, SCREEN_W, HOMEBAR_Y - 236, spBg);
      spDrawProgress();
      for (int i = 0; i < 5; i++) spDrawButtonIcon(i);
      spNextPoll = millis() + 500;
    }
    return;
  }

  if (hit(t, 200, 24, 40, 40)) { flashRect(204, 28, 34, 28, spBg); spOpenLists(); return; }

  if (t.tapped && t.y >= 256 && t.y < HOMEBAR_Y) {
    int b = min(t.x / 48, 4);
    flashRect(b * 48 + 2, 258, 44, 36, spBg);
    if (b == 4) {
      if (spVolume < 0) spVolume = 50;
      spVolOpen = true; spVolAt = millis();
      spDrawVolume();
      return;
    }
    if (b == 0) { spShuffle = !spShuffle; spDrawButtonIcon(0); spotify.toggleShuffle(spShuffle); }
    if (b == 1) spotify.previousTrack();
    if (b == 2) {
      spNow.progress = spProgressNow(); spBase = millis();
      spNow.playing = !spNow.playing;
      spDrawButtonIcon(2);                              // react before the slow HTTPS call
      if (spNow.playing) spotify.play(); else spotify.pause();
    }
    if (b == 3) spotify.nextTrack();
    spNextPoll = millis() + 900;                        // then read back the real state
    spPolls = 0;
  }

  if ((int32_t)(millis() - spNextPoll) >= 0) {
    spPoll();
    spUpdate();
    return;
  }
  if (spTitleW > 224 && millis() - spLastScroll > 60) {
    spLastScroll = millis();
    spOffset = (spOffset + 2) % (spTitleW + 32);
    spDrawTitle();
  }
  if (spNow.playing && millis() - spLastBar > 500) {
    spLastBar = millis();
    spDrawProgress();
  }
}
