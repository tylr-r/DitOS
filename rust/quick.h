/* The original numbered settings tree remains accessible under All settings. */
extern const AppDef_t LOCAL_BAND, LOCAL_GRAPH;
static uint8_t s_quick;
enum { Q_HISTORY = 1, Q_SCAN, Q_BAND, Q_GRAPH, Q_SQL, Q_SETTINGS };

static void quick_draw(void)
{
	static const char *const names[] = {"ACTIVITY", "SMART SCAN", "SPECTRUM", "SIGNAL GRAPH", "SQUELCH", "ALL SETTINGS"};
	static const char *const notes[] = {"RECENT CALLS", "RECENT + ALL", "BAND + WATERFALL", "SIGNAL OVER TIME", "NOISE THRESHOLD", "FULL RADIO MENU"};
	UiMenu_t m = {.title = "QUICK MENU", .count = Q_SETTINGS, .sel = s_quick - 1, .cursor = -1};
	for (unsigned i = 0; i < Q_SETTINGS; i++) {
		m.name[i] = names[i];
		m.num[i] = (uint8_t)(i + 1);
	}
	m.value = notes[m.sel];
	m.note = "MENU OK   EXIT BACK";
	UI_MenuDraw(&m, s_redraw);
}
