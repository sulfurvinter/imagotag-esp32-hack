/* 2027-01-01 14:52 - Claude: test picture, same panel layout code as imagotag/display_test/render.h */
#define __code
/* Landscape canvas 296x152. Panel RAM is 296 rows of 19 bytes, MSB = leftmost. */
#define ROWS 296
#define ROW_BYTES 19

static __code const char chars[] = " ABCDEHKLNOPRTW12";
static __code const unsigned char font[][5] = {   /* 5 columns, bit0 = top */
  {0x00,0x00,0x00,0x00,0x00}, {0x7E,0x11,0x11,0x11,0x7E}, {0x7F,0x49,0x49,0x49,0x36},
  {0x3E,0x41,0x41,0x41,0x22}, {0x7F,0x41,0x41,0x22,0x1C}, {0x7F,0x49,0x49,0x49,0x41},
  {0x7F,0x08,0x08,0x08,0x7F}, {0x7F,0x08,0x14,0x22,0x41}, {0x7F,0x40,0x40,0x40,0x40},
  {0x7F,0x04,0x08,0x10,0x7F}, {0x3E,0x41,0x41,0x41,0x3E}, {0x7F,0x09,0x09,0x09,0x06},
  {0x7F,0x09,0x19,0x29,0x46}, {0x01,0x01,0x7F,0x01,0x01}, {0x3F,0x40,0x38,0x40,0x3F},
  {0x00,0x42,0x7F,0x40,0x00}, {0x42,0x61,0x51,0x49,0x46}
};

/* 1 if pixel (x,y) is inside text drawn at (x0,y0), scale 4 */
static unsigned char in_text(__code const char *s, int x0, int y0, int x, int y)
{
    int dx = x - x0, dy = y - y0;
    unsigned char col, i, c;
    if (dx < 0 || dy < 0 || dy >= 7 * 4) return 0;
    dx >>= 2; dy >>= 2;
    for (; *s; s++, dx -= 6) {
        if (dx >= 6) continue;
        col = (unsigned char)dx;
        if (col == 5) return 0;
        c = (unsigned char)*s;
        for (i = 0; chars[i]; i++)
            if ((unsigned char)chars[i] == c) return (font[i][col] >> dy) & 1;
        return 0;
    }
    return 0;
}

/* One panel byte; 0 bits are "ink". plane 0 = command 0x10, plane 1 = command 0x13 */
static unsigned char panel_byte(unsigned char plane, int row, unsigned char bcol)
{
    unsigned char bit, out = 0xFF;
    int x = row, y;
    for (bit = 0; bit < 8; bit++) {
        unsigned char ink;
        y = 151 - (bcol * 8 + bit);
        if (plane == 0)     /* text + 4 px frame */
            ink = x < 4 || x >= 292 || y < 4 || y >= 148 ||
                  in_text("OTA HELLO", 16, 30, x, y) || in_text("PACKET 1", 16, 70, x, y);
        else
            ink = in_text("BEACON", 16, 110, x, y);
        if (ink) out &= ~(0x80 >> bit);
    }
    return out;
}
