#include "learning.h"

/* A priority hop never moves the ordinary scan cursor. */
typedef struct { uint32_t key, age, weight; } ScanPick;
_Static_assert(SCAN_TRACKS == 12, "match scan_target in instruments.rs");
extern uint32_t scan_target(const ScanPick *picks, uint32_t turn, uint32_t reply_only);
static bool s_smart_scan;
static int s_regular_ch;
static uint32_t s_regular_freq;
static uint8_t s_regular_hops;
static uint32_t s_priority_turn;

static bool priority_hop(uint32_t next, const uint8_t *map, uint32_t lo, uint32_t hi)
{
	if (!s_regular_hops) return false;
	bool reply_only = s_regular_hops == 1;
	ScanPick picks[SCAN_TRACKS] = {0};
	for (unsigned i = 0; i < SCAN_TRACKS; i++) {
		const ScanTrack *t = &s_tracks[i];
		uint32_t age = gAppsUptimeMs - t->end;
		if (!t->calls || age >= RECENT_MS || (reply_only && age >= REPLY_MS) || filtered(t)) continue;
		uint32_t key = t->freq;
		if (map) {
			unsigned n = (unsigned)t->ch;
			if (n >= CHANNEL_COUNT || (int)n == s_ch || !(map[n >> 3] & ~s_skip.map[n >> 3] & (1u << (n & 7u)))) continue;
			key = n + 1;
		} else if (key == gVfo.freq || !FREQ_OK(key) || key < lo || key > hi || skipped(key)) {
			continue;
		}
		if (key != next) picks[i] = (ScanPick){key, age, activity_weight(t)};
	}
	unsigned pick = scan_target(picks, s_priority_turn, reply_only);
	if (reply_only && !pick) return false;
	s_regular_hops = 0;
	if (!reply_only) s_priority_turn++;
	if (!pick || pick > SCAN_TRACKS) return false;
	uint32_t key = picks[pick - 1].key;
	if (!map) {
		vfo_retune(key);
		return true;
	}
	/* A slot may have been reprogrammed since it was heard. */
	Channel_t ch;
	return CHANNEL_Load((uint16_t)(key - 1), &ch) && ch.rx == s_tracks[pick - 1].freq
	    && channel_set((int)key - 1);
}
