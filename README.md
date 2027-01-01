<!-- 2027-01-01 15:28 - Claude: credited the photos to imagotag-hack -->
# Imagotag e-ink price tag

Own firmware for an SES-imagotag 2.6" black/white/red price tag (CC2510), and an ESP32-S3 that sends it pictures over 2.4 GHz GFSK radio.

| Folder | Content |
|---|---|
| `radio_rx/` | tag firmware: receives a picture and shows it |
| `display_test/` | tag firmware: draws a test text |
| `esp32_sender/` | ESP32-S3 sender, run with `./run.sh` |

Pins, wiring, flashing and radio format are in [NOTES.md](NOTES.md).

## Credits

- **[andrei-tatar/imagotag-hack](https://github.com/andrei-tatar/imagotag-hack)**: CC2510 tag firmware. Its pin map and display startup sequence are the basis for ours, and the `firmware.ihx.txt` we started from appears to be built from it. The photos `debug_port.png` and `testpads.webp` come from the imagotag-hack repositories. I found no license file in the repository.
- **[ESP32-CC-Tool-Pro](https://github.com/shabby2333/ESP32-CC-Tool-Pro)** (shabby2333): used to flash the tag, here with an added ESP32-C6 build. It is a fork of `z9m/ESP32-CC-Tool-Pro`, based on [atc1441](https://github.com/atc1441/ESP_CC_Flasher)'s work. GPL-3.0.
- **[zsdr](https://github.com/cyber-murmel/zsdr)** (cyber-murmel): Zephyr software defined radio for the ESP32, used by the sender to transmit. It builds on [ESPARGOS ESP-SDR](https://github.com/ESPARGOS/esp-sdr). GPL-3.0-or-later.

The tag and sender code was written with Claude (Anthropic).

If you publish this: the sender is built with zsdr, so the GPL applies to it when distributed.
