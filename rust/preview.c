/* Use upstream's LCD, radio doubles and screen tests, then check our extra states. */
#define main upstream_preview
#include "../tests/ui_preview.c"
#undef main

static bool s_redraw;
#include "quick.h"

static void check_quick(const char *dir)
{
	char path[512];

	for (s_quick = 1; s_quick <= Q_SETTINGS; s_quick++) {
		s_redraw = s_quick == 1;
		quick_draw(4);
		if (s_quick == 1) {
			snprintf(path, sizeof path, "%s/quick.ppm", dir);
			dump(path);
		}
		for (int y = 13; y < LCD_HEIGHT; y++) {
			for (int x = 0; x < LCD_WIDTH; x++) {
				if (x >= 4 && x < 124 && y < 124)
					continue;
				/* Full-width background fills and the horizontal divider are intentional. */
				if (y == 98 || fb[y][x] == COLOR_BG || fb[y][x] == COLOR_ACCENT)
					continue;
				printf("quick menu %u touches edge at %d,%d\n", s_quick, x, y);
				bad++;
				return;
			}
		}
	}
}

static void check_frame(const char *dir, const char *sample, UiMain_t *v)
{
	static uint16_t incremental[LCD_HEIGHT][LCD_WIDTH];
	UI_MainDraw(v, false);
	memcpy(incremental, fb, sizeof fb);
	UI_MainDraw(v, true);
	if (memcmp(incremental, fb, sizeof fb)) {
		printf("stale pixels in %s\n", sample);
		bad++;
	}
	drawn = 0;
	UI_MainDraw(v, false);
	if (drawn) {
		printf("unchanged %s redrew %u pixels\n", sample, drawn);
		bad++;
	}
	char path[512];
	snprintf(path, sizeof path, "%s/%s.ppm", dir, sample);
	dump(path);
}

static void check_ditos(const char *dir)
{
	UiMain_t v = { .single = true, .battery = 3, .home_tx = 46770000, .home_tones = 2 };
	UiSide_t *s = &v.side[0];
	s->freq = 46270000;
	strcpy(s->label, "CH021");
	strcpy(s->big, "GMRS 700/21R");
	s->squelch = 4;
	s->high_power = true;
	strcpy(s->tone, "D036N");
	s->tone_kind = UI_TONE_DCS;
	check_frame(dir, "home_approved", &v);
	strcpy(v.bottom, "NO TX: NOT HAM BAND");
	v.bottom_color = COLOR_TX;
	check_frame(dir, "home_blocked", &v);
	v.bottom[0] = 0;
	v.locked = true;
	check_frame(dir, "home_locked", &v);
	v.locked = false;
	check_frame(dir, "home_restored", &v);
	v.scan = true;
	v.scan_pos = 21;
	v.scan_total = 40;
	check_frame(dir, "smart_search", &v);
	s->state = UI_STATE_RX;
	s->meter = 5;
	v.scan_hold = true;
	check_frame(dir, "smart_rx", &v);
	s->state = UI_STATE_IDLE;
	check_frame(dir, "smart_hold", &v);
	v.scan_hold = false;
	v.scan_pos = 22;
	s->freq = 46272500;
	v.home_tx = 46772500;
	v.home_tones = 0;
	s->tone_kind = UI_TONE_NONE;
	s->tone[0] = 0;
	strcpy(s->label, "CH022");
	strcpy(s->big, "GMRS 725/22R");
	check_frame(dir, "smart_next", &v);
	/* Switching to a manual sweep must also move the cursor when only the frequency changes. */
	s->label[0] = s->big[0] = 0;
	v.scan_pos = v.scan_total = 0;
	v.home_tx = 0;
	v.home_from_khz = 144000;
	v.home_to_khz = 148000;
	s->freq = 14400000;
	check_frame(dir, "smart_vfo_start", &v);
	if (fb[77][7] != RGB565(255,152,79)) bad++;
	s->freq = 14600000;
	check_frame(dir, "smart_vfo_middle", &v);
	if (fb[77][61] != RGB565(255,152,79) || fb[77][7] == RGB565(255,152,79)) bad++;
	v.home_from_khz = v.home_to_khz = 0;
	v.scan = false;
	v.home_tx = v.home_tones = 0;
	s->tone[0] = 0;
	s->tone_kind = UI_TONE_NONE;
	s->high_power = false;
	s->narrow = true;
	s->freq = 46756250;
	strcpy(s->label, "CH008");
	strcpy(s->big, "GMRS 8 LOW");
	UI_MainDraw(&v, true);
	check_frame(dir, "home_low", &v);
	s->rx_only = true;
	s->narrow = false;
	s->freq = 16255000;
	strcpy(s->label, "CH031");
	strcpy(s->big, "WX CHEYENNE");
	check_frame(dir, "home_weather", &v);
}

int main(int argc, char **argv)
{
	if (argc != 2 || upstream_preview(argc, argv))
		return 1;
	check_quick(argv[1]);
	UiMain_t v = { .single = true, .battery = 3 };
	UiSide_t *s = &v.side[0];
	side(s, 14652000u, "CH 001", UI_TONE_NONE, "");
	strcpy(s->big, "PINE RIDGE");
	s->squelch = 3;
	s->meter = 1;
	s->rx_only = true;
	UI_MainDraw(&v, true);
	check_frame(argv[1], "home", &v);
	strcpy(s->big, "NORTH SUMMIT");
	strcpy(s->label, "CH 002");
	s->freq = 46256250u;
	s->state = UI_STATE_RX;
	s->meter = 6;
	check_frame(argv[1], "home_long", &v);
	s->state = UI_STATE_IDLE;
	s->freq = 46256251u;
	check_frame(argv[1], "home_fine", &v);
	s->big[0] = 0;
	check_frame(argv[1], "home_unnamed", &v);
	s->label[0] = 0;
	s->freq = 8850000u;
	s->rx_only = false;
	check_frame(argv[1], "home_manual", &v);
	s->freq = 129650001u;
	check_frame(argv[1], "home_four", &v);
	s->freq = 14652000u;
	strcpy(s->big, "SIMPLEX");
	s->state = UI_STATE_TX;
	v.mic = 6;
	strcpy(v.bottom, "TX 0:03");
	v.bottom_color = COLOR_TX;
	check_frame(argv[1], "home_tx", &v);
	v.mic = 0;
	s->state = UI_STATE_IDLE;
	strcpy(v.bottom, "LOW BATTERY");
	check_frame(argv[1], "home_alert", &v);
	check_ditos(argv[1]);
	return bad != 0;
}
