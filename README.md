# B4TOS

An iPod Touch style mini OS for the **ESP32-2432S028R** ("Cheap Yellow Display"), in portrait, built with the Arduino IDE.

## Apps

| App | What it does |
|---|---|
| Spotify | Now playing, album art, playlists, play/pause, skip, shuffle, volume |
| Settings | Wi-Fi scanner and keyboard, brightness, dark/light theme, phone/PC setup |
| Notes | Saves to the SD card, or internal memory without one |
| Calc | Touch calculator |
| Clock | Clock, stopwatch, countdown timer |
| Weather | Current conditions from [Open-Meteo](https://open-meteo.com/) |
| Videos | Plays GIFs from the SD card (no sound) |
| Pong | Touch-controlled game |
| About | Version, free memory, IP address |

## Hardware

- ESP32-2432S028R (2.8" 240x320 ILI9341, resistive touch)
- A USB **data** cable
- Optional: FAT32 microSD card
- For Spotify: a Premium account

## Install

### 1. Board and libraries

Add this under **File > Preferences > Additional boards manager URLs**:

```
https://espressif.github.io/arduino-esp32/package_esp32_index.json
```

Install **esp32 by Espressif Systems 2.0.17**, then these from Library Manager:

- TFT_eSPI (Bodmer)
- XPT2046_Touchscreen (Paul Stoffregen)
- ArduinoJson (Benoit Blanchon), version 6.21.5
- TJpg_Decoder (Bodmer)
- AnimatedGIF (Larry Bank)
- WiFiManager (tzapu)

Install [SpotifyArduino](https://github.com/witnessmenow/spotify-api-arduino/archive/refs/heads/main.zip) with **Sketch > Include Library > Add .ZIP Library**.

### 2. Two library edits

Copy `extras/User_Setup.h` over `libraries/TFT_eSPI/User_Setup.h`.

In the Spotify library's `src/SpotifyArduino.h`:

- Change `#define SPOTIFY_DEBUG 1` to `//#define SPOTIFY_DEBUG 1`
- Change `SPOTIFY_ACCESS_TOKEN_LENGTH 309` to `512`
- Put `public:` on the line above `char _bearerToken[...]` and `private:` on the line below

### 3. Upload

Open `B4TOS/B4TOS.ino` and select:

- Board: **ESP32 Dev Module**
- Partition Scheme: **Huge APP (3MB No OTA/1MB SPIFFS)**

Click **Upload**. If it stalls at "Connecting", hold **BOOT** until writing starts.

## Setup

### Spotify token

1. Create an app at [developer.spotify.com/dashboard](https://developer.spotify.com/dashboard) with **Web API** selected and the redirect URI `http://127.0.0.1:8888/callback`.
2. Run `python tools/get_spotify_token.py` and follow the prompts.

Refresh tokens expire after 6 months, so repeat this when sign-in stops working.

### Wi-Fi and keys

No keys go in the code. On first boot (or from **Settings > Phone / PC setup**):

1. Join the `B4TOS-Setup` network using the password on the screen.
2. Browse to `192.168.4.1`.
3. Under **Setup**, enter the client ID, client secret and refresh token, then save.
4. Under **Configure WiFi**, pick your 2.4 GHz network.

### Region

Edit the time zone and weather location near the top of `B4TOS/Config.h`.

## Videos

Make a `videos` folder on the SD card and add GIFs no larger than 240x272.

On Windows, install FFmpeg (`winget install --id Gyan.FFmpeg`), then drag a video onto `tools/convert_video.bat`.

While playing: tap the middle to pause, left for the list, right for the next one.

## Troubleshooting

| Problem | Try |
|---|---|
| Blank screen or wrong colors | Check `User_Setup.h`. Some two-USB boards need `ST7789_DRIVER` |
| Taps land in the wrong place | Watch the raw values in Serial Monitor (115200) and adjust `TS_MIN*` / `TS_MAX*` in `Config.h` |
| COM port not found | Use a data cable and install the CH340 driver |

## Security notes

Wi-Fi details and Spotify keys are stored unencrypted on the board. Clear them (**Tools > Erase All Flash Before Sketch Upload**) before giving it away. HTTPS connections are encrypted, but server certificates are not verified.

## Credits

Built on the libraries listed above. The Spotify screen is adapted from a "Build Your Own Spotify Display" tutorial.
