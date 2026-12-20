# Christmas Ball

[Português](README.md) | **English**

A round photo frame that goes inside a clear Christmas ball.
A battery-powered ESP32-C3 shows your photos on a 2.1" round display, with transition
effects, and serves its own web page so you can add photos from your phone.

Tested on real hardware in December 2026. The web page and the source comments are in
Brazilian Portuguese.

| Maintenance page | Transition effects |
|---|---|
| ![Page](imagens/pagina.jpg) | ![Effects](imagens/efeitos.jpg) |

## Features

- Creates its own Wi-Fi network: no internet, router or app needed.
- Photos are resized and cropped to a circle on the phone, before upload. You can drag and zoom.
- Stores **about 116 photos** in the 4 MB flash.
- Show or delete any stored photo from the page.
- 10 effects: direct cut, crossfade, fade out and in, circle, curtain, blinds, slide, zoom,
  falling snow and sparkles. The ball picks at random among the ones you enable.
- Adjustable time per photo, effect duration, brightness, order and image rotation.
- Turns Wi-Fi off by itself to save battery.

## Parts

- ESP32-C3 Super Mini (4 MB)
- 2.1" round display, 360x360, **GC9B72** controller, SPI, 10 pins
- Lithium battery, charger **with protection** (TP4056 type) and a switch
- A clear ball that opens in half and has room for the display

## Wiring

| Display | ESP32-C3 |
|---|---|
| GND | GND |
| VCC | 3V3 (**never 5 V**) |
| SCL | GPIO 6 |
| SDA | GPIO 7 |
| RST | GPIO 4 |
| DC | GPIO 5 |
| CS | GPIO 10 |
| BL / BLK | GPIO 3 |
| SDO, TE | not connected |

Battery → protected charger → switch → 5V and GND pins on the board.

> **Turn the switch off before plugging USB into the board.** The 5V pin is tied to USB and
> would push 5 V into the battery.

## Flashing

1. Install [VS Code](https://code.visualstudio.com) with the PlatformIO extension.
2. Open this folder, plug the board in and click **Upload**, or run:

   ```
   pio run -t upload
   ```

Requires Arduino for ESP32 version 3 (built with 3.3.11). No external libraries are used.
Photo storage is formatted automatically on first boot.

## Usage

1. Turn the ball on. It shows the network name and creates the **Bola de Natal** Wi-Fi network.
   The default password is in `src/config.h`. **Change it on the page.**
2. Connect your phone to that network and open `http://192.168.4.1`.
3. Tap **Escolher fotos** (choose photos), adjust the position and upload.
4. To delete a photo, tap it under **Fotos na bola**, then tap **Apagar foto**.
5. Tap **Desligar o Wi-Fi e começar** (turn Wi-Fi off and start). With nobody on the page for
   3 minutes, it turns off by itself.

To get back to the page, turn the ball off and on.

BOOT button on the board: one press turns Wi-Fi back on; holding it for 5 seconds restores the
default network name and password.

## Troubleshooting

| Symptom | What to do |
|---|---|
| Speckles on the image | In `src/config.h`, lower `SPI_HZ` to `20000000` |
| Inverted colors | Set `TELA_INVERTIDA` to `1` |
| Red and blue swapped | Set `TELA_BGR` to `1` |
| Image is rotated | "Girar a imagem", on the page |
| Black screen | Check the BL wire (GPIO 3) and the 3V3 supply |
| The photo button does not open the gallery | Open the address in Chrome or Safari, not in the window that pops up when you join the Wi-Fi |
| Forgot the password | Hold BOOT for 5 seconds |

## Files

| File | Purpose |
|---|---|
| `src/config.h` | Pins and defaults: whatever changes from one build to another |
| `src/main.cpp` | Slideshow, Wi-Fi, web server and button |
| `src/tela.*` | GC9B72 driver and on-screen text |
| `src/foto.*` | JPEG decoding |
| `src/efeitos.*` | Transition effects |
| `src/fonte.h` | 5x7 font |
| `web/pagina.html` | Maintenance page, embedded in the firmware |
| `particoes.csv` | Layout of the 4 MB flash |

## How it works

- **Capacity.** Measured with 76 real photos in a 2.69 MB LittleFS image, the same size as on the board:

  | Quality | Average per photo | Photos |
  |---|---|---|
  | 70 | 17.5 KB | 141 |
  | **80 (used)** | 21.5 KB | **116** |
  | 90 | 29.9 KB | 86 |

  The quality is `QUALIDADE` in `web/pagina.html`.
- **Effects.** A full frame takes 253 KB, and the C3 does not have that much free memory. Effects
  use both photos at 180x180, scaled up, and the new photo is redrawn at full resolution at the end.
- **JPEG.** Uses the decoder already in the ESP32-C3 ROM. It only opens baseline JPEG, which is
  what browsers generate. The ball rejects any file that is not a 360x360 JPEG.
- **No updates over Wi-Fi.** That space went to the photos. New firmware goes in over USB.
- **Battery.** With Wi-Fi off, the CPU drops from 160 to 80 MHz. While the page is open, the
  slideshow pauses.

### Adding an effect

1. Add a name to `enum Efeito`, before `FX_TOTAL`, in `src/efeitos.h`.
2. Draw one screen line in `montarLinha`, in `src/efeitos.cpp`. `t` goes from 0 to 256.
3. Add the name at the end of `EFEITOS`, in `web/pagina.html`, in the same order.

## Credits

- GC9B72 initialization: [MaliosDark/Arduino_GC9B72](https://github.com/MaliosDark/Arduino_GC9B72), based on the xboot project.
- Font: Adafruit GFX.

Their licenses are in [LICENCAS-DE-TERCEIROS.md](LICENCAS-DE-TERCEIROS.md).

## License

[MIT](LICENSE), © 2026 Flavio Silva (PP1FS). You may use, modify and distribute it, as long as you keep the copyright notice.
