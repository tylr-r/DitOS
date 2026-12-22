/* Single-channel C bridge to rust/home.rs. All LCD calls finish before return. */
#include "app/monitor.h"

void home_name(const char *, uint8_t len, uint16_t fg, uint16_t bg);
void home_frequency(uint32_t freq, uint32_t prev, uint16_t fg, uint16_t dim, uint16_t bg);
void home_flags(const char *, uint8_t len, uint8_t narrow, uint8_t power, uint8_t sq, uint16_t dim, uint16_t bg);
void home_details(uint32_t rx, uint32_t tx, const char *tone, uint8_t len, uint8_t dir, uint16_t dim, uint16_t bg);
void home_meter(uint8_t bars, uint16_t fg, uint16_t bg);

void home_cursor(uint32_t pos, uint32_t total, uint16_t fg, uint16_t dim, uint16_t bg);

static bool home_visible(const UiMain_t *v)
{
	return v->single && !v->entry[0];
}

static bool home_has_status(const UiMain_t *v)
{
	return v->fkey || v->dual_watch || v->lamp || v->warning || v->locked ||
	       v->timer || v->battery_text[0] || v->battery >= UI_CHARGING;
}

static void home_draw(const UiMain_t *v, bool full)
{
	const UiMain_t *old = &s_shown;
	const UiSide_t *s = &v->side[v->active], *o = &old->side[v->active];
	bool standard = COLOR_BG == THEME_DEFAULT_BG && COLOR_INFO == THEME_DEFAULT_INFO;
	uint16_t bg = standard ? RGB565(10,12,18) : COLOR_BG;
	uint16_t dim = standard ? RGB565(168,176,188) : COLOR_DIM;
	uint16_t ink = standard ? RGB565(249,247,244) : COLOR_TEXT;
	uint16_t accent = standard ? RGB565(255,152,79) : COLOR_INFO;
	bool status = home_has_status(v);
	full |= status != home_has_status(old);
	if (full)
		ST7735S_FillRect(0, 0, 128, 128, bg);

	/* Keep special indicators, battery text and charging in the shared status bar. */
	if (status)
		draw_status(v, full);
	else if (full || v->battery != old->battery || v->battery_hide != old->battery_hide ||
	         v->battery_low != old->battery_low) {
		ST7735S_FillRect(104, 5, 17, 9, bg);
		if (!v->battery_hide) {
			UI_DrawIcon(&ICON_STATUS_BATTERY, 104, 5, COLOR_DIM, bg);
			for (int i = 0; i < v->battery && i < 4; i++)
				ST7735S_FillRect(106 + i * 3, 7, 2, 5, v->battery_low ? COLOR_TX : COLOR_RX);
		}
	}

	bool label = full || differ(s->label, o->label) || s->wfm != o->wfm;
	if (label || s->state != o->state || s->rx_only != o->rx_only ||
	    v->scan != old->scan || v->scan_hold != old->scan_hold) {
		uint8_t y = status ? 17 : 7;
		ST7735S_FillRect(7, y, 95, 17, bg);
		const char *id = s->wfm ? "RADIO" : s->label[0] ? s->label : "VFO";
		UI_PrintString(id, 7, y, dim, bg, 1);
		const char *tag = s->state == UI_STATE_TX ? "TX" : s->state == UI_STATE_RX ? "RX" :
		                  v->scan ? (v->scan_hold ? "HOLD" : "SCAN") : s->rx_only ? "RX ONLY" : "";
		uint16_t color = s->state == UI_STATE_TX ? COLOR_TX : s->state == UI_STATE_RX ? COLOR_RX :
		                 v->scan && !v->scan_hold ? accent : ink;
		if (length(id) + length(tag) > 15)
			UI_PrintString(tag, 7, y + 9, color, bg, 1);
		else
			UI_PrintString(tag, length(id) <= 6 ? 54 : 103 - 6 * length(tag), y, color, bg, 1);
	}
	if (label || differ(s->big, o->big)) {
		const char *name = s->big[0] ? s->big : s->label[0] ? s->label : "VFO";
		unsigned n = length(name);
		ST7735S_FillRect(0, 35, 128, 14, bg);
		if (UFONT_Ready() && n * UFONT_Width() <= 114)
			UFONT_Print(name, (128 - n * UFONT_Width()) / 2, 35 + (14 - UFONT_Height()) / 2, accent, bg, n);
		else {
			home_name(name, n, accent, bg);
#if MON_ENABLE
			for (unsigned i = 0; i < n; i++)
				MON_Char(name[i], 7 + i * 9, 35, 1);
#endif
		}
	}

	bool layout = full || (s->freq >= 10000000u) != (o->freq >= 10000000u)
	                   || (s->freq >= 100000000u) != (o->freq >= 100000000u);
	if (layout || s->freq != o->freq) {
		if (layout)
			ST7735S_FillRect(0, 58, 128, 10, bg);
		home_frequency(s->freq, layout ? 0 : o->freq, ink, dim, bg);
#if MON_ENABLE
		char buf[12];
		UI_FormatFreq(buf, s->freq);
		for (int i = 0; buf[i]; i++)
			MON_Char(buf[i], 16 + i * 8, 58, 1);
#endif
	}
	if (full || s->state != o->state || (s->state == UI_STATE_RX && s->meter != o->meter) ||
	    v->scan != old->scan || v->scan_hold != old->scan_hold ||
	    v->scan_pos != old->scan_pos || v->scan_total != old->scan_total ||
	    v->home_from_khz != old->home_from_khz || v->home_to_khz != old->home_to_khz ||
	    (v->home_to_khz && s->freq != o->freq)) {
		uint32_t pos = v->scan_pos, total = v->scan_total, khz = s->freq / 100u;
		if (v->home_to_khz && khz >= v->home_from_khz && khz <= v->home_to_khz) {
			pos = khz - v->home_from_khz + 1;
			total = v->home_to_khz - v->home_from_khz + 1;
		}
		if (s->state == UI_STATE_RX && s->meter >= 0)
			home_meter(s->meter, COLOR_RX, bg);
		else if (v->scan && !v->scan_hold && s->state == UI_STATE_IDLE && pos && pos <= total)
			home_cursor(pos, total, accent, COLOR_FAINT, bg);
		else
			ST7735S_FillRect(7, 77, 114, 6, bg);
	}
	if (full || s->freq != o->freq || v->home_tx != old->home_tx ||
	    v->home_tones != old->home_tones || differ(s->tone, o->tone)) {
		ST7735S_FillRect(0, 86, 128, 18, bg);
		home_details(s->freq, v->home_tx, s->tone, length(s->tone), v->home_tones, dim, bg);
	}
	/* Alerts (including the exact TX refusal) temporarily own the bottom row. */
	if (full || s->am != o->am || s->wfm != o->wfm || differ(s->mode, o->mode) ||
	    s->narrow != o->narrow || s->high_power != o->high_power || s->rx_only != o->rx_only ||
	    s->squelch != o->squelch || v->mic != old->mic || v->bottom_color != old->bottom_color ||
	    differ(v->bottom, old->bottom)) {
		ST7735S_FillRect(0, 110, 128, 8, bg);
		if (v->bottom[0] || v->mic) {
			unsigned n = length(v->bottom);
			UI_PrintString(v->bottom, n > 19 ? (128 - 6 * n) / 2 : 7, 110, v->bottom_color, bg, 1);
			if (v->mic)
				draw_mic(v->mic - 1, mic_x(v->bottom), 110);
		} else if (s->wfm)
			UI_PrintString("BROADCAST FM", 7, 110, dim, bg, 1);
		else {
			const char *mode = s->mode[0] ? s->mode : s->am > 1 ? "USB" : s->am ? "AM" : "FM";
			home_flags(mode, length(mode), s->narrow, s->rx_only ? 0 : s->high_power ? 2 : 1,
			           s->squelch, dim, bg);
		}
	}
}
