/* Part of the Spectrum picker. Save copies the current draft into a slot.
 * Load replaces only the draft. Exit in the band list activates it. */
static uint8_t slot = 1;

static void profile_key(KEY_Code_t k)
{
	Profile p;
	redraw = true;
	problem = 0;
	if (band_edit == PROFILE_NAME) {
		TextResult_t result = TEXT_Key(&editor, k, gAppsUptimeMs);
		if (result == TEXT_EDITING) return;
		if (result == TEXT_DONE) {
			const char *s = new_name;
			while (*s == ' ') s++;
			if (!*s) {
				problem = "ENTER NAME";
				TEXT_Start(&editor, new_name, 8, TEXT_NAME);
				return;
			}
			for (unsigned i = 0; i < sizeof p.name; i++) p.name[i] = *s ? *s++ : 0;
			for (unsigned i = 8; i && (!p.name[i-1] || p.name[i-1] == ' '); i--) p.name[i-1] = 0;
			p.plan = plan;
			if (!profile_save(slot, &p)) problem = "SAVE FAILED";
		}
		band_edit = PROFILES_LIST;
		return;
	}
	if (band_edit == PROFILE_DELETE) {
		if (k == KEY_ACT_MENU || k == KEY_ACT_EXIT) {
			if (k == KEY_ACT_MENU && !profile_save(slot, 0)) problem = "DELETE FAILED";
			band_edit = PROFILES_LIST;
		}
		return;
	}
	if (k == KEY_ACT_EXIT) band_edit = PICKER;
	if (k == KEY_ACT_UP) slot = slot == 1 ? PROFILES : slot - 1;
	if (k == KEY_ACT_DOWN) slot = slot == PROFILES ? 1 : slot + 1;
	if (k != KEY_ACT_MENU && k != KEY_1 && k != KEY_0) return;
	bool used = profile_load(slot, &p);
	if (k == KEY_0) {
		if (used) band_edit = PROFILE_DELETE;
	} else if (k == KEY_ACT_MENU && used) {
		plan = p.plan;
		band_edit = PICKER;
	} else if (!plan.mask) {
		problem = "SELECT A BAND";
	} else {
		for (unsigned i = 0; i < sizeof new_name; i++) new_name[i] = used ? p.name[i] : 0;
		TEXT_Start(&editor, new_name, 8, TEXT_NAME);
		band_edit = PROFILE_NAME;
	}
}

static void profile_draw(void)
{
	Profile p;
	bool used = false;
	redraw = false;
	if (band_edit == PROFILE_NAME || band_edit == PROFILE_DELETE) {
		bool remove = band_edit == PROFILE_DELETE;
		used = profile_load(slot, &p);
		frame(remove ? "DELETE" : used ? "REPLACE" : "SAVE COPY",
		      remove ? "MENU DELETE" : "MENU SAVE");
		char label[] = "SLOT 1";
		label[5] = '0' + slot;
		UI_PrintString(label, 7, 24, COLOR_DIM, COLOR_BG, 1);
		if (used) UI_PrintString(p.name, 60, 24, COLOR_TEXT, COLOR_BG, 1);
		if (remove) UI_PrintString("DELETE PROFILE?", 7, 55, COLOR_WARN, COLOR_BG, 1);
		else {
			char line[10];
			TEXT_Line(&editor, line, 9);
			UI_PrintString(line, 7, 50, INK, COLOR_BG, 1);
			UI_PrintString(TEXT_ModeName(&editor), 94, 50, COLOR_DIM, COLOR_BG, 1);
			UI_PrintString(problem ? problem : "* DEL  # ABC/123", 7, 88,
			               problem ? COLOR_WARN : COLOR_DIM, COLOR_BG, 1);
		}
		return;
	}
	UI_TitleBar("PROFILES", 0);
	ST7735S_FillRect(0, UI_BAR_H, 128, 128 - UI_BAR_H, COLOR_BG);
	for (unsigned i = 1; i <= PROFILES; i++) {
		bool selected = i == slot, filled = profile_load(i, &p);
		unsigned y = 17 + (i-1) * 12;
		uint16_t bg = selected ? INK : COLOR_BG;
		uint16_t dim = selected ? menu_ink() : COLOR_DIM;
		if (selected) {
			used = filled;
			ST7735S_FillRect(3, y-1, 122, 10, bg);
		}
		char n[] = "01";
		n[1] = '0' + i;
		UI_PrintString(n, 6, y, dim, bg, 1);
		UI_PrintString(filled ? p.name : "EMPTY", 26, y, filled && !selected ? COLOR_TEXT : dim, bg, 1);
		if (filled) UI_PrintString(p.plan.adaptive ? "ADAPT" : "FULL", 90, y, dim, bg, 1);
	}
	ST7735S_FillRect(5, 91, 118, 1, COLOR_FAINT);
	UI_PrintString(problem ? problem : used ? "MENU LOAD" : "MENU SAVE COPY",
	               6, 98, problem ? COLOR_WARN : INK, COLOR_BG, 1);
	if (used) UI_PrintString("1 REPLACE  0 DELETE", 6, 113, COLOR_DIM, COLOR_BG, 1);
}
