# Bunker OS

Firmware for UNIT 3-BD (Bunker Droid), a desktop companion robot built on the LILYGO T-Display-S3.

This is the starting point. It currently contains the working hardware layer:

- Live microphone level meter and signal history
- 3-second voice recording with playback through the speaker
- Test screen for the orange button and the rotary encoder

The robot's face, navigation, apps and backend are not built yet.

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
| Built-in button | Record | 14 |

Buttons and the encoder connect to GND and use the internal pull-ups. The microphone's L/R pin also goes to GND. Connect the speaker across the amplifier's two outputs, not to ground.

Turning the encoder right raises the value and turning it left lowers it.

Pins are defined in `include/pin_config.h`. The display's pins are also in `include/display_setup.h`, which configures the display library.

## Build and upload

Install [PlatformIO](https://platformio.org/install), then run:

```bash
pio run
pio run -t upload
pio device monitor
```

If the board isn't found, add `--upload-port` or `--port` with its port, such as `COM10`.

## Controls

| Control | Action |
|---|---|
| Built-in button (GPIO 14) | Record 3 seconds, then play it back |
| Orange button or encoder | Open the input test screen, which closes after 5 seconds without input |

## API keys

`.env.example` lists the keys for the planned AI features. Nothing reads them yet. When you need them, copy the file to `.env` and fill it in:

```bash
cp .env.example .env
```

Git ignores `.env`. Keep these keys on the backend server and don't compile them into the firmware, because anyone with the device could read them from its flash.
