/* Two built-in, read-only views in the local Rust build. The normal app lifecycle
 * releases the probe on exit, on PTT, and when a call takes the foreground. */
#include "app/apps.h"
#include "app/keys.h"
#include "ui/helper.h"
#include "ui/screen_main.h"
#include "ui/status.h"
#include "ui/theme.h"

extern uint32_t sweep_frequency(uint32_t center, uint8_t bin, uint32_t step);
extern void strength_graph(const uint8_t *samples);

#include "menu_style.h"
#include "plan.h"
#define INK menu_focus()
enum { BINS = 41, ROWS = 16, SAMPLES = 60 };
/* Layout shared with PlotCache in instruments.rs. */
typedef struct {
	uint8_t trace[BINS], history[ROWS][(BINS + 1) / 2], lo, hi, valid;
} PlotCache;
extern void waterfall(const uint8_t *rows, uint8_t newest, const uint8_t *trace, uint8_t stripe, PlotCache *cache);

static union {
	struct { uint8_t row[ROWS][BINS], next[BINS]; } band;
	uint8_t graph[SAMPLES];
} samples;
static uint32_t center, last;
static uint8_t bin, head, zoom;
static uint16_t latest, peak, pending_center;
static bool frozen, redraw;
static uint8_t manual_zoom;
static const char *const spans[] = {"200K", "500K", "1MHZ"};

static uint8_t clip(uint16_t raw) { return raw > 255 ? 255 : (uint8_t)raw; }

static void dbm(uint16_t raw, uint8_t x, uint8_t y)
{
	char b[12];
	if (!raw) {
		UI_PrintPadded("--- DBM", x, y, COLOR_DIM, COLOR_BG, 8);
		return;
	}
	char *p = APPS_PutInt(b, (int)(raw / 2) - 160);
	*p++ = ' '; *p++ = 'D'; *p++ = 'B'; *p++ = 'M'; *p = 0;
	UI_PrintPadded(b, x, y, INK, COLOR_BG, 8);
}

static void frame(const char *name, const char *legend)
{
	ST7735S_FillRect(0, 0, 128, 128, COLOR_BG);
	UI_TitleBar(name, frozen ? "HOLD" : 0);
	ST7735S_FillRect(0, 113, 128, 1, COLOR_FAINT);
	UI_PrintString(legend, 7, 116, COLOR_DIM, COLOR_BG, 1);
	redraw = false;
}

static void reset_band(void)
{
	for (unsigned r = 0; r < ROWS; r++)
		for (unsigned i = 0; i < BINS; i++)
			samples.band.row[r][i] = 0;
	bin = head = 0;
	latest = 0;
	redraw = true;
	frozen = false;
}

#include "band_scan.h"

static void spectrum_enter(void)
{
	center = gVfo.freq;
	manual_zoom = zoom = 1;
	plan_load(&plan);
	multi = false;
	band_edit = band_state = 0;
	default_limits();
	reset_band();
	RADIO_ProbeBegin();
}

static AppsResult_t spectrum_key(KEY_Code_t k)
{
	if (band_edit) { edit_key(k); return APPS_STAY; }
	if (k == KEY_ACT_EXIT) return APPS_EXIT;
	if (k == KEY_3) { pick_bands(); return APPS_STAY; }
	if (k == KEY_2) {
		if (band_state) { release_band(); zoom = manual_zoom; default_limits(); reset_band(); multi = false; }
		else BAND_StartScan();
		return APPS_STAY;
	}
	if (band_state) {
		if (k == KEY_ACT_MENU) { frozen = !frozen; redraw = true; }
		if (k == KEY_0 && band_state >= LISTEN) { BAND_Skip(band_cursor); resume_band(); }
		if (k == KEY_1) BAND_Restore();
		return APPS_STAY;
	}
	if (k == KEY_4) { edit_limits(false); return APPS_STAY; }
	if (k == KEY_ACT_MENU) {
		frozen = !frozen;
		redraw = true;
	} else if (k == KEY_ACT_UP || k == KEY_ACT_DOWN) {
		uint32_t f = sweep_frequency(center, k == KEY_ACT_UP ? 21 : 19, band_steps[zoom]);
		if (f) { center = f; reset_band(); }
	} else if (k == KEY_0) {
		center = gVfo.freq;
		reset_band();
	} else if (k == KEY_1) {
		manual_zoom = zoom = (zoom + 1) % 3;
		reset_band();
	}
	return APPS_STAY;
}

static AppsResult_t spectrum_tick(bool full)
{
	char b[12];
	if (band_edit) {
		if (full || redraw) edit_draw();
		return APPS_STAY;
	}
	if (band_state) {
		if (timing.ticks && APP_TICK_MS > timing.max_tick_ms) timing.max_tick_ms = APP_TICK_MS;
		timing.ticks++;
		uint32_t start = SYSTEM_Ms();
		if (RADIO_Probing()) scan_step();
		uint32_t draw = SYSTEM_Ms();
		scan_draw(full);
		timing.scan_ms += draw - start;
		timing.draw_ms += SYSTEM_Ms() - draw;
		return APPS_STAY;
	}
	if (full || redraw) {
		frame("SPECTRUM", "1SPAN 2SCAN 3BANDS");
		UI_PrintString(UI_FormatFreq(b, center), 2, 16, COLOR_TEXT, COLOR_BG, 1);
		UI_PrintString("MHZ", 60, 16, COLOR_DIM, COLOR_BG, 1);
		UI_PrintString(spans[zoom], 98, 16, COLOR_INFO, COLOR_BG, 1);
		UI_PrintString("CENTER", 2, 103, COLOR_DIM, COLOR_BG, 1);
		waterfall(samples.band.row[0], head, 0, 0, 0);
		dbm(latest, 78, 103);
	}
	if (frozen || !RADIO_Probing()) return APPS_STAY;
	/* At most two receiver settles per tick. Commit only complete rows. */
	for (unsigned i = 0; i < 2; i++) {
		uint32_t f = sweep_frequency(center, bin, band_steps[zoom]);
		uint16_t r = f ? RADIO_ProbeRssi(f, 3200) : 0;
		if (bin == 20) pending_center = r;
		samples.band.next[bin++] = clip(r);
		if (bin == BINS) {
			latest = pending_center;
			head = (head + ROWS - 1) % ROWS;
			for (unsigned j = 0; j < BINS; j++)
				samples.band.row[head][j] = samples.band.next[j];
			bin = 0;
			waterfall(samples.band.row[0], head, 0, 0, 0);
			dbm(latest, 78, 103);
			break;
		}
	}
	return APPS_STAY;
}

static void graph_enter(void)
{
	peak = 0;
	for (unsigned i = 0; i < SAMPLES; i++) samples.graph[i] = 0;
	last = gAppsUptimeMs - 200;
	frozen = false;
	redraw = true;
}

static AppsResult_t graph_key(KEY_Code_t k)
{
	if (k == KEY_ACT_EXIT) return APPS_EXIT;
	if (k == KEY_ACT_MENU) { frozen = !frozen; redraw = true; }
	if (k == KEY_0) graph_enter();
	return APPS_STAY;
}

static AppsResult_t graph_tick(bool full)
{
	char b[12];
	bool update = !frozen && gAppsUptimeMs - last >= 200;
	if (!full && !redraw && !update) return APPS_STAY;
	if (full || redraw) {
		frame("SIGNAL", frozen ? "MENU RUN    0 RESET" : "MENU HOLD   0 RESET");
		UI_PrintString(UI_FormatFreq(b, gVfo.freq), 4, 16, COLOR_TEXT, COLOR_BG, 1);
		UI_PrintString("MHZ", 62, 16, COLOR_DIM, COLOR_BG, 1);
		UI_PrintString("NOW", 4, 29, COLOR_DIM, COLOR_BG, 1);
		UI_PrintString("PEAK", 70, 29, COLOR_DIM, COLOR_BG, 1);
		UI_PrintString("60 SAMPLES       NOW", 4, 101, COLOR_DIM, COLOR_BG, 1);
	}
	if (update) {
		last = gAppsUptimeMs;
		latest = RADIO_Rssi();
		for (unsigned i = 1; i < SAMPLES; i++) samples.graph[i-1] = samples.graph[i];
		samples.graph[SAMPLES-1] = clip(latest);
		if (latest > peak) peak = latest;
	}
	dbm(latest, 4, 38);
	dbm(peak, 70, 38);
	strength_graph(samples.graph);
	return APPS_STAY;
}

static void graph_leave(void) {}
const AppDef_t LOCAL_BAND = { "SPECTRUM", spectrum_enter, spectrum_key, spectrum_tick, spectrum_leave, false, false,
	"UP/DN PAN  0 CENTER\n1 SPAN STEP\n2 START STOP SCAN\n3 FROM AND TO MHZ\nMENU HOLD OR RESUME\nSCAN 0 SKIP 1 CLEAR\nEXIT RETURN", 0 };
const AppDef_t LOCAL_GRAPH = { "SIGNAL", graph_enter, graph_key, graph_tick, graph_leave, false, false,
	"LAST 60 SAMPLES\nMENU HOLD OR RESUME\n0 RESET PEAK AND PLOT\nEXIT RETURN", 0 };
