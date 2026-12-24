#include <stdio.h>
#include <string.h>
#include "../artwork_scale.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static unsigned char grey[4096], rgb[4096 * 3];
static unsigned short count[4096];

/* Scale a w x h picture the way the decoders do (each source pixel lands on
 * one thumbnail pixel), then check what the thumbnail shows everywhere. */
static void scale(int w, int h)
{
	int x, y, bad = 0;

	memset(grey, 0x80, sizeof(grey));
	memset(rgb, 0x80, sizeof(rgb));
	memset(count, 0, sizeof(count));
	for (y = 0; y < h; y++)
		for (x = 0; x < w; x++) {
			int d = (y * 64 / h) * 64 + x * 64 / w;
			grey[d] = (unsigned char)(x + y);
			rgb[d * 3] = (unsigned char)x;
			rgb[d * 3 + 1] = (unsigned char)y;
			rgb[d * 3 + 2] = 7;
			count[d]++;
		}
	ArtworkFillGaps(grey, rgb, count, 64, 64, w, h);
	for (y = 0; y < 64; y++)
		for (x = 0; x < 64; x++) {
			const unsigned char *p = rgb + (y * 64 + x) * 3;
			/* A pixel that was hit directly can hold the next source
			 * pixel along when the sizes do not divide evenly. */
			if (w <= 64 && p[0] != x * w / 64 && (!count[y * 64 + x] ||
				p[0] != x * w / 64 + 1)) bad++;
			if (h <= 64 && p[1] != y * h / 64 && (!count[y * 64 + x] ||
				p[1] != y * h / 64 + 1)) bad++;
			if (p[2] != 7 || (w <= 64 && h <= 64 &&
				grey[y * 64 + x] != p[0] + p[1])) bad++;
		}
	if (bad) {
		printf("FAIL %dx%d: %d wrong\n", w, h, bad);
		failures++;
	}
}

static int has(const unsigned long *c, int n, unsigned long want, int slack)
{
	int i;
	for (i = 0; i < n; i++) {
		int r = (int)(c[i] >> 16) - (int)(want >> 16);
		int g = (int)((c[i] >> 8) & 255) - (int)((want >> 8) & 255);
		int b = (int)(c[i] & 255) - (int)(want & 255);
		if (r >= -slack && r <= slack && g >= -slack && g <= slack &&
			b >= -slack && b <= slack)
			return 1;
	}
	return 0;
}

int main(void)
{
	unsigned long c[ARTWORK_MAX_COLOURS];
	int w, h, i, n;

	for (w = 1; w <= 130; w++)
		for (h = 1; h <= 130; h++)
			scale(w, h);

	/* A picture that was only partly decoded keeps its grey remainder. */
	memset(grey, 0x80, sizeof(grey));
	memset(count, 0, sizeof(count));
	grey[0] = 9;
	count[0] = 1;
	ArtworkFillGaps(grey, NULL, count, 64, 64, 32, 32);
	CHECK(grey[1] == 9 && grey[65] == 9 && grey[2] == 0x80 && grey[4095] == 0x80);

	/* One colour, and exactly 64 colours: nothing is approximated. */
	memset(rgb, 0x55, sizeof(rgb));
	n = ArtworkChooseColours(rgb, 4096, c, 64);
	CHECK(n == 1 && c[0] == 0x555555UL);
	for (i = 0; i < 4096; i++) {
		rgb[i * 3] = (unsigned char)((i & 3) * 85);
		rgb[i * 3 + 1] = (unsigned char)(((i >> 2) & 3) * 85);
		rgb[i * 3 + 2] = (unsigned char)(((i >> 4) & 3) * 85);
	}
	n = ArtworkChooseColours(rgb, 4096, c, 64);
	CHECK(n == 64);
	for (i = 0; i < 64; i++)
		CHECK(has(c, n, ((unsigned long)((i & 3) * 85) << 16) |
			((unsigned long)(((i >> 2) & 3) * 85) << 8) |
			(unsigned long)(((i >> 4) & 3) * 85), 0));

	/* The reported case: a sky of many blues on top used up all 64 colours
	 * before the red, yellow and green below it were ever seen. */
	for (i = 0; i < 4096; i++) {
		int y = i / 64;
		unsigned long k = y < 40 ? ((unsigned long)(y + (i & 7)) << 8) + 160UL + (unsigned long)y :
			y < 46 ? 0xe01010UL : y < 48 ? 0xf0d020UL : 0x208020UL;
		rgb[i * 3] = (unsigned char)(k >> 16);
		rgb[i * 3 + 1] = (unsigned char)(k >> 8);
		rgb[i * 3 + 2] = (unsigned char)k;
	}
	n = ArtworkChooseColours(rgb, 4096, c, 64);
	CHECK(n == 64 && has(c, n, 0xe01010UL, 4) && has(c, n, 0xf0d020UL, 4) && has(c, n, 0x208020UL, 4));
	n = ArtworkChooseColours(rgb, 4096, c, 4);
	CHECK(n == 4);
	CHECK(ArtworkChooseColours(rgb, 0, c, 64) == 0);

	if (!failures)
		printf("artwork_scale_test: ok\n");
	return failures != 0;
}
