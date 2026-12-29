# Bunker OS

Firmware for UNIT 3-BD (Bunker Droid), a desktop companion robot built on the LILYGO T-Display-S3.

Version 0.8.0 has the core of the operating system:

- Home slideshow of the main apps, turned with the knob
- Animated face with 46 expressions that reacts to what the robot is doing, and to the weather, the music and your focus sessions
- App launcher, settings and hardware diagnostics
- Global speaker volume, sounds and saved settings
- Hold-to-talk voice assistant that answers through a backend on your home server
- Wi-Fi, set up over USB
- Home: a lamp, a bulb and an air conditioner with timers, through the same server
- Music: the song on your speaker, playback and volume control, and lyrics that follow it
- Voice notes recorded in several takes
- Focus sessions with breaks, a timer and a stopwatch
- Weather: today's temperatures through the same server, with faces that match the sky

The assistant, Home, Music and Weather need the Bunker backend on the same network; everything else works without it. The assistant speaks and shows English only. Notes are not turned into text yet, and they are lost when the robot restarts. The other apps are not built; their launcher tiles say so.

## Hardware

- LILYGO T-Display-S3, **non-touch** version (ESP32-S3, 320 x 170 ST7789 display)
- INMP441 I2S microphone
- MAX98357A I2S amplifier with a 2 W, 8 ohm speaker
- EC11 rotary encoder
- External push button

The touch version won't work with this wiring, because its touch controller uses GPIO 16, 17, 18 and 21.

## Wiring

| Part | Signal | GPIO |
|---|---|---|
| Microphone | SD (data) | 16 |
| Microphone and amplifier | BCLK / SCK | 17 |
| Microphone and amplifier | WS / LRC | 18 |
| Amplifier | DIN | 13 |
| Encoder | A | 3 |
| Encoder | B | 1 |
| Encoder | Push switch | 10 |
| Orange button | Signal | 21 |
| Green button | Built-in user button | 14 |
| Red button | Built-in BOOT button | 0 |
| Supply voltage | Built-in divider | 4 |

Buttons and the encoder connect to GND and use the internal pull-ups. The microphone's L/R pin also goes to GND. Connect the speaker across the amplifier's two outputs, not to ground.

Never use GPIO 2: it is faulty on this robot.

Pins are defined in `include/config/Pins.h`. The display's pins are in `include/display_setup.h`, which configures the display library.

## Build and upload

Install [PlatformIO](https://platformio.org/install), then run:

```bash
pio run
pio run -t upload
pio device monitor
```

If the board isn't found, add `--upload-port` or `--port` with its port, such as `COM10`.

If the upload can't connect, hold the red (BOOT) button, press RESET, release BOOT and try again.

## Connect to Wi-Fi and the server

You need a 2.4 GHz Wi-Fi network, because the ESP32-S3 can't use 5 GHz, and the server's address and token.

1. Connect the robot over USB and open the serial monitor.
2. Type `setup` and press Enter.
3. Answer the four questions: Wi-Fi name, Wi-Fi password, server address such as `192.168.1.50:8010`, and server token. The password and token show as stars.

The robot saves the answers and connects. They stay on the robot through restarts and firmware updates, and are never part of the code. They are not encrypted there, so type `forget` before you give the robot away.

Type `status` to see the connection. Settings > Network shows the same on the robot. In the top bar, the Wi-Fi symbol is grey when all is well and red when Wi-Fi or the server is missing.

The connection to the server is plain HTTP, so keep it inside your home network.

## Controls

| Control | Action |
|---|---|
| Turn the knob | Move the selection. At home, change the slide |
| Press the knob | Confirm. On a slide, open its app. On the face, show the status page or hide it. On Focus, also start or pause |
| Hold the knob | Speaker volume, from any screen |
| Red | Back or cancel. On a slide, return to the face |
| Hold red | Home, to the face |
| Green | The menu, from any slide. In an app, its special action, listed below |
| Hold orange | Talk to the assistant for up to 10 seconds, from almost any screen. Release to send |

The buttons mean the same everywhere, so the screens don't explain them. Only the menu and the settings have a top bar, with Wi-Fi and battery.

| Screen | Green |
|---|---|
| Any slide | The menu |
| Volume bar | Mute or unmute |
| Home opened, on the bulb | Brightness and warmth |
| Home opened, on the AC | Temperature, mode, fan and timers |
| AC page | Cancel the running timers |
| Focus opened | Lengths of sessions and breaks, the timer and the stopwatch |
| Timer and stopwatch | Reset, while paused |
| Music, lyrics without times | Switch the knob between scrolling and the controls |
| Voice note | Save. When asked whether to save, discard |

## Status page

Press the knob on the face to see at a glance if something is wrong: the uptime or the running clock, Wi-Fi, the server, USB and the battery. Problems are red, and the line above the boxes names the first one to fix. The battery shows no percentage until one is fitted and USB is unplugged, because the board can't measure it otherwise.

## Slides

The slides form a circle with the face in the middle. Turning right shows Home, Weather, Calendar, Notes, Focus and Music, and then the face again. Turning left goes the other way, so Music and Focus are the first two on that side. The Focus slide shows the clock itself: a press opens the app and starts or pauses in one go. The face is the assistant waiting for you, and it amuses itself in the meantime. During a focus session it works along with you, and it rests in the breaks. All other apps are in the menu.

While the assistant is open, red cancels at any point, green repeats the reply, and orange starts over. An answer can take up to 30 seconds, or longer while the server loads its AI model. If Wi-Fi or the server is missing, the robot says so when you press orange.

In a voice note, hold orange to record a part, release to pause, and hold again to add another. The knob picks a part and plays it. Green saves. Red asks whether to save or discard. Holding red goes home and keeps the note as a draft. All notes together can hold 3 minutes.

In Home, press the knob to switch the lamp, the bulb or the AC. The AC comes back on in the mode it had last. For brightness, warmth and everything on the AC page, press, turn to choose, and press again to send. Nothing is sent before that second press, and red puts the old value back. The bulb can't report its brightness and warmth, so the robot shows the last ones it sent, or NOT KNOWN after a restart. A new value shows at once; if the server or the device refuses it, the old one returns with a message. Pressing the knob on TIMER sets a new one of up to 24 hours.

In Music, the controls disappear after a few seconds. Turn or press the knob to bring them back, then choose previous, play, next, lyrics or volume and press. Lyrics fill the whole screen; the song's name shows only with the controls. Timed lyrics follow the song, and lyrics without times move along at an even pace. The volume button opens a bar for your speaker: turn to change it, and press or red to close it. The server doesn't report the speaker's volume, so until the robot has set it once the bar shows a question mark and starts low, at `kMusicVolumeGuess`. If lines come early or late, change `kLyricsOffsetMs` in `include/config/AppConfig.h`. The fonts have only English letters: accents are left out, and lyrics in other scripts, such as Arabic or Hebrew, can't be shown.

When you ask the assistant about the weather, the Weather page opens and the robot answers from there. It stays open afterwards; red goes back to where you were.

In Weather, turn or press the knob for another face. The rules for the faces are in `src/services/Weather.h`. The robot asks the server for the weather every 15 minutes, or a minute after a failure. If that keeps failing, the last values stay with their age beside them, until they are 3 hours old or midnight passes. The robot doesn't know its time zone, so set `kUtcOffsets` in `include/config/AppConfig.h` to your winter and summer time.

Home and Music ask the server for news only while they are open. A feature that is switched off on the server is hidden, and so is its tile.

Focus opens on the session with the lengths you set last, ready to start. The focus session, the timer and the stopwatch run independently and keep running in other apps. Turn the knob to set the time and press it to start or pause. A break follows each focus session, and a long break follows every fourth one. When a clock finishes, the robot chimes for up to a minute and shows an alert over any screen; during a recording or an assistant reply the alert waits. The lengths are saved, but running clocks are lost when the robot restarts.

To test the microphone and speaker with your own voice, open Settings > Diagnostics > Record + play.

## Power indicator

The bolt on the battery symbol means the board has USB power. The board senses one voltage: the rail that powers it. That shows whether USB is connected, and the battery's voltage when it isn't. The charger's status goes only to the red LED on the board, so the firmware can't tell charging from full, or see whether a battery is attached while USB is connected.

No battery is fitted yet, so the battery level is a fixed placeholder. After fitting one, set `kBatteryFitted` in `include/config/AppConfig.h`.

## Code

| Folder | Contents |
|---|---|
| `include/config` | Pins, timings and other tunable values |
| `src/core` | Input events, navigation, app list, settings, startup |
| `src/hardware` | Display, audio and power |
| `src/network` | Wi-Fi, the backend's HTTP API and the USB setup |
| `src/services` | The assistant, the lights, AC and music, and the notes interface with a simulated version |
| `src/notes` | Note storage and recording |
| `src/focus` | Focus session, timer and stopwatch |
| `src/face` | Face engine: expressions, transitions and idle behaviour |
| `src/ui` | Drawing components, volume, voice and alert overlays |
| `src/screens` | One class per screen |
| `test` | Host tests for input, note storage, timers, network setup, devices and lyrics: `pio test -e native` |

To add an app, write a class derived from `Screen` (`src/core/Screen.h`) and add an entry to `src/core/Apps.cpp`. The launcher, pages and navigation pick it up.

The face engine picks the expression from what the robot is doing (`System::updateFace`). Screens draw it at any size, and can ask for a short reaction with `os().face.react(...)`. Settings > Diagnostics > Face shows every expression.

All drawing happens in the main loop. Buttons, audio, the assistant's network calls and the calls for Home and Music each run in their own task, so none of them stalls the screen, and a slow device doesn't hold up the assistant.

## API keys

The assistant uses local AI on the server and needs no keys. `.env.example` lists the keys for optional paid AI later. Nothing reads them yet. When you need them, copy the file to `.env` and fill it in:

```bash
cp .env.example .env
```

Git ignores `.env`. Keep these keys on the backend server and don't compile them into the firmware, because anyone with the device could read them from its flash.
