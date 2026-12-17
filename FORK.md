# SpoolmanScale-Waveshare7

This is an **unofficial fork** of [SpoolmanScale](https://github.com/Niko11111/SpoolmanScale)
by Niko11111. It adds support for the **Waveshare ESP32-S3-Touch-LCD-7**
(800 x 480). It is not made, checked or supported by the original project.

- Questions and bugs about the Waveshare build: the
  [issues of this repository](https://github.com/TobiasLeuschner/SpoolmanScale-Waveshare7/issues),
  not the original project's Discord or issues.
- The WT32-SC01 Plus: use the [original project](https://github.com/Niko11111/SpoolmanScale)
  and its releases. This fork publishes no image for it.

## License

SpoolmanScale is licensed under the
[GNU General Public License v3.0 or later](LICENSE), and so is this fork. The
copyright of the original code stays with its authors. The full source of every
firmware image released here is in this repository, under the tag of the release.

The enclosure of the original project is not part of the license and not part
of this fork: it is a MakerWorld Exclusive under the Standard Digital File
License - Community Use (SDFL-C).

## Changes from the original

Modified by Tobias Leuschner, from December 2026. The full list is the git
history of this repository; the main changes:

| Since | Change |
|---|---|
| 2026-12-15 | Runs on the Waveshare ESP32-S3-Touch-LCD-7: panel, GT911 touch, CH422G IO expander, the 480 x 320 layouts scaled to 800 x 480 (`pio run -e waveshare-s3-lcd7`) |
| 2026-12-17 | The material list of the link flow shows full material names (PETG instead of PET) while a vendor has at most 8 |
| 2026-12-17 | Updates of the Waveshare build come from this repository: version tags `vX.Y.Z-wN` rank above the original `vX.Y.Z` they build on and below the next original release |
| 2026-12-17 | PN532 or PN7160 and NAU7802 on their own I2C bus on the UART2 connector (SDA GPIO43, SCL GPIO44, switch on UART2), reader pin 7 on GPIO6, IRQ on GPIO16; the PN532 works again. Touch and IO expander keep the board's I2C header (GPIO8/9) |
| 2026-12-17 | The image carries the line `SpoolmanScale-board:<board>`, so firmware of other Waveshare forks that checks for it accepts this one as a browser upload |
| 2026-12-17 | Dimming, screen off and deep sleep work on the Waveshare board: levels below full are made in the picture (the backlight only knows on and off), a touch the GT911 never took back ends after 300 ms, a tag the reader keeps losing no longer restarts the dimming, and deep sleep no longer ends by itself right away |
| 2026-12-17 | Two palettes in the colours of FiloQ, dark and light, on the Theme page |
| 2026-12-17 | Bluetooth starts on the Waveshare board: the panel's bounce buffers give up 13 kB of internal RAM the Bluetooth stack needs, and the Printer page says so when a scan could not start |
| 2026-12-17 | The Inateck PR40 as a label printer, recognised by its Bluetooth name. Printer models of this fork are numbered from 200 |

## Releases and updates

A release is a tag `vX.Y.Z-wN` that matches `FW_VERSION` in `src/app_config.h`
(and the version line at the top of `src/main.cpp`). The workflow
`.github/workflows/build-all-boards.yml` builds `waveshare-s3-lcd7`, attaches
`SpoolmanScale_ws-lcd7.bin` to the release and writes `version.json` on `main`.
The scale reads that file once a day and offers the update; the manual check on
the scale and in the web interface reads the releases of this repository.
