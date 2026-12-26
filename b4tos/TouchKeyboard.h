// B4TOS - TouchKeyboard.h : reusable modal QWERTY keyboard
#pragma once
#include "Config.h"

#define KB_Y      168
#define KB_ROW_H   32

static const char* const KB_ROWS[4][3] = {
  { "qwertyuiop", "asdfghjkl",  "zxcvbnm" },       // lower
  { "QWERTYUIOP", "ASDFGHJKL",  "ZXCVBNM" },       // upper
  { "1234567890", "-/:;()$&@\"", ".,?!'*+" },      // numbers
  { "[]{}#%^*+=", "_\\|~<>`",   ".,?!'" }          // symbols
};

static void kbKey(int x, int row, int w, const char* label, bool pressed) {
  uint16_t fill = pressed ? theme().accent : theme().card;
  int y = KB_Y + row * KB_ROW_H;
  tft.fillRoundRect(x + 1, y + 1, w - 2, KB_ROW_H - 2, 4, fill);
  drawText(label, x + w / 2, y + KB_ROW_H / 2, 2, pressed ? TFT_WHITE : theme().fg, fill, MC_DATUM);
}

// Geometry of one key. Returns false when (row, i) does not exist.
static bool kbGeom(int layer, int row, int i, int& x, int& w, char* label, bool multiline) {
  label[0] = 0;
  if (row < 2) {
    int n = strlen(KB_ROWS[layer][row]);
    if (i >= n) return false;
    w = 24; x = (SCREEN_W - n * 24) / 2 + i * 24;
    label[0] = KB_ROWS[layer][row][i]; label[1] = 0;
  } else if (row == 2) {
    int n = strlen(KB_ROWS[layer][2]);
    if (i == 0)          { x = 0;   w = 36; strcpy(label, layer < 2 ? "Aa" : "#+="); }
    else if (i <= n)     { x = 36 + (i - 1) * 24; w = 24; label[0] = KB_ROWS[layer][2][i - 1]; label[1] = 0; }
    else if (i == n + 1) { x = 204; w = 36; strcpy(label, "<-"); }
    else return false;
  } else {
    if (i == 0)      { x = 0;   w = 48;  strcpy(label, layer < 2 ? "123" : "ABC"); }
    else if (i == 1) { x = 48;  w = 120; strcpy(label, "space"); }
    else if (i == 2) { x = 168; w = 24;  strcpy(label, "."); }
    else if (i == 3) { x = 192; w = 48;  strcpy(label, multiline ? "ret" : "OK"); }
    else return false;
  }
  return true;
}

static void kbDraw(int layer, bool multiline) {
  tft.fillRect(0, KB_Y, SCREEN_W, HOMEBAR_Y - KB_Y, theme().bg);
  for (int r = 0; r < 4; r++) {
    int x, w; char label[8];
    for (int i = 0; kbGeom(layer, r, i, x, w, label, multiline); i++) kbKey(x, r, w, label, false);
  }
}

static void kbText(const char* text) {
  tft.fillRect(0, 50, SCREEN_W, KB_Y - 50, theme().bg);
  drawWrapped(text, 6, 54, SCREEN_W - 14, 6, theme().fg, theme().bg, true, true);
}

// Edits buf in place. Returns true on Done, false on Cancel or Home.
bool keyboardInput(const char* title, char* buf, size_t cap, bool multiline) {
  static char work[513];
  size_t limit = cap < sizeof(work) ? cap : sizeof(work);
  strlcpy(work, buf, limit);
  int layer = 0;
  clearContent();
  drawHeader(title);
  drawButton(4, 27, 56, 20, "Cancel", theme().bg, theme().fg);
  drawButton(180, 27, 56, 20, "Done", theme().accent, TFT_WHITE);
  kbText(work);
  kbDraw(layer, multiline);

  while (true) {
    services();
    Touch t = readTouch();
    if (!t.tapped) { delay(8); continue; }
    if (t.y >= HOMEBAR_Y) { goHomeRequested = true; return false; }
    if (t.y < 52) {
      if (t.x < 70) return false;
      if (t.x > 170) { strlcpy(buf, work, cap); return true; }
      continue;
    }
    if (t.y < KB_Y) continue;

    int row = (t.y - KB_Y) / KB_ROW_H;
    int x, w, i = 0; char label[8];
    bool found = false;
    for (; kbGeom(layer, row, i, x, w, label, multiline); i++)
      if (t.x >= x && t.x < x + w) { found = true; break; }
    if (!found) continue;

    kbKey(x, row, w, label, true);                  // tap feedback
    delay(50);
    kbKey(x, row, w, label, false);

    size_t len = strlen(work);
    char add = 0;
    bool redrawKeys = false;
    if (row < 2) add = label[0];
    else if (row == 2) {
      int n = strlen(KB_ROWS[layer][2]);
      if (i == 0) { layer = layer < 2 ? 1 - layer : 5 - layer; redrawKeys = true; }
      else if (i <= n) add = label[0];
      else if (len) { work[len - 1] = 0; kbText(work); }
    } else {
      if (i == 0) { layer = layer < 2 ? 2 : 0; redrawKeys = true; }
      else if (i == 1) add = ' ';
      else if (i == 2) add = '.';
      else if (multiline) add = '\n';
      else { strlcpy(buf, work, cap); return true; }
    }
    if (add && len + 1 < limit) {
      work[len] = add; work[len + 1] = 0;
      kbText(work);
      if (layer == 1) { layer = 0; redrawKeys = true; }   // one-shot shift
    }
    if (redrawKeys) kbDraw(layer, multiline);
  }
}
