<!-- 2027-01-01 15:22 - Claude: noted which files are not in the repository -->
# Notes

Own firmware for an SES-imagotag 2.6" price tag, and an ESP32-S3 that sends it pictures over 2.4 GHz radio.

**Status (2027-01-01):** works. An ESP32-S3 sends a test picture and the tag shows it.

## Hardware

- Tag: CC2510F32 (32 kB flash, 4 kB RAM), black/white/red panel, 152 x 296, UC81xx/IL0373 command set
- Sender: ESP32-S3, 4 MB flash, 2 MB PSRAM, connected by USB
- Programmer: ESP32-C6 running ESP32-CC-Tool-Pro

### CC2510 pins

| Pin | Use |
|---|---|
| P0.0 | display power, active low |
| P0.1 | display CS |
| P0.3 | display MOSI |
| P0.5 | display SCK |
| P1.2 | display D/C (low = command) |
| P1.3 | display BUSY (low = busy) |
| P2.0 | display reset, active low |
| P2.1 | white LED, also debug data |
| P2.2 | LED booster enable, also debug clock |
| P0.4 | UART TX (USART1), free for debug output |

### Debug pads

| Position | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| Front | DVDD | RESET_N | P0.4 | P2.2 | GND |
| Back | P0.2 | P0.3 | P0.5 | P2.1 | AVDD |

See `debug_port.png` (front pads) and `testpads.webp` (test points on the back).

## Folders

| Path | Content |
|---|---|
| `radio_rx/` | tag firmware: receives a picture and shows it. `airpacket.h` defines the radio format for both ends |
| `display_test/` | tag firmware: draws a fixed text, no radio |
| `esp32_sender/` | ESP32-S3 sender (Zephyr + zsdr) |
| `firmware.ihx.txt` | the firmware we started from (not in the repository) |
| `firmware_disasm.asm` | its disassembly (not in the repository) |

`firmware.ihx.txt` appears to be built from [andrei-tatar/imagotag-hack](https://github.com/andrei-tatar/imagotag-hack). Its display call is commented out.

Outside this folder:

| Path | Content |
|---|---|
| `../esp32_s3_tx/` | Zephyr workspace, zsdr and compiler for the sender (large, downloaded) |
| `../esp32_cc_flasher/` | programmer: ESP32-CC-Tool-Pro with an added `esp32c6` build |

## Programming the tag

Wiring from the ESP32-C6, with the tag battery removed:

| ESP32-C6 | Pad |
|---|---|
| GPIO18 | front 4 (P2.2) |
| GPIO19 | back 4 (P2.1) |
| GPIO20 | front 2 (RESET_N) |
| GND | front 5 |
| 3V3 | front 1 (DVDD) |

1. Join Wi-Fi `ESP32-CC-Flasher` (password `12345678`) and open http://192.168.4.1
2. Upload a `.bin` (for example `radio_rx/radio_rx.bin`) and flash it.
3. Desolder the leads before testing. The picture only appeared once they were removed.

Flashing erases the chip. The first tag's factory firmware is gone (it was locked).

Rebuilding tag firmware needs SDCC (`sudo dnf install sdcc`). It is not installed yet: the existing `.bin` files were built with a temporary copy.

```
cd radio_rx
sdcc -mmcs51 --model-small --opt-code-speed --xram-loc 0xF000 --xram-size 0xF00 --code-size 0x8000 main.c
objcopy -I ihex -O binary main.ihx radio_rx.bin
```

## Running the sender

```
cd esp32_sender
./run.sh              # build, flash and show the log (default /dev/ttyACM0)
```

It sends the picture 20 times, pauses 30 s and starts over, for as long as it has power. The tag shows one picture per sender boot: reset the S3 to redraw.

## Radio format

- 2440.000 MHz, GFSK, 250 kBaud, +/-127 kHz, MSB first
- `AA AA AA AA | D3 91 D3 91 | length | payload | CRC16`
- Payload: tag ID (4 bytes, now `12 34 56 78`), image number, packet number, 32 data bytes
- A picture is 11248 bytes (black plane, then red; 0 bit = ink) in 352 packets
- No replies from the tag. Lost packets are picked up on a later round.

White LED on the tag: 2 flashes = listening, 1 = picture shown, 4 = gave up on a half-received picture.

## Lessons from the sender

- zsdr's `gfsk_modx` is too slow to set up for every packet, so the sender has its own modulator.
- The sample stream only keeps up at 5 MS/s with its buffer in internal RAM and no Wi-Fi driver.

## Open points

- One tag only. For several: an ID per tag, a list in the sender, and a fix in `radio_rx` (rejected packets, including other tags', count towards giving up).
- The tag listens all the time, so a battery will not last long.
- No way yet to send your own picture from a PC.
- Some radio register values in `radio_rx/main.c` are from memory (marked `*`). They work at short range. Range has not been tested.
- The sender's output power in dBm is unknown. Unplug it when not testing.
