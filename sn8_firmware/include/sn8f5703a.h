#ifndef SN8F5703A_H
#define SN8F5703A_H

#include <stdint.h>

/* SN8F5703A SFR addresses, taken from the Sonix datasheet. */
__sfr __at (0x80) P0;
__sfr __at (0x81) SP;
__sfr __at (0x88) TCON;
__sfr __at (0x89) TMOD;
__sfr __at (0x8A) TL0;
__sfr __at (0x8B) TL1;
__sfr __at (0x8C) TH0;
__sfr __at (0x8D) TH1;
__sfr __at (0x8F) PEDGE;
__sfr __at (0x86) WDTR;
__sfr __at (0x8E) CKCON;
__sfr __at (0x90) P1;
__sfr __at (0x94) PECMD;
__sfr __at (0x95) PEROML;
__sfr __at (0x96) PEROMH;
__sfr __at (0x97) PERAM;
__sfr __at (0x9A) IEN2;
__sfr __at (0x9E) P2CON;
__sfr __at (0xA0) P2;
__sfr __at (0xA8) IEN0;
__sfr __at (0xBF) IRCON2;
__sfr __at (0xC0) IRCON;
__sfr __at (0xC8) T2CON;
__sfr __at (0xCC) TL2;
__sfr __at (0xCD) TH2;
__sfr __at (0xD2) ADM;
__sfr __at (0xD3) ADB;
__sfr __at (0xD4) ADR;
__sfr __at (0xD5) VREFH;
__sfr __at (0xD6) P1CON;
__sfr __at (0xE4) P0OC;
__sfr __at (0xE5) CLKSEL;
__sfr __at (0xE6) CLKCMD;
__sfr __at (0xF1) P0UR;
__sfr __at (0xF2) P1UR;
__sfr __at (0xF3) P2UR;
__sfr __at (0xF9) P0M;
__sfr __at (0xFA) P1M;
__sfr __at (0xFB) P2M;

/* Bit-addressable pins used by this bring-up firmware. */
__sbit __at (0x80) BUZZER;      /* P0.0, SOP24 pin 2 */
__sbit __at (0x81) HC595_LATCH; /* P0.1, SOP24 pin 3 */
__sbit __at (0x82) SPI_CS;      /* P0.2/INT1, SOP24 pin 4 <- ESP GPIO10 */
__sbit __at (0x83) SPI_CLOCK;   /* P0.3, SOP24 pin 5 <- ESP GPIO11 */
__sbit __at (0x84) RH_ENABLE;   /* P0.4, SOP24 pin 6 */
__sbit __at (0x85) HC595_DATA;  /* P0.5, SOP24 pin 7 */
__sbit __at (0x86) HC595_CLOCK; /* P0.6, SOP24 pin 8 */
__sbit __at (0x87) TM1729_SCL;  /* P0.7, SOP24 pin 9 */
__sbit __at (0x90) TM1729_SDA;  /* P1.0, SOP24 pin 10 */
__sbit __at (0x92) ESP_LINK_TX; /* P1.2, SOP24 pin 12 -> ESP32-S3 GPIO12 (UART TX / SPI MISO) */
__sbit __at (0x93) BUTTON_START_STOP; /* P1.3, SOP24 pin 13 */
__sbit __at (0x94) BUTTON_DOWN;       /* P1.4, SOP24 pin 14 */
__sbit __at (0x95) BUTTON_ENTER;      /* P1.5, SOP24 pin 15 */
__sbit __at (0x96) BUTTON_UP;         /* P1.6, SOP24 pin 16 */
__sbit __at (0x97) ESP_LINK_RX; /* P1.7, SOP24 pin 17 <- ESP32-S3 GPIO13 (UART RX / SPI MOSI) */
__sbit __at (0xA2) BACKLIGHT;   /* P2.2, SOP24 pin 21; high = on */
__sbit __at (0xA3) FAN;         /* P2.3, SOP24 pin 20; high = on */
__sbit __at (0xA4) HEATER_N;    /* P2.4, SOP24 pin 19; high = off */

__sbit __at (0x8C) TR0;
__sbit __at (0x8D) TF0;
__sbit __at (0x8E) TR1;
__sbit __at (0x8F) TF1;
__sbit __at (0x8B) IE1;
__sbit __at (0xA9) ET0;
__sbit __at (0xAA) EX1;
__sbit __at (0xAD) ET2;
__sbit __at (0xAF) EA;
__sbit __at (0xC6) TF2;

#define ADM_ADENB 0x80u
#define ADM_ADS   0x40u
#define ADM_EOC   0x20u

#endif
