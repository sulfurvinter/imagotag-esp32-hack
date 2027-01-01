/* 2027-01-01 14:59 - Claude: 30 ms silence before each round so printing cannot damage packets */
/* 2027-01-01 14:58 - Claude: back to 5 MS/s with a 16k sample ring; modulate a few bytes at a time */
/* 2027-01-01 14:57 - Claude: own table-driven GFSK modulator (gfsk_modx was too slow per packet), 2.5 MS/s */
/* 2027-01-01 14:55 - Claude: 5 MS/s (zsdr's fast 8x interpolation), print timing statistics */
/* 2027-01-01 14:54 - Claude: lower sender thread priority */
/* 2027-01-01 14:52 - Claude: created; sends a test image to the CC2510 tag as 250 kBaud GFSK on 2440 MHz */
#include <math.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zsdr/zsdr.h>
#include <zsdr/zsdr_tx.h>

#include "airpacket.h"
#include "pattern.h"

#define FS          5000000u              /* input rate, zsdr interpolates x8 to 40 MS/s */
#define SPB         20                    /* samples per bit: 250 kBaud (tag: 249.94) */
#define DEVIATION   126953.0f
#define AMPLITUDE   8000                  /* full scale is 16384 */
#define TX_STEP     8                     /* power step 0..zsdr_tx_gain_max() */
#define GAP_SAMPLES (FS / 1000 * 3)       /* 3 ms between packets */
#define PAUSE_MS    1500                  /* after packet 0: tag powers its display */
#define ROUNDS      20
#define QUEUE_MAX   10000u                /* ~2 ms ahead of the air */

static uint8_t image[IMAGE_BYTES];
#define CHUNK 4                   /* bytes modulated per write */
static struct zsdr_iq16 samples[CHUNK * 8 * SPB];
static const struct zsdr_iq16 silence[1000];
static int32_t step[8][SPB];      /* phase step per sample, by (prev, cur, next) bit */
static struct zsdr_iq16 wave[1024];

/* Gaussian filtered frequency pulse, BT = 1, computed once. */
static void mod_init(void)
{
	const float k = 3.14159265f * 1.0f * sqrtf(2.0f / logf(2.0f));

	for (int i = 0; i < 1024; i++) {
		float a = 6.2831853f * i / 1024.0f;

		wave[i].i = (int16_t)(AMPLITUDE * cosf(a));
		wave[i].q = (int16_t)(AMPLITUDE * sinf(a));
	}
	for (int c = 0; c < 8; c++) {
		for (int n = 0; n < SPB; n++) {
			float t = (n + 0.5f) / SPB, f = 0.0f;

			for (int j = -1; j <= 1; j++) {
				float bit = (c >> (1 - j)) & 1 ? 1.0f : -1.0f;

				f += bit * 0.5f * (erff(k * (t - j)) - erff(k * (t - j - 1)));
			}
			step[c][n] = (int32_t)(f * DEVIATION / FS * 4294967296.0f);
		}
	}
}

/* MSB first; returns the number of samples. */
static size_t modulate(const uint8_t *air, int first, int count, uint32_t *ph,
		       struct zsdr_iq16 *out)
{
	uint32_t phase = *ph, ctx;
	size_t n = 0;
	const int bits = AIR_BYTES * 8;
#define BIT(b) ((b) >= 0 && (b) < bits ? (air[(b) >> 3] >> (7 - ((b) & 7))) & 1 : 0)

	for (int b = first * 8; b < (first + count) * 8 && b < bits; b++) {
		ctx = (BIT(b - 1) << 2) | (BIT(b) << 1) | BIT(b + 1);
		for (int i = 0; i < SPB; i++) {
			phase += (uint32_t)step[ctx][i];
			out[n++] = wave[phase >> 22];
		}
	}
	*ph = phase;
	return n;
}
static uint64_t render_cyc, write_cyc, sleep_cyc;

static int push(const struct zsdr_iq16 *s, size_t n)
{
	while (n) {
		int r;

		uint32_t c0 = k_cycle_get_32(), c1;

		while (zsdr_tx_dac_queued() > QUEUE_MAX) {
			k_usleep(200);
		}
		c1 = k_cycle_get_32();
		r = zsdr_tx_write(s, n);
		sleep_cyc += c1 - c0;
		write_cyc += k_cycle_get_32() - c1;
		if (r < 0) {
			return r;
		}
		s += r;
		n -= r;
		if (r == 0) {
			k_msleep(1);
		}
	}
	return 0;
}

static int push_silence(uint32_t n)
{
	while (n) {
		uint32_t c = MIN(n, ARRAY_SIZE(silence));

		int r = push(silence, c);

		if (r) {
			return r;
		}
		n -= c;
	}
	return 0;
}

static int send_packet(uint8_t image_no, uint16_t seq)
{
	static uint8_t air[AIR_BYTES];
	uint32_t c0, phase = 0;
	size_t n;
	int r;

	air_build(air, image, image_no, seq);
	r = 0;
	for (int first = 0; first < AIR_BYTES && !r; first += CHUNK) {
		c0 = k_cycle_get_32();
		n = modulate(air, first, CHUNK, &phase, samples);
		render_cyc += k_cycle_get_32() - c0;
		r = push(samples, n);
	}
	return r ? r : push_silence(GAP_SAMPLES);
}

static void make_image(void)
{
	for (int plane = 0; plane < 2; plane++) {
		for (int row = 0; row < ROWS; row++) {
			for (int col = 0; col < ROW_BYTES; col++) {
				image[plane * PLANE_BYTES + row * ROW_BYTES + col] =
					panel_byte(plane, row, col);
			}
		}
	}
}

int main(void)
{
	/* the tag ignores an image number it has already shown, so vary it per boot */
	uint8_t image_no = (uint8_t)k_cycle_get_32();
	int r;

	k_msleep(2000);
	make_image();
	mod_init();
	r = zsdr_init();
	printk("tag_sender: zsdr_init %d\n", r);
	if (r) {
		return 0;
	}
	r = zsdr_tx_set_gain(TX_STEP);
	printk("tag_sender: power step %d of %d: %d\n", TX_STEP, zsdr_tx_gain_max(), r);
	k_thread_priority_set(k_current_get(), 14);  /* below zsdr's player and fillers */

	for (;;) {
		struct zsdr_tx_dac_stats st;

		r = zsdr_tx_start(2440000000ULL, FS);
		printk("tag_sender: tx_start %d, image %u\n", r, image_no);
		if (r) {
			k_msleep(5000);
			continue;
		}
		for (int round = 0; round < ROUNDS && !r; round++) {
			int64_t t0 = k_uptime_get();

			r = push_silence(FS / 1000 * 30);

			for (uint16_t seq = 0; seq < PACKETS && !r; seq++) {
				r = send_packet(image_no, seq);
				if (!r && seq == 0 && round == 0) {
					r = push_silence(FS / 1000 * PAUSE_MS);
				}
			}
			zsdr_tx_dac_get_stats(&st);
			printk("round %d/%d: err %d, %lld ms, played %llu dropped %llu "
			       "underruns %u overruns %u errors %u\n",
			       round + 1, ROUNDS, r, k_uptime_get() - t0, st.played, st.dropped,
			       st.underruns, st.overruns, st.errors);
			printk("  x%u simd %d simd8 %d fill_max %u us, blocks %u/%u fill_us %u/%u, "
			       "render %llu ms\n", st.interp, st.simd, st.simd8, st.fill_us_max,
			       st.fill_blocks[0], st.fill_blocks[1], st.fill_us[0], st.fill_us[1],
			       k_cyc_to_ms_floor64(render_cyc));
			printk("  x write %llu ms, sleep %llu ms\n", k_cyc_to_ms_floor64(write_cyc),
			       k_cyc_to_ms_floor64(sleep_cyc));
			render_cyc = write_cyc = sleep_cyc = 0;
		}
		k_msleep(100);
		zsdr_tx_stop();
		printk("tag_sender: pausing 30 s\n");
		k_msleep(30000);
	}
}
