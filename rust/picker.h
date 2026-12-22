/* Included by band_scan.h. Plan edits stay in RAM until Exit. The one-off
 * range (4 in manual Spectrum) never changes the saved band selection. */
static TextEntry_t editor;
static char new_name[9];
static const char *problem;
static uint8_t choice;
static bool custom_edit;
#include "profiles.h"

static void pick_bands(void)
{
	release_band();
	frozen = false;
	band_edit = PICKER;
	problem = 0;
	redraw = true;
}

static void edit_limits(bool custom)
{
	custom_edit = custom;
	band_edit = FROM;
	Limits v = custom ? plan_limits(&plan, choice) : (Limits){band_lo, band_hi};
	draft[0] = v.lo;
	draft[1] = v.hi;
	typing = invalid_range = false;
	redraw = true;
}

static void picker_key(KEY_Code_t k)
{
	redraw = true;
	problem = 0;
	if (k == KEY_ACT_UP) choice = (choice + BANDS - 1) % BANDS;
	if (k == KEY_ACT_DOWN) choice = (choice + 1) % BANDS;
	if (k == KEY_ACT_MENU) plan.mask ^= 1u << choice;
	if (k == KEY_1) plan.step[choice] = (plan.step[choice] + 1u) % BAND_STEPS;
	if (k == KEY_2) plan.adaptive ^= 1u;
	if (k == KEY_4) band_edit = PROFILES_LIST;
	if (k == KEY_3 && choice >= PRESETS) edit_limits(true);
	if (k == KEY_ACT_EXIT) {
		if (!plan.mask) { problem = "SELECT A BAND"; return; }
		if (!plan_save(&plan)) { problem = "SAVE FAILED"; return; }
		BAND_StartScan();
	}
	if (k == KEY_STAR) {
		plan_load(&plan);
		BAND_StartScan();
	}
}

static void edit_key(KEY_Code_t k)
{
	if (band_edit >= PROFILES_LIST) { profile_key(k); return; }
	if (band_edit == PICKER) { picker_key(k); return; }
	redraw = true;
	if (band_edit == RENAME) {
		TextResult_t r = TEXT_Key(&editor, k, gAppsUptimeMs);
		if (r == TEXT_EDITING) return;
		if (r == TEXT_DONE) {
			unsigned n = choice - PRESETS;
			const char *s = new_name;
			while (*s == ' ') s++;
			for (unsigned i = 0; i < 9; i++)
				plan.name[n][i] = *s ? *s++ : 0;
			if (!plan.name[n][0]) {
				plan.name[n][0] = 'C';
				plan.name[n][1] = '1' + n;
			}
			plan.custom[n] = (Limits){draft[0], draft[1]};
			plan.mask |= 1u << choice;
		}
		band_edit = PICKER;
		return;
	}
	uint32_t *v = &draft[band_edit - 1];
	int d = KEY_Digit(k);
	invalid_range = false;
	if (k == KEY_ACT_EXIT) {
		band_edit = custom_edit ? PICKER : 0;
		return;
	}
	if (k == KEY_ACT_UP || k == KEY_ACT_DOWN) {
		unsigned step = custom_edit ? plan.step[choice] : zoom;
		uint32_t f = sweep_frequency(*v, k == KEY_ACT_UP ? 21 : 19, band_steps[step]);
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
		if (!FREQ_OK(*v) || (band_edit == TO && (draft[1] <= draft[0] ||
		    (draft[0] <= FREQ_GAP_LO && draft[1] >= FREQ_GAP_HI)))) {
			invalid_range = true;
		} else if (band_edit == FROM) band_edit = TO;
		else if (custom_edit) {
			band_edit = RENAME;
			for (unsigned i = 0; i < 9; i++) new_name[i] = plan.name[choice - PRESETS][i];
			TEXT_Start(&editor, new_name, 8, TEXT_NAME);
		} else {
			band_lo = draft[0];
			band_hi = draft[1];
			begin_sweep(false);
		}
	}
}

static void picker_draw(void)
{
	UI_TitleBar("SCAN BANDS", 0);
	ST7735S_FillRect(0, UI_BAR_H, 128, 128 - UI_BAR_H, COLOR_BG);
	for (unsigned i = 0; i < BANDS; i++) {
		bool sel = i == choice, on = plan.mask & (1u << i);
		uint16_t bg = sel ? INK : COLOR_BG, fg = sel ? menu_ink() : on ? COLOR_TEXT : COLOR_DIM;
		unsigned y = 15 + 10*i;
		if (sel) ST7735S_FillRect(3, y-1, 122, 10, bg);
		ST7735S_FillRect(6, y+1, 6, 6, sel ? menu_ink() : on ? INK : COLOR_DIM);
		if (!on) ST7735S_FillRect(7, y+2, 4, 4, bg);
		else {
			ST7735S_FillRect(7, y+4, 1, 1, bg);
			ST7735S_FillRect(8, y+5, 1, 1, bg);
			ST7735S_FillRect(9, y+4, 1, 1, bg);
			ST7735S_FillRect(10, y+3, 1, 1, bg);
		}
		UI_PrintString(plan_name(&plan,i), 17, y, fg, bg, 1);
		if (i < PRESETS) {
			char range[12];
			Limits v = plan_limits(&plan, i);
			char *t = APPS_PutInt(range, v.lo / 100000u);
			*t++ = '-';
			*APPS_PutInt(t, v.hi / 100000u) = 0;
			UI_PrintString(range, 78, y, sel ? fg : COLOR_DIM, bg, 1);
		} else {
			if (sel) UI_PrintString("3 EDIT", 78, y, fg, bg, 1);
			else {
				uint8_t x = UI_PrintString(step_labels[plan.step[i]], 78, y, COLOR_DIM, bg, 1);
				UI_PrintString("K", x, y, COLOR_DIM, bg, 1);
			}
		}
	}
	ST7735S_FillRect(5, 96, 118, 1, COLOR_FAINT);
	UI_PrintString("1", 6, 101, COLOR_DIM, COLOR_BG, 1);
	uint8_t x = UI_PrintString(step_labels[plan.step[choice]], 16, 101, INK, COLOR_BG, 1);
	UI_PrintString("K", x, 101, INK, COLOR_BG, 1);
	UI_PrintString("2", 61, 101, COLOR_DIM, COLOR_BG, 1);
	UI_PrintString(plan.adaptive ? "ADAPTIVE" : "FULL", 72, 101, INK, COLOR_BG, 1);
	UI_PrintString(problem ? problem : "4 PROFILES", 6, 113, problem ? COLOR_WARN : COLOR_DIM, COLOR_BG, 1);
	if (!problem) UI_PrintString("EXIT GO", 78, 113, COLOR_DIM, COLOR_BG, 1);
	redraw = false;
}

static void edit_draw(void)
{
	if (band_edit >= PROFILES_LIST) { profile_draw(); return; }
	if (band_edit == PICKER) { picker_draw(); return; }
	char b[16];
	bool name = band_edit == RENAME;
	frame(custom_edit ? "CUSTOM BAND" : "SCAN RANGE",
	      name ? "* DEL   # ABC/123" : "* DECIMAL   UP/DN");
	for (unsigned i = 0; i < 2; i++) {
		uint16_t color = band_edit == i + 1 ? INK : COLOR_TEXT;
		UI_PrintString(i ? "TO" : "FROM", 6, 24 + 22*i, COLOR_DIM, COLOR_BG, 1);
		UI_PrintString(UI_FormatFreq(b, draft[i]), 44, 24 + 22*i, color, COLOR_BG, 1);
	}
	if (custom_edit) {
		if (name) TEXT_Line(&editor,b,9);
		UI_PrintString("NAME", 6, 68, COLOR_DIM, COLOR_BG, 1);
		UI_PrintString(name ? b : plan_name(&plan, choice), 44, 68, name ? INK : COLOR_TEXT, COLOR_BG, 1);
	}
	UI_PrintString(invalid_range ? "CHECK LIMITS" : name ? TEXT_ModeName(&editor) : "MHZ",
	               6, 92, invalid_range ? COLOR_WARN : COLOR_DIM, COLOR_BG, 1);
}
