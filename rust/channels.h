/* DitOS memory views. The cursor is separate from s_ch until MENU confirms. */
typedef struct {
	int16_t slots[7];
	uint8_t count, selected;
} ChannelWindow;
static ChannelWindow s_browser;
extern void channel_window(ChannelWindow *view, int current, int dir, int (*next)(int, int));
extern void channel_mhz(char buf[11], uint32_t freq);

static int browser_next(int n, int dir)
{
	unsigned zone = zone_of(s_active);
	return zone ? ZONES_Next(zone - 1u, n, dir) : CHANNEL_Next(n, dir);
}

static void browser_draw(int previous)
{
	Channel_t c;
	char freq[11], num[4];
	if (previous < 0) {
		UI_TitleBar("CHANNELS", 0);
		ST7735S_FillRect(0, UI_BAR_H, 128, 128 - UI_BAR_H, COLOR_BG);
	}
	if (!s_browser.count) {
		UI_PrintString(zone_of(s_active) ? "EMPTY ZONE" : "NO CHANNELS", 31, 60, COLOR_DIM, COLOR_BG, 1);
		return;
	}
	for (int i = 0; i < s_browser.count; i++) {
		if (previous >= 0 && i != previous && i != s_browser.selected)
			continue;
		int n = s_browser.slots[i];
		if (!CHANNEL_Load(n, &c))
			continue;
		bool sel = i == s_browser.selected;
		uint16_t bg = sel ? menu_focus() : COLOR_BG;
		uint16_t ink = sel ? menu_ink() : COLOR_TEXT;
		uint8_t y = 17 + i * 13;
		channel_mhz(freq, c.rx);
		ST7735S_FillRect(4, y - 2, 120, 12, bg);
		if (sel) {
			ST7735S_FillRect(22, 114, 65, 9, COLOR_BG);
			ST7735S_FillRect(6, 107, 116, 1, COLOR_FAINT);
			UI_PrintString(freq, 22, 114, menu_focus(), COLOR_BG, 1);
			UI_PrintString("MHZ", 88, 114, COLOR_DIM, COLOR_BG, 1);
		}
		UI_PrintString(UI_FormatDec(num, n + 1, 3), 8, y, sel ? ink : COLOR_DIM, bg, 1);
		UI_PrintString(c.name[0] ? c.name : freq, 32, y, ink, bg, 1);
		if (s_mr && n == s_ch)
			ST7735S_FillRect(115, y + 2, 4, 4, sel ? ink : menu_focus());
	}
}

static void detail_line(int row, const char *label, const char *value, uint16_t fg)
{
	uint8_t len = 0, y = 16 + row * 12;
	while (value[len] && len < 12)
		len++;
	UI_PrintString(label, 6, y, COLOR_DIM, COLOR_BG, 1);
	UI_PrintString(value, 122 - 6 * len, y, fg, COLOR_BG, 1);
}

static void details_draw(void)
{
	char buf[16], id[6] = "CH";
	Channel_t ch;
	bool memory = s_mr && s_ch >= 0 && CHANNEL_Load(s_ch, &ch);
	if (memory)
		UI_FormatDec(id + 2, s_ch + 1, 3);
	UI_TitleBar(memory ? (ch.name[0] ? ch.name : id) : "VFO", 0);
	ST7735S_FillRect(0, UI_BAR_H, 128, 128 - UI_BAR_H, COLOR_BG);
	channel_mhz(buf, gVfo.freq);
	detail_line(0, "RX MHZ", buf, menu_focus());
	channel_mhz(buf, gVfo.tx_freq ? gVfo.tx_freq : gVfo.freq);
	detail_line(1, "TX MHZ", gVfo.rx_only ? "RX ONLY" : buf, COLOR_TEXT);
	int shift = vfo_shift();
	buf[0] = shift < 0 ? '-' : '+';
	channel_mhz(buf + 1, vfo_offset());
	detail_line(2, "OFFSET", shift ? buf : "-", COLOR_TEXT);
	detail_line(3, "RX TONE", TONE_Format(buf, gVfo.rx_tone), COLOR_TEXT);
	detail_line(4, "TX TONE", gVfo.rx_only ? "-" : TONE_Format(buf, gVfo.tx_tone), COLOR_TEXT);
	const char *mode = mode_name(s_mode[s_active]);
	bool am = gVfo.mod == MOD_AM || (gVfo.mod == MOD_AUTO && gVfo.freq >= 10800000u && gVfo.freq < 13600000u);
	detail_line(5, "MODE", mode ? mode : am ? "AM" : gVfo.mod == MOD_USB ? "USB" :
	            gVfo.narrow ? "FM NARROW" : "FM WIDE", COLOR_TEXT);
	bool high = gVfo.power == POWER_HIGH;
	detail_line(6, "POWER", gVfo.rx_only ? "-" : high ? "H" : "L",
	            gVfo.rx_only ? COLOR_DIM : high ? COLOR_TX : COLOR_RX);
	detail_line(7, "SQUELCH", UI_FormatDec(buf, gVfo.squelch, 1), COLOR_INFO);
	if (memory)
		detail_line(8, "SCAN LIST", ch.scan ? "YES" : "NO", COLOR_TEXT);
	else
		detail_line(8, "STEP", fmt_step(buf, RADIO_Step()), COLOR_TEXT);
}
