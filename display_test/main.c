/* 2027-01-01 11:06 - Claude: set U0CSR bit 6 as imagotag-hack does */
/* 2027-01-01 11:06 - Claude: enable LED booster (P2.2), startup blink, detect display not answering */
/* 2026-12-31 15:40 - Claude: created; CC2510 e-ink "hello world" test, pins taken from the original firmware */
#include "render.h"

__sfr __at(0x80) P0;      __sfr __at(0x86) U0CSR;   __sfr __at(0x90) P1;
__sfr __at(0xA0) P2;      __sfr __at(0xBE) SLEEP;   __sfr __at(0xC1) U0DBUF;
__sfr __at(0xC2) U0BAUD;  __sfr __at(0xC5) U0GCR;   __sfr __at(0xC6) CLKCON;
__sfr __at(0xF1) PERCFG;  __sfr __at(0xF3) P0SEL;   __sfr __at(0xFD) P0DIR;
__sfr __at(0xFE) P1DIR;   __sfr __at(0xFF) P2DIR;

__sbit __at(0x80) EPD_PWR;   /* P0.0, low = on (assumed) */
__sbit __at(0x81) EPD_CS;    /* P0.1 */
__sbit __at(0x92) EPD_DC;    /* P1.2 */
__sbit __at(0x93) EPD_BUSY;  /* P1.3, low = busy */
__sbit __at(0xA0) EPD_RST;   /* P2.0 */
__sbit __at(0xA1) LED;       /* P2.1, white LED (also debug data) */
__sbit __at(0xA2) LED_EN;    /* P2.2, LED boost enable (also debug clock) */

static void delay_ms(unsigned int ms)   /* rough, not calibrated */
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
    unsigned char i;
    for (i = 0; i < n; i++) {
        LED = 1; delay_ms(200);
        LED = 0; delay_ms(300);
    }
}

/* Blink forever: 'n' flashes, pause. Never returns. */
static void blink(unsigned char n)
{
    EPD_PWR = 1;
    for (;;) {
        flash(n);
        delay_ms(1500);
    }
}

static void wait_busy(void)
{
    unsigned int t = 30000;          /* at least 30 s */
    delay_ms(100);
    while (!EPD_BUSY) {
        delay_ms(1);
        if (--t == 0) blink(3);      /* display never became ready */
    }
    delay_ms(200);
}

static void send_plane(unsigned char command, unsigned char plane)
{
    int row;
    unsigned char col;
    cmd(command);
    for (row = 0; row < ROWS; row++)
        for (col = 0; col < ROW_BYTES; col++)
            spi(panel_byte(plane, row, col));
}

void main(void)
{
    CLKCON = 0x80;                    /* 26 MHz crystal */
    while (!(SLEEP & 0x40)) ;
    SLEEP |= 0x04;

    EPD_PWR = 1; EPD_CS = 1; EPD_DC = 1; EPD_RST = 1; LED = 0;
    PERCFG &= ~0x01;                  /* USART0 on P0 */
    U0CSR = 0x00;                     /* SPI master */
    U0GCR = 0x31;                     /* mode 0, MSB first, 3.25 MHz */
    U0BAUD = 0x00;
    U0CSR |= 0x40;                    /* as in imagotag-hack */
    P0SEL |= 0x28;                    /* P0.3 MOSI, P0.5 SCK */
    P0DIR |= 0x2B;
    P1DIR |= 0x04; P1DIR &= ~0x08;
    P2DIR |= 0x03;

    delay_ms(5000);                   /* time to unplug the debug clock wire */
    LED_EN = 1; P2DIR |= 0x04;
    flash(2);                         /* 2 flashes = program is running */

    EPD_PWR = 0;  delay_ms(1000);
    EPD_RST = 0;  delay_ms(100);
    EPD_RST = 1;  delay_ms(100);

    cmd(0x06); spi(0x17); spi(0x17); spi(0x17);   /* booster soft start */
    cmd(0x04); wait_busy();                       /* power on */
    cmd(0x00); spi(0x0F); spi(0x0D);              /* panel setting */
    cmd(0x61); spi(0x98); spi(0x01); spi(0x28);   /* 152 x 296 */
    cmd(0x50); spi(0x77);                         /* VCOM / data interval */

    flash(1);                         /* display powered, sending image */
    send_plane(0x10, 0);
    send_plane(0x13, 1);

    cmd(0x12); delay_ms(100);         /* refresh */
    if (EPD_BUSY) blink(4);           /* never went busy: display not answering */
    wait_busy();
    cmd(0x02); wait_busy();           /* power off */
    cmd(0x07); spi(0xA5);             /* deep sleep */

    blink(1);                         /* done */
}
