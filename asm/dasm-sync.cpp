

#include "../inc/cpp/unisym"

#define SYNC_MAX 4096           // Initial sync-point capacity.

// Store sync points in a min-heap ordered by position.

static struct Sync {
	uint32_t pos;
	uint32_t length;
} *synx;
static int max_synx, nsynx;

void init_sync(void)
{
	max_synx = SYNC_MAX-1;
	synx = (Sync*)malc(SYNC_MAX * sizeof(*synx));
	nsynx = 0;
}

void add_sync(uint32_t pos, uint32_t length)
{
	int i;

	if (nsynx >= max_synx) {
		max_synx = (max_synx << 1) + 1;
		synx = (Sync*)realloc(synx, (max_synx + 1) * sizeof(*synx));
	}

	nsynx++;
	synx[nsynx].pos = pos;
	synx[nsynx].length = length;

	for (i = nsynx; i > 1; i /= 2) {
		if (synx[i / 2].pos > synx[i].pos) {
			struct Sync t;
			t = synx[i / 2];
			synx[i / 2] = synx[i];
			synx[i] = t;		// Move the new entry toward the heap root.
		}
	}
}

uint32_t next_sync(uint32_t position, uint32_t *length)
{
	while (nsynx > 0 && synx[1].pos + synx[1].length <= position) {
		int i, j;
		struct Sync t;
		t = synx[nsynx];
		synx[nsynx] = synx[1];
		synx[1] = t;			// Move the expired root to the heap tail.

		nsynx--;

		i = 1;
		while (i * 2 <= nsynx) {
			j = i * 2;
			if (synx[j].pos < synx[i].pos &&
				(j + 1 > nsynx || synx[j + 1].pos > synx[j].pos)) {
				t = synx[j];
				synx[j] = synx[i];
				synx[i] = t;	// Move the smaller child up.
				i = j;
			} else if (j + 1 <= nsynx && synx[j + 1].pos < synx[i].pos) {
				t = synx[j + 1];
				synx[j + 1] = synx[i];
				synx[i] = t;	// Move the smaller child up.
				i = j + 1;
			} else
				break;
		}
	}

	if (nsynx > 0) {
		if (length)
			*length = synx[1].length;
		return synx[1].pos;
	} else {
		if (length)
			*length = 0L;
		return 0;
	}
}

