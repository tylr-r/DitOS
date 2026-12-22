#include "menu_style.h"
extern const AppDef_t LOCAL_BAND, LOCAL_GRAPH;
static uint8_t s_quick;
enum { Q_HISTORY = 1, Q_SCAN, Q_BAND, Q_GRAPH, Q_SQL, Q_SETTINGS, Q_CHANNELS, Q_DETAILS };

static void quick_draw(uint8_t sql)
{
	static const char *const names[] = {"ACTIVITY", "SMART SCAN", "SPECTRUM", "SIGNAL GRAPH", "SQUELCH", "ALL SETTINGS"};
	static uint8_t previous;
	if (s_redraw) {
		UI_TitleBar("QUICK MENU", 0);
		ST7735S_FillRect(0, UI_BAR_H, 128, 128 - UI_BAR_H, COLOR_BG);
	}
	for (int i = 1; i <= Q_SETTINGS; i++) {
		bool selected = i == s_quick;
		if (!s_redraw && !selected && i != previous)
			continue;
		uint8_t y = 21 + (i - 1) * 18;
		uint16_t bg = selected ? menu_focus() : COLOR_BG;
		uint16_t ink = selected ? menu_ink() : COLOR_TEXT;
		char n[4];
		ST7735S_FillRect(4, y - 4, 120, 16, bg);
		UI_PrintString(UI_FormatDec(n, i, 2), 8, y, selected ? ink : COLOR_DIM, bg, 1);
		UI_PrintString(names[i - 1], 26, y, ink, bg, 1);
		if (i == Q_SQL)
			UI_PrintString(UI_FormatDec(n, sql, 1), 114, y, selected ? ink : COLOR_INFO, bg, 1);
	}
	previous = s_quick;
}
