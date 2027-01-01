/* 2027-01-01 11:20 - Claude: created; on-air format shared by the CC2510 receiver and the ESP32 sender */
#ifndef AIRPACKET_H
#define AIRPACKET_H

/* Radio: 2440.000 MHz, GFSK, 250 kBaud, +/-127 kHz deviation, bit '1' = +deviation, MSB first.
 * On air: AA AA AA AA | D3 91 D3 91 | LEN | PAYLOAD | CRC_hi CRC_lo
 * CRC16: poly 0x8005, init 0xFFFF, MSB first, over LEN + PAYLOAD. No whitening, no FEC.
 * PAYLOAD: tag_id[4] | image_no | seq_lo seq_hi | data[32]
 * Image: 5624 bytes black plane then 5624 bytes red plane, 0 bit = ink.
 * Rows of 19 bytes, 296 rows, MSB = leftmost (portrait panel RAM order). */

#define TAG_ID0 0x12            /* change these; sender and receiver must agree */
#define TAG_ID1 0x34
#define TAG_ID2 0x56
#define TAG_ID3 0x78

#define AIR_DATA     32
#define AIR_PAYLOAD  (4 + 1 + 2 + AIR_DATA)          /* 39 */
#define AIR_BYTES    (4 + 4 + 1 + AIR_PAYLOAD + 2)   /* 50, = 1.6 ms */
#define PLANE_BYTES  5624u
#define IMAGE_BYTES  (2u * PLANE_BYTES)
#define PACKETS      ((IMAGE_BYTES + AIR_DATA - 1) / AIR_DATA)   /* 352 */

#ifndef __SDCC   /* sender side */
#include <stdint.h>
#include <string.h>
/* Fill out[AIR_BYTES] with packet 'seq' of image[IMAGE_BYTES]. */
static inline void air_build(uint8_t *out, const uint8_t *image, uint8_t image_no, uint16_t seq)
{
    static const uint8_t head[] = {0xAA,0xAA,0xAA,0xAA, 0xD3,0x91,0xD3,0x91, AIR_PAYLOAD,
                                   TAG_ID0,TAG_ID1,TAG_ID2,TAG_ID3};
    size_t off = (size_t)seq * AIR_DATA, n = IMAGE_BYTES - off;
    uint16_t crc = 0xFFFF;
    int i, b;
    memcpy(out, head, sizeof head);
    out[13] = image_no; out[14] = seq & 0xFF; out[15] = seq >> 8;
    memset(out + 16, 0xFF, AIR_DATA);
    memcpy(out + 16, image + off, n < AIR_DATA ? n : AIR_DATA);
    for (i = 8; i < AIR_BYTES - 2; i++) {
        crc ^= (uint16_t)out[i] << 8;
        for (b = 0; b < 8; b++) crc = (crc & 0x8000) ? (crc << 1) ^ 0x8005 : crc << 1;
    }
    out[AIR_BYTES - 2] = crc >> 8; out[AIR_BYTES - 1] = crc & 0xFF;
}
#endif
#endif
