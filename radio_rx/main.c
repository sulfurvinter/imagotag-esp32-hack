/* 2027-01-01 11:20 - Claude: corrected FREQ word to 2440.000 MHz */
/* 2027-01-01 11:20 - Claude: created; CC2510 GFSK receiver that writes an image to the e-ink panel */
#include "airpacket.h"

__sfr __at(0x80) P0;      __sfr __at(0x86) U0CSR;   __sfr __at(0x88) TCON;
__sfr __at(0x90) P1;      __sfr __at(0xA0) P2;      __sfr __at(0xBE) SLEEP;
__sfr __at(0xC1) U0DBUF;  __sfr __at(0xC2) U0BAUD;  __sfr __at(0xC5) U0GCR;
__sfr __at(0xC6) CLKCON;  __sfr __at(0xD9) RFD;     __sfr __at(0xE1) RFST;
__sfr __at(0xF1) PERCFG;  __sfr __at(0xF3) P0SEL;   __sfr __at(0xFD) P0DIR;
__sfr __at(0xFE) P1DIR;   __sfr __at(0xFF) P2DIR;

__sbit __at(0x80) EPD_PWR;   __sbit __at(0x81) EPD_CS;   __sbit __at(0x92) EPD_DC;
__sbit __at(0x93) EPD_BUSY;  __sbit __at(0xA0) EPD_RST;  __sbit __at(0xA1) LED;
__sbit __at(0xA2) LED_EN;    __sbit __at(0x89) RFTXRXIF;

#define XREG(a) (*(__xdata volatile unsigned char *)(a))
#define SRX   0x02
#define SIDLE 0x04

/* Address, value. Rate, bandwidth, deviation, format and frequency are computed from the
 * datasheet formulas. The tuning values marked * are the usual SmartRF Studio settings for
 * 250 kBaud, written from memory: check them in SmartRF Studio if reception is poor. */
static __code const struct { unsigned int a; unsigned char v; } radio_cfg[] = {
    {0xDF00, 0xD3}, {0xDF01, 0x91},                  /* sync word */
    {0xDF02, AIR_PAYLOAD},                           /* max length */
    {0xDF03, 0x04},                                  /* append status */
    {0xDF04, 0x05},                                  /* CRC, variable length, no whitening */
    {0xDF06, 0x00},
    {0xDF07, 0x0A}, {0xDF08, 0x00},                  /* IF * */
    {0xDF09, 0x5D}, {0xDF0A, 0xD8}, {0xDF0B, 0x9E},  /* 2440 MHz with 26 MHz crystal */
    {0xDF0C, 0x1D}, {0xDF0D, 0x3B},                  /* 650 kHz filter, 250 kBaud */
    {0xDF0E, 0x13},                                  /* GFSK, 30/32 sync */
    {0xDF0F, 0x22}, {0xDF10, 0xF8},
    {0xDF11, 0x62},                                  /* 127 kHz deviation */
    {0xDF13, 0x30}, {0xDF14, 0x14},                  /* idle after packet, auto calibrate */
    {0xDF15, 0x1D}, {0xDF16, 0x1C},                  /* * */
    {0xDF17, 0xC7}, {0xDF18, 0x00}, {0xDF19, 0xB0},  /* * */
    {0xDF1A, 0xB6}, {0xDF1B, 0x10},                  /* * */
    {0xDF1C, 0xEA}, {0xDF1D, 0x0A}, {0xDF1E, 0x00}, {0xDF1F, 0x11},   /* * */
    {0xDF23, 0x88}, {0xDF24, 0x31}, {0xDF25, 0x0B},
};

static void delay_ms(unsigned int ms)
{
    volatile unsigned int i;
    while (ms--)
        for (i = 0; i < 800; i++) ;
}

static void spi(unsigned char b)
{
    EPD_CS = 0;
    U0DBUF = b;
    while (U0CSR & 0x01) ;
    EPD_CS = 1;
}
static void cmd(unsigned char c) { EPD_DC = 0; spi(c); EPD_DC = 1; }

static void flash(unsigned char n)
{
    LED_EN = 1;
    while (n--) { LED = 1; delay_ms(100); LED = 0; delay_ms(200); }
    LED_EN = 0;
}

static void wait_busy(void)
{
    unsigned int t = 40000;
    delay_ms(100);
    while (!EPD_BUSY && --t) delay_ms(1);
    delay_ms(200);
}

static void epd_start(void)
{
    EPD_PWR = 0;  delay_ms(200);
    EPD_RST = 0;  delay_ms(10);
    EPD_RST = 1;  delay_ms(10);
    cmd(0x06); spi(0x17); spi(0x17); spi(0x17);
    cmd(0x04); wait_busy();
    cmd(0x00); spi(0x0F); spi(0x0D);
    cmd(0x61); spi(0x98); spi(0x01); spi(0x28);
    cmd(0x50); spi(0x77);
}

static void epd_finish(unsigned char refresh)
{
    if (refresh) { cmd(0x12); wait_busy(); }
    cmd(0x02); wait_busy();
    cmd(0x07); spi(0xA5);
    EPD_PWR = 1;
}

static __xdata unsigned char pkt[AIR_PAYLOAD];

/* Wait for one RF byte; 0 on timeout. */
static unsigned char rf_byte(__data unsigned char *b, unsigned int t)
{
    while (!RFTXRXIF)
        if (--t == 0) return 0;
    RFTXRXIF = 0;              /* clear before reading RFD */
    *b = RFD;
    return 1;
}

/* Returns 1 when a packet with good CRC and our ID is in pkt[]. */
static unsigned char receive(void)
{
    __data unsigned char len, i, b, status;

    RFST = SIDLE;
    RFTXRXIF = 0;
    RFST = SRX;
    if (!rf_byte(&len, 60000)) return 0;          /* nothing on air */
    if (len != AIR_PAYLOAD) return 0;
    for (i = 0; i < AIR_PAYLOAD; i++) {
        if (!rf_byte(&b, 2000)) return 0;
        pkt[i] = b;
    }
    if (!rf_byte(&b, 2000) || !rf_byte(&status, 2000)) return 0;   /* RSSI, LQI|CRC_OK */
    return (status & 0x80) && pkt[0] == TAG_ID0 && pkt[1] == TAG_ID1 &&
           pkt[2] == TAG_ID2 && pkt[3] == TAG_ID3;
}

void main(void)
{
    unsigned char i, image_no = 0, shown = 0, have_shown = 0, busy = 0;
    unsigned int seq, next = 0, offset = 0, idle = 0;

    CLKCON = 0x80;                     /* 26 MHz crystal */
    while (!(SLEEP & 0x40)) ;
    SLEEP |= 0x04;

    EPD_PWR = 1; EPD_CS = 1; EPD_DC = 1; EPD_RST = 1; LED = 0; LED_EN = 0;
    PERCFG &= ~0x01;
    U0CSR = 0x00; U0GCR = 0x31; U0BAUD = 0x00; U0CSR |= 0x40;
    P0SEL |= 0x28;
    P0DIR |= 0x2B;
    P1DIR |= 0x04; P1DIR &= ~0x08;
    P2DIR |= 0x07;

    for (i = 0; i < sizeof radio_cfg / sizeof radio_cfg[0]; i++)
        XREG(radio_cfg[i].a) = radio_cfg[i].v;

    flash(2);                          /* listening */

    for (;;) {
        if (!receive()) {
            /* give up on a half-received image after a long silence */
            if (busy && ++idle > 600) { epd_finish(0); busy = 0; flash(4); }
            continue;
        }
        seq = pkt[5] | ((unsigned int)pkt[6] << 8);
        if (have_shown && pkt[4] == shown) continue;      /* already on screen */

        if (!busy || pkt[4] != image_no) {                /* wait for the start */
            if (seq != 0) continue;
            if (!busy) epd_start();
            image_no = pkt[4]; busy = 1; next = 0; offset = 0;
            cmd(0x10);
        }
        if (seq != next) continue;                        /* caught on a later pass */
        idle = 0;

        for (i = 0; i < AIR_DATA && offset < IMAGE_BYTES; i++, offset++) {
            if (offset == PLANE_BYTES) cmd(0x13);
            spi(pkt[7 + i]);
        }
        if (++next == PACKETS) {
            epd_finish(1);
            shown = image_no; have_shown = 1; busy = 0;
            flash(1);                  /* done */
        }
    }
}
