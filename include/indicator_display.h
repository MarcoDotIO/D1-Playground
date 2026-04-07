/**
 * SenseCAP Indicator D1 - Display & Touch Driver
 * ST7701S 480x480 RGB display + FT5x06 capacitive touch
 * Pin mapping verified against Seeed SDK (sensecap_indicator_board.c)
 */

#ifndef INDICATOR_DISPLAY_H
#define INDICATOR_DISPLAY_H

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>

// ─── Display Pins (ESP32-S3 -> ST7701S) ───
#define LCD_DE    18
#define LCD_VSYNC 17
#define LCD_HSYNC 16
#define LCD_PCLK  21

// RGB data pins (descending GPIO order per channel, per Seeed SDK)
#define LCD_B0 15
#define LCD_B1 14
#define LCD_B2 13
#define LCD_B3 12
#define LCD_B4 11
#define LCD_G0 10
#define LCD_G1 9
#define LCD_G2 8
#define LCD_G3 7
#define LCD_G4 6
#define LCD_G5 5
#define LCD_R0 4
#define LCD_R1 3
#define LCD_R2 2
#define LCD_R3 1
#define LCD_R4 0

// SPI pins (for ST7701S init commands)
#define SPI_SCK  41
#define SPI_MOSI 48
#define SPI_MISO 47

// I2C pins (touch + IO expander)
#define I2C_SDA 39
#define I2C_SCL 40

// Backlight
#define LCD_BL 45

// PCA9535 IO Expander (I2C addr 0x20)
#define PCA9535_ADDR 0x20
// PCA9535 pin assignments (per Seeed SDK)
#define PCA_LCD_CS    4
#define PCA_LCD_RST   5
#define PCA_TP_RST    7

// Touch (0x48 for GX screen variant, 0x38 for DX variant)
#define FT5X06_ADDR 0x48

// Display dimensions
#define SCREEN_WIDTH  480
#define SCREEN_HEIGHT 480

#endif // INDICATOR_DISPLAY_H
