/* Two small helpers shared by the ReAction and GadTools artwork code:
 * filling the gaps left when a small picture is scaled up, and choosing the
 * colours the plain window asks the screen for.  No system calls, so
 * tests/artwork_scale_test.c runs the same code on the build machine. */
#ifndef MINTAMP_ARTWORK_SCALE_H
#define MINTAMP_ARTWORK_SCALE_H

#define ARTWORK_MAX_PIXELS 4096 /* 64 x 64 */
#define ARTWORK_MAX_COLOURS 64

/* The decoders add every source pixel to the thumbnail pixel it lands on.  A
 * source smaller than the thumbnail (a 32x32 favicon) never reaches some of
 * them, which used to show as a grid of grey dots.  Copy each of those from
 * the source pixel that covers it.  Pixels with a count are never changed. */
static void ArtworkFillGaps(unsigned char *grey, unsigned char *rgb,
	const unsigned short *count, int outW, int outH, int srcW, int srcH)
{
	int x, y;

	if (srcW <= 0 || srcH <= 0 || (srcW >= outW && srcH >= outH))
		return;
	for (y = 0; y < outH; y++) {
		int fromY = srcH < outH ? ((y * srcH / outH) * outH) / srcH : y;
		for (x = 0; x < outW; x++) {
			int dst = y * outW + x, src;
			if (count[dst])
				continue;
			src = fromY * outW +
				(srcW < outW ? ((x * srcW / outW) * outW) / srcW : x);
			if (!count[src])
				continue;
			grey[dst] = grey[src];
			if (rgb) {
				rgb[dst * 3] = rgb[src * 3];
				rgb[dst * 3 + 1] = rgb[src * 3 + 1];
				rgb[dst * 3 + 2] = rgb[src * 3 + 2];
			}
		}
	}
}

typedef struct {
	unsigned short start, count;
	unsigned char axis, range;	/* widest channel and its spread */
} ArtworkBox;

static void ArtworkMeasureBox(const unsigned char *rgb,
	const unsigned short *order, ArtworkBox *box)
{
	unsigned char lo[3], hi[3];
	int i, c;

	lo[0] = lo[1] = lo[2] = 255;
	hi[0] = hi[1] = hi[2] = 0;
	for (i = box->start; i < box->start + box->count; i++) {
		const unsigned char *p = rgb + order[i] * 3;
		for (c = 0; c < 3; c++) {
			if (p[c] < lo[c]) lo[c] = p[c];
			if (p[c] > hi[c]) hi[c] = p[c];
		}
	}
	box->axis = 0;
	box->range = 0;
	for (c = 0; c < 3; c++)
		if (hi[c] - lo[c] > box->range) {
			box->range = (unsigned char)(hi[c] - lo[c]);
			box->axis = (unsigned char)c;
		}
}

/* Choose up to maxColours colours (0xRRGGBB) that stand for the whole picture:
 * keep splitting the group of pixels with the widest spread at its average,
 * then use each group's average.  A picture with no more colours than that
 * gets exactly its own colours. */
static int ArtworkChooseColours(const unsigned char *rgb, int pixels,
	unsigned long *colours, int maxColours)
{
	static unsigned short order[ARTWORK_MAX_PIXELS];
	static ArtworkBox boxes[ARTWORK_MAX_COLOURS];
	int used = 1, i, c;

	if (pixels <= 0 || pixels > ARTWORK_MAX_PIXELS || maxColours <= 0)
		return 0;
	if (maxColours > ARTWORK_MAX_COLOURS)
		maxColours = ARTWORK_MAX_COLOURS;
	for (i = 0; i < pixels; i++)
		order[i] = (unsigned short)i;
	boxes[0].start = 0;
	boxes[0].count = (unsigned short)pixels;
	ArtworkMeasureBox(rgb, order, &boxes[0]);

	while (used < maxColours) {
		ArtworkBox *box = boxes, *other = boxes + used;
		unsigned long best = 0, sum = 0;
		int lo, hi, mean;

		for (i = 0; i < used; i++) {
			unsigned long score = (unsigned long)boxes[i].range *
				boxes[i].count;
			if (score > best) {
				best = score;
				box = boxes + i;
			}
		}
		if (!best)
			break;	/* every group is a single colour */
		lo = box->start;
		hi = box->start + box->count;
		c = box->axis;
		for (i = lo; i < hi; i++)
			sum += rgb[order[i] * 3 + c];
		mean = (int)(sum / box->count);
		while (lo < hi) {
			unsigned short pixel = order[lo];
			if (rgb[pixel * 3 + c] <= mean)
				lo++;
			else {
				order[lo] = order[--hi];
				order[hi] = pixel;
			}
		}
		other->start = (unsigned short)lo;
		other->count = (unsigned short)(box->start + box->count - lo);
		box->count = (unsigned short)(lo - box->start);
		ArtworkMeasureBox(rgb, order, box);
		ArtworkMeasureBox(rgb, order, other);
		used++;
	}

	for (i = 0; i < used; i++) {
		unsigned long sum[3], half = boxes[i].count / 2;
		int j;
		sum[0] = sum[1] = sum[2] = half;
		for (j = boxes[i].start; j < boxes[i].start + boxes[i].count; j++)
			for (c = 0; c < 3; c++)
				sum[c] += rgb[order[j] * 3 + c];
		colours[i] = ((sum[0] / boxes[i].count) << 16) |
			((sum[1] / boxes[i].count) << 8) | (sum[2] / boxes[i].count);
	}
	return used;
}

#endif
