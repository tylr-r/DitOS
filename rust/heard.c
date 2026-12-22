/* Keep the firmware's enums, globals and AppDef_t on the C side of the ABI. */
#include "app/app.h"
#include "app/apps.h"
#include "app/keys.h"
#include "ui/helper.h"
#include "ui/status.h"
#include "ui/theme.h"
#include "menu_style.h"

_Static_assert(HEARD_MAX == 7 && LCD_WIDTH == 128 && LCD_HEIGHT == 128, "check the Rust layout");
extern void heard_draw(bool full, uint8_t selected, uint32_t now);
static uint8_t selected;
static uint16_t elapsed;

bool heard_read(uint8_t index, uint32_t *freq, uint32_t *end, uint32_t *len, int16_t *channel, uint8_t *side)
{
	Reception_t h;
	if (!APP_Heard(index, &h))
		return false;
	*freq = h.freq;
	*end = h.end;
	*len = h.len_ms;
	*channel = h.ch;
	*side = h.side;
	return true;
}

void heard_frame(const char *title, const char *columns, const char *keys)
{
	ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
	UI_TitleBar(title, "");
	UI_PrintString(columns, 1, 15, COLOR_DIM, COLOR_BG, 1);
	ST7735S_FillRect(0, 113, LCD_WIDTH, 1, COLOR_FAINT);
	UI_PrintString(keys, 7, 116, COLOR_DIM, COLOR_BG, 1);
}

void heard_print(uint8_t y, const char *text, bool highlight)
{
	uint16_t bg = highlight ? menu_focus() : COLOR_BG;
	ST7735S_FillRect(1, y - 2, 126, 2, bg);
	UI_PrintString(text, 1, y, highlight ? menu_ink() : COLOR_TEXT, bg, 1);
	ST7735S_FillRect(1, y + 8, 126, 1, bg);
}

static void enter(void)
{
	selected = 0;
	elapsed = 0;
}

static void leave(void) {}

static AppsResult_t key(KEY_Code_t k)
{
	Reception_t h;
	if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (k == KEY_ACT_DOWN && APP_Heard(selected + 1, &h))
		selected++;
	if (k == KEY_ACT_UP && selected)
		selected--;
	if (k == KEY_0) {
		APP_HeardClear();
		selected = 0;
	}
	if (k == KEY_ACT_MENU && APP_Heard(selected, &h)) {
		if (h.ch >= 0) {
			gAppsChannel = h.ch;
			return APPS_CHANNEL;
		}
		gAppsTune = h.freq;
		return APPS_TUNE;
	}
	heard_draw(false, selected, gAppsUptimeMs);
	return APPS_STAY;
}

static AppsResult_t tick(bool full)
{
	elapsed += APP_TICK_MS;
	if (full || elapsed >= 1000) {
		elapsed = 0;
		heard_draw(full, selected, gAppsUptimeMs);
	}
	return APPS_STAY;
}

const AppDef_t APP_HEARD = { "HEARD", enter, key, tick, leave, false, false,
	"RECENT RECEPTIONS\nLEN     DURATION\nAGO     TIME SINCE\nUP/DN   CHOOSE\nMENU    TUNE\n0       CLEAR\nEXIT    LEAVE", 0 };
