/* Included by displays.c. The probe owns RX throughout. No changes to the VFO. */
#include "band.h"
#include "app/app.h"
#include "driver/bk4819.h"
#include "driver/system.h"

enum { MANUAL, SWEEP, CHECK, LISTEN, TAIL };
static uint8_t band_state, band_edit;
/* Snapshot the rolling trace. Paint one strip per tick so probing and key
 * polling can run between transfers. The history ring stays in place. */
static uint8_t trace[BINS], plot_head, stripes_left;
static uint32_t band_lo, band_hi, band_cursor, band_marks[8];
static uint32_t draft[2], place;
static uint16_t elapsed, consecutive;
static bool typing, invalid_range, multi;
static Sweep sweep;
static BandPlan plan;
static uint8_t current_band;
#include "ui/textentry.h"
enum { FROM = 1, TO, PICKER, RENAME, PROFILES_LIST, PROFILE_NAME, PROFILE_DELETE };

static SweepStats stats;
static SweepTiming timing;
static PlotCache plot;
static bool marks_changed;
static uint8_t shown_state, cursor_x;
static uint16_t shown_level;

SweepTiming BAND_Timing(void) { return timing; }
static uint32_t started_ms;

/* Read from the foreground monitor only. Include holds and real reception
 * in session time. The last sample remains available after leaving Spectrum. */
SweepStats BAND_Stats(void)
{
	if (band_state) stats.ms = gAppsUptimeMs - started_ms;
	return stats;
}

bool BAND_Active(void) { return band_state || band_edit; }

static void default_limits(void)
{
	if (BAND_Limits(&band_lo, &band_hi)) return;
	uint32_t min = center <= FREQ_GAP_LO ? FREQ_MIN : FREQ_GAP_HI;
	uint32_t max = center <= FREQ_GAP_LO ? FREQ_GAP_LO : FREQ_MAX;
	band_lo = center - min >= 100000u ? center - 100000u : min;
	band_hi = max - center >= 100000u ? center + 100000u : max;
}

static void release_band(void)
{
	(void)BAND_Stats();
	if (RADIO_ProbeListening()) RADIO_ProbeListen(0);
	BAND_Release();
	band_state = band_edit = stripes_left = 0;
}

static void spectrum_leave(void)
{
	if (band_edit == RENAME || band_edit == PROFILE_NAME) TEXT_End();
	release_band();
	RADIO_ProbeEnd();
}

static void begin_sweep(bool use_plan)
{
	release_band();
	reset_band();
	multi = use_plan;
	for (unsigned i = 0; i < BINS; i++) samples.band.next[i] = 0;
	for (unsigned i = 0; i < 8; i++) band_marks[i] = 0;
	sweep.next = sweep.budget = sweep.turn = sweep.index = 0;
	sweep.adaptive = plan.adaptive;
	bool located = false;
	for (unsigned i = 0; i < BANDS; i++) {
		Limits v = plan_limits(&plan, i);
		uint32_t step = multi && (plan.mask & (1u << i)) ? band_steps[plan.step[i]] : 0;
		sweep.ranges[i] = (SweepRange){v.lo, v.hi, step};
		if (step && !located && center >= v.lo && center <= v.hi) {
			sweep.index = i;
			located = true;
		}
	}
	if (!multi) sweep.ranges[0] = (SweepRange){band_lo, band_hi, band_steps[zoom]};
	while (sweep.index < BANDS && !sweep.ranges[sweep.index].step) sweep.index++;
	if (sweep.index == BANDS) return;
	current_band = sweep.index;
	band_lo = sweep.ranges[current_band].lo;
	band_hi = sweep.ranges[current_band].hi;
	if (multi) zoom = plan.step[current_band];
	stats = (SweepStats){0};
	timing = (SweepTiming){0};
	started_ms = gAppsUptimeMs;
	band_cursor = band_lo;
	band_state = SWEEP;
}

void BAND_StartScan(void) { begin_sweep(true); }

#include "picker.h"

/* The marker rail spans the entire current range. Use grid units unless
 * the range is wide enough that multiplication by 40 could overflow. */
static unsigned column(uint32_t f)
{
	uint32_t width = band_hi - band_lo;
	uint32_t offset = f - band_lo;
	if (width > 100000000u) { width >>= 1; offset >>= 1; }
	return (offset * 40u + width / 2u) / width;
}

static void remember(uint32_t f)
{
	unsigned i = 0;
	while (i < 7 && band_marks[i] != f) i++;
	for (; i; i--) band_marks[i] = band_marks[i-1];
	band_marks[0] = f;
	marks_changed = true;
}

/* Update the moving display about three times a second. Show receive
 * and hold transitions immediately, regardless of the frame interval. */
static void scan_draw(bool full)
{
	char b[12];
	bool clear = full || redraw;
	uint8_t state = band_state == CHECK ? SWEEP : band_state;
	bool changed = clear || state != shown_state;
	bool moving = !frozen && state == SWEEP;
	bool sample = changed || (moving && !stripes_left && gAppsUptimeMs - last >= 300u);

	if (clear) {
		frame(multi ? plan_name(&plan, current_band) : "RANGE", "2 STOP      3 BANDS");
		UI_PrintString("MHZ", 68, 16, COLOR_DIM, COLOR_BG, 1);
		uint8_t x = UI_PrintString(step_labels[zoom], 5, 104, COLOR_DIM, COLOR_BG, 1);
		UI_PrintString(" KHZ", x, 104, COLOR_DIM, COLOR_BG, 1);
		for (unsigned y = 0; y < ROWS; y++)
			for (unsigned i = 0; i < sizeof plot.history[y]; i++) plot.history[y][i] = 255;
		plot.valid = 0;
		stripes_left = 0;
	}
	if (changed) {
		UI_PrintPadded(state == LISTEN ? "RX" : state == TAIL ? "WAIT" : frozen ? "HOLD" : "SCAN",
		               96, 16, state == LISTEN ? COLOR_RX : INK, COLOR_BG, 4);
		shown_state = state;
	}
	if (clear || marks_changed) {
		if (!clear) ST7735S_FillRect(2, 64, 123, 3, COLOR_BG);
		for (unsigned i = 0; i < 8 && band_marks[i]; i++)
			if (band_marks[i] >= band_lo && band_marks[i] <= band_hi)
				ST7735S_FillRect(2 + 3 * column(band_marks[i]), 64, 3, 3, COLOR_WARN);
		marks_changed = false;
	}
	if (sample || (state == LISTEN && gAppsUptimeMs - last >= 120u)) {
		if (clear || shown_level != latest / 2u) dbm(latest, 78, 104);
		shown_level = latest / 2u;
		last = gAppsUptimeMs;
	}
	if (sample) {
		UI_PrintPadded(UI_FormatFreq(b, band_cursor), 5, 16, COLOR_TEXT, COLOR_BG, 10);
		uint8_t x = 2 + 3 * column(band_cursor);
		if (!clear && x != cursor_x) ST7735S_FillRect(cursor_x, 99, 3, 3, COLOR_BG);
		if (clear || x != cursor_x) ST7735S_FillRect(x, 99, 3, 3, INK);
		cursor_x = x;
		/* A receive transition can interrupt a partially painted trace. */
		if (stripes_left && stripes_left < 5) plot.valid = 0;
		for (unsigned i = 0; i < BINS; i++) trace[i] = samples.band.next[i];
		plot_head = head;
		stripes_left = 9;
	} else if (stripes_left) {
		waterfall(samples.band.row[0], plot_head, trace, 9 - stripes_left, &plot);
		stripes_left--;
	}
}

static void resume_band(void)
{
	RADIO_ProbeListen(0);
	BAND_Release();
	band_state = SWEEP;
}

/* Two short probes per tick at most. A level hit is checked muted first.
 * Keep the receiver parked briefly after a close for a possible reply. */
static void scan_step(void)
{
	unsigned tick = APP_TICK_MS;
	if (band_state == SWEEP) {
		if (frozen) return;
		for (unsigned i = 0; i < 2; i++) {
			uint32_t next = sweep_next(&sweep, band_marks);
			if (!next) return;
			uint32_t f = next & 0x0fffffffu;
			unsigned idx = next >> 28;
			bool revisit = sweep.adaptive && !sweep.budget;
			if (BAND_Blocked(f)) continue;
			uint16_t level = RADIO_ProbeRssi(f, 3200);
			bool hit = RADIO_ProbeCandidate(f, level);
			stats.probes++;
			if (revisit) stats.rechecks++;
			if (hit) stats.candidates++;
			/* A quiet priority probe must not jump the trace to a different band. */
			if (revisit && !hit) continue;
			if (idx != current_band) {
				current_band = idx;
				band_lo = sweep.ranges[idx].lo;
				band_hi = sweep.ranges[idx].hi;
				zoom = plan.step[idx];
				reset_band();
				for (unsigned j = 0; j < BINS; j++) samples.band.next[j] = 0;
				stripes_left = 0;
			}
			band_cursor = f;
			latest = level;
			/* A new rolling waterfall row every eight probes. Never mix
			 * separate frequency ranges in the same plot. */
			for (unsigned j = 1; j < BINS; j++) samples.band.next[j-1] = samples.band.next[j];
			samples.band.next[BINS-1] = clip(latest);
			if (++bin == 8) {
				bin = 0;
				head = (head + ROWS - 1) % ROWS;
				for (unsigned j = 0; j < BINS; j++) samples.band.row[head][j] = samples.band.next[j];
			}
			if (hit) {
				band_state = CHECK;
				elapsed = consecutive = 0;
				break;
			}
		}
		return;
	}
	bool open = BK4819_SquelchOpen();
	elapsed += tick;
	if (band_state == CHECK) {
		consecutive = open && elapsed >= 15u ? consecutive + tick : 0;
		if (consecutive < 30u) {
			if (elapsed >= 120u) band_state = SWEEP;
			return;
		}
	}
	if (band_state == CHECK || band_state == TAIL) {
		if (!open) {
			if (elapsed >= 500u) resume_band();
			return;
		}
		RADIO_ProbeUnmute(band_cursor);
		band_state = LISTEN;
		elapsed = 0;
	}
	latest = RADIO_ProbeLevel();
	if (BAND_Signal(band_cursor, open)) {
		if (BAND_Blocked(band_cursor)) {
			for (unsigned i = 0; i < 8; i++)
				if (band_marks[i] == band_cursor) {
					for (; i < 7; i++) band_marks[i] = band_marks[i+1];
					band_marks[7] = 0;
					marks_changed = true;
				}
		}
		resume_band();
	} else if (!open) {
		RADIO_ProbeListen(0);
		band_state = TAIL;
		elapsed = 0;
	} else if (elapsed >= 500u && band_marks[0] != band_cursor) {
		remember(band_cursor);
	}
}
