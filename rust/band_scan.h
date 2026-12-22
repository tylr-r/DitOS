/* Included by displays.c. The probe owns RX throughout. No changes to the VFO. */
#include "band.h"
#include "app/app.h"
#include "driver/bk4819.h"

enum { MANUAL, SWEEP, CHECK, LISTEN, TAIL };
static uint8_t band_state, band_edit;
/* Snapshot the rolling trace. Paint one strip per tick so probing and key
 * polling can run between transfers. The history ring stays in place. */
static uint8_t trace[BINS], plot_head, stripes_left;
static uint32_t band_lo, band_hi, band_cursor, band_marks[8];
static uint32_t draft[2], place;
static uint16_t elapsed, consecutive;
static bool typing, invalid_range;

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
	if (RADIO_ProbeListening()) RADIO_ProbeListen(0);
	BAND_Release();
	band_state = band_edit = stripes_left = 0;
}

static void spectrum_leave(void)
{
	release_band();
	RADIO_ProbeEnd();
}

void BAND_StartScan(void)
{
	release_band();
	reset_band();
	for (unsigned i = 0; i < BINS; i++) samples.band.next[i] = 0;
	for (unsigned i = 0; i < 8; i++) band_marks[i] = 0;
	band_cursor = band_lo;
	band_state = SWEEP;
	last = gAppsUptimeMs - 120u;
}

static void edit_key(KEY_Code_t k)
{
	uint32_t *v = &draft[band_edit - 1];
	int d = KEY_Digit(k);
	redraw = true;
	invalid_range = false;
	if (k == KEY_ACT_EXIT) {
		band_edit = 0;
		return;
	}
	if (k == KEY_ACT_UP || k == KEY_ACT_DOWN) {
		uint32_t f = sweep_frequency(*v, k == KEY_ACT_UP ? 21 : 19, steps[zoom]);
		if (f) *v = f;
		typing = false;
	} else if (d >= 0 || k == KEY_STAR) {
		if (!typing) { typing = true; *v = place = 0; }
		if (k == KEY_STAR) {
			if (!place) place = 100000u;
		} else if (!place) {
			if (*v < 100000000u) *v = *v * 10u + (unsigned)d * 100000u;
		} else if (place > 1u) {
			place /= 10u;
			*v += (unsigned)d * place;
		}
	} else if (k == KEY_ACT_MENU) {
		typing = false;
		if (!FREQ_OK(*v) || (band_edit == 2 && (draft[1] <= draft[0] ||
		    (draft[0] <= FREQ_GAP_LO && draft[1] >= FREQ_GAP_HI)))) {
			invalid_range = true;
		} else if (band_edit == 1) band_edit = 2;
		else {
			band_lo = draft[0];
			band_hi = draft[1];
			BAND_StartScan();
		}
	}
}

static void edit_draw(void)
{
	char b[12];
	frame("SCAN RANGE", band_edit == 1 ? "MENU NEXT" : "MENU START");
	for (unsigned i = 0; i < 2; i++) {
		uint16_t color = band_edit == i + 1 ? INK : COLOR_DIM;
		UI_PrintString(i ? "TO" : "FROM", 3, 25 + 25*i, color, COLOR_BG, 1);
		UI_PrintString(UI_FormatFreq(b, draft[i]), 41, 25 + 25*i, color, COLOR_BG, 1);
		UI_PrintString("MHZ", 102, 25 + 25*i, COLOR_DIM, COLOR_BG, 1);
	}
	UI_PrintString(invalid_range ? "CHECK LIMITS" : "* DECIMAL  UP/DN STEP", 1, 78,
	               invalid_range ? COLOR_WARN : COLOR_DIM, COLOR_BG, 1);
	UI_PrintString("EXIT CANCEL", 2, 96, COLOR_DIM, COLOR_BG, 1);
}

/* Top plot rolls with the last 41 probes. Waterfall rows and marks stay
 * registered to the whole range, one peak per column and one row per lap. */
static unsigned column(uint32_t f)
{
	uint32_t width = (band_hi - band_lo + 9u) / 10u;
	return ((f - band_lo) / 10u * 40u + width / 2u) / width;
}

static void remember(uint32_t f)
{
	unsigned i = 0;
	while (i < 7 && band_marks[i] != f) i++;
	for (; i; i--) band_marks[i] = band_marks[i-1];
	band_marks[0] = f;
}

static void scan_draw(bool full)
{
	char b[12];
	/* Do not repaint the entire waterfall while parked on one signal. */
	if (!full && !redraw && band_state == LISTEN && elapsed >= 750u) {
		dbm(latest, 78, 104);
		last = gAppsUptimeMs;
		return;
	}
	if (full || redraw)
		frame("BAND SCAN", "2 STOP 0 SKIP 1 CLR");
	UI_PrintPadded(UI_FormatFreq(b, band_cursor), 2, 16, COLOR_TEXT, COLOR_BG, 9);
	UI_PrintString("MHZ", 60, 16, COLOR_DIM, COLOR_BG, 1);
	UI_PrintPadded(band_state == LISTEN ? "RX" : band_state == TAIL ? "WAIT" : frozen ? "HOLD" : "SCAN",
	               96, 16, band_state == LISTEN ? COLOR_RX : INK, COLOR_BG, 4);
	for (unsigned i = 0; i < BINS; i++) trace[i] = samples.band.next[i];
	plot_head = head;
	stripes_left = 9;
	ST7735S_FillRect(2, 64, 123, 3, COLOR_BG);
	for (unsigned i = 0; i < 8 && band_marks[i]; i++)
		ST7735S_FillRect(2 + 3 * column(band_marks[i]), 64, 3, 3, COLOR_WARN);
	ST7735S_FillRect(2, 99, 123, 3, COLOR_BG);
	ST7735S_FillRect(2 + 3 * column(band_cursor), 99, 3, 3, INK);
	UI_PrintString(zoom == 0 ? "5 KHZ" : zoom == 1 ? "12.5 KHZ" : "25 KHZ", 2, 104, COLOR_DIM, COLOR_BG, 1);
	dbm(latest, 78, 104);
	last = gAppsUptimeMs;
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
			if (bin) {
				if (band_cursor == band_hi) {
					band_cursor = band_lo;
					head = (head + ROWS - 1) % ROWS;
					for (unsigned j = 0; j < BINS; j++) samples.band.row[head][j] = 0;
				} else {
					band_cursor += steps[zoom];
					if (band_cursor > band_hi) band_cursor = band_hi;
				}
			}
			bin = 1;
			latest = RADIO_ProbeRssi(band_cursor, 3200);
			for (unsigned j = 1; j < BINS; j++) samples.band.next[j-1] = samples.band.next[j];
			samples.band.next[BINS-1] = clip(latest);
			uint8_t *cell = &samples.band.row[head][column(band_cursor)];
			if (*cell < latest) *cell = clip(latest);
			if (!BAND_Blocked(band_cursor) && RADIO_ProbeCandidate(band_cursor, latest)) {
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
		last = gAppsUptimeMs - 120u;
	}
	latest = RADIO_ProbeLevel();
	if (BAND_Signal(band_cursor, open)) {
		if (BAND_Blocked(band_cursor)) {
			for (unsigned i = 0; i < 8; i++)
				if (band_marks[i] == band_cursor) {
					for (; i < 7; i++) band_marks[i] = band_marks[i+1];
					band_marks[7] = 0;
				}
		}
		resume_band();
	} else if (!open) {
		RADIO_ProbeListen(0);
		band_state = TAIL;
		elapsed = 0;
	} else if (elapsed >= 500u && band_marks[0] != band_cursor) {
		remember(band_cursor);
		last = gAppsUptimeMs - 120u;
	}
}
