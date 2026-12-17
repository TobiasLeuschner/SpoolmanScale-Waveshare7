#pragma once

#include <stdint.h>

namespace hw_pins {

#if defined(BOARD_WS_LCD7)

// Waveshare ESP32-S3-Touch-LCD-7 (Rev 1.x). Pins from the Waveshare wiki and
// schematic. Nearly every GPIO drives the RGB panel; what is left for the
// scale is the I2C bus, the "Sensor" header and the UART header.

// The board's own bus, on the "I2C" header: the GT911 touch chip and the
// CH422G IO expander (board.h). Driven by the board code alone (board_io.h).
constexpr int8_t I2C_BOARD_SDA = 8;
constexpr int8_t I2C_BOARD_SCL = 9;

// The sensor bus, PN532 or PN7160 and NAU7802, on the UART2 connector. Not
// the board's I2C header: the CH422G answers to one address per command, and
// its mode command is 0x24, the PN532's address. Every frame for the reader
// would rewrite the expander's outputs, panel supply and backlight included.
//
// GPIO43 and GPIO44 are UART0, which the board routes to the USB to UART chip
// or to this connector by the switch next to it. The switch has to be on
// UART2; on UART1 the chip drives GPIO44 and the bus does not work. The
// firmware talks to the computer over the USB connector (USB CDC) instead.
constexpr int8_t I2C_EXT_SDA = 43;   // UART2 connector, TXD
constexpr int8_t I2C_EXT_SCL = 44;   // UART2 connector, RXD

// Pin 7 of the reader on the "Sensor" header's AD pin: the PN532's RSTPDN or
// the PN7160's VEN. One wire, so the safe pin and the wire are the same.
constexpr int8_t PN532_RESET_WIRE = 6;
constexpr int8_t PN532_RESET_SAFE = 6;
constexpr int8_t NFC_VEN = 6;

// The reader's IRQ on GPIO16, the RS485 transceiver's input and an RTC pad,
// so the reader can still wake the scale from deep sleep.
constexpr int8_t NFC_IRQ = 16;

// No pins left for an HX711 (board.h).
constexpr int8_t HX711_SCK  = -1;
constexpr int8_t HX711_DOUT = -1;

// GT911 INT. Its reset is EXIO1 on the CH422G.
constexpr int8_t TOUCH_INT = 4;

// SD card on SPI. CS is EXIO4 on the CH422G, held low while the card is in use.
constexpr int8_t SD_CS   = -1;
constexpr int8_t SD_SCK  = 12;
constexpr int8_t SD_MOSI = 11;
constexpr int8_t SD_MISO = 13;

// No speaker: GPIO35-37 are the octal PSRAM on this module (board.h).
constexpr int8_t SPK_LRCK = -1;
constexpr int8_t SPK_BCLK = -1;
constexpr int8_t SPK_DOUT = -1;

// The RGB panel, 16 bit RGB565. B3-B7, G2-G7 and R3-R7 are the data lines in
// the order esp_lcd numbers them, data0 = B3 up to data15 = R7.
constexpr int8_t LCD_VSYNC = 3;
constexpr int8_t LCD_HSYNC = 46;
constexpr int8_t LCD_DE    = 5;
constexpr int8_t LCD_PCLK  = 7;
constexpr int8_t LCD_DATA[16] = {
  14, 38, 18, 17, 10,        // B3-B7
  39, 0, 45, 48, 47, 21,     // G2-G7
  1, 2, 42, 41, 40,          // R3-R7
};

// Outputs of the CH422G (EXIO1-EXIO6 on the schematic), as bit numbers.
constexpr uint8_t EXIO_TOUCH_RST  = 1;
constexpr uint8_t EXIO_BACKLIGHT  = 2;
constexpr uint8_t EXIO_LCD_RST    = 3;
constexpr uint8_t EXIO_SD_CS      = 4;
constexpr uint8_t EXIO_USB_SEL    = 5;   // low: USB on GPIO19/20, high: CAN
constexpr uint8_t EXIO_LCD_VDD_EN = 6;

#else

constexpr int8_t I2C_EXT_SDA = 10;   // PN532 + NAU7802 bus
constexpr int8_t I2C_EXT_SCL = 11;   // PN532 + NAU7802 bus

// The PN532's reset line exists in two places, and which one is used is a
// property of the device rather than of the firmware.
//
// Every SpoolmanScale built before September 2026 has the orange RST wire on
// the header opposite the labelled one, where the module brings out an output
// rather than its RSTPD_N input. Measured on the bench: with the wire there,
// holding any connector GPIO low leaves the reader answering
// GetFirmwareVersion with a healthy 0x32010607 - the reset simply never
// reached the chip, on any unit, since May 2026.
//
// Moving the wire to RSTPDN makes it work; verified on 2026-08-29, where the
// same probe returned SILENT while held and the reader came back after. But
// that is a soldering job, most of the fleet will never do it, and driving
// PN532_RESET_WIRE on a device that still has the old wiring puts the ESP32's
// output against the module's. So the pin is only handed to the library after
// a measurement on this very device says the wire was moved - see
// services/nfc_reset.h.
constexpr int8_t PN532_RESET_WIRE = 14;   // EXT_IO5, connector pin 7, brown
// No pin: the library skips its reset pulse for -1. It used to be GPIO12
// (pin 5), which nothing was wired to, but pin 5 is the HX711's SCK now, and a
// pulse that ends high powers the HX711 down. The price is one "Invalid pin
// selected" line from the core's pinMode() at boot, which is no fault.
constexpr int8_t PN532_RESET_SAFE = -1;

// Each connector pin has one role for every reader; only the chip differs
// (Notes, PN7160 6.11). Pin 7 is the PN532's RSTPDN (low = power down) and the
// PN7160's VEN (low = off, high = on). Pin 8 is the reader's IRQ: active low on
// the PN532, active high on the PN7160, where it is mandatory - an NCI chip
// raises it while it has something to read. The 7 wire cable leaves pin 8 empty.
// The PN532 library only sets the IRQ pin to input: in I2C mode it asks the
// bus whether an answer is ready. The wake test reads the line in deep sleep.
constexpr int8_t NFC_VEN = 14;       // EXT_IO5, connector pin 7, orange
constexpr int8_t NFC_IRQ = 21;       // EXT_IO6, connector pin 8, violet

// The HX711, tried when no NAU7802 answers on I2C_EXT (hardware/scale.cpp).
// Side by side on the 7 wire cable, so it needs no 8 pin one (Notes, pin plan).
constexpr int8_t HX711_SCK  = 12;    // EXT_IO3, connector pin 5
constexpr int8_t HX711_DOUT = 13;    // EXT_IO4, connector pin 6

constexpr int8_t TOUCH_SDA = 6;      // FT6336U internal board bus
constexpr int8_t TOUCH_SCL = 5;      // FT6336U internal board bus
constexpr int8_t TOUCH_INT = 7;      // FT6336U INT for wake-up

constexpr int8_t LCD_BACKLIGHT = 45;
// Resets the ST7796 panel and, on this board, the FT6336U touch chip as well.
constexpr int8_t LCD_RESET = 4;

constexpr int8_t SD_CS = 41;
constexpr int8_t SD_SCK = 39;
constexpr int8_t SD_MOSI = 40;
constexpr int8_t SD_MISO = 38;

// The onboard I2S amplifier and its 2-pin SPK connector, per the
// WT32-SC01 Plus datasheet. Driven low from boot until a tone plays, and
// held low across deep sleep, see sound.h.
constexpr int8_t SPK_LRCK = 35;
constexpr int8_t SPK_BCLK = 36;
constexpr int8_t SPK_DOUT = 37;

#endif  // BOARD_WS_LCD7

}
