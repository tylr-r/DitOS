#ifndef DITOS_MENU_STYLE_H
#define DITOS_MENU_STYLE_H
#include "ui/theme.h"

/* Match Home on a stock palette. A user-selected accent still takes precedence. */
static inline bool menu_standard(void)
{
	return COLOR_BG == THEME_DEFAULT_BG && COLOR_ACCENT == THEME_DEFAULT_ACCENT &&
	       COLOR_INFO == THEME_DEFAULT_INFO;
}
static inline uint16_t menu_focus(void) { return menu_standard() ? RGB565(255,152,79) : COLOR_ACCENT; }
static inline uint16_t menu_ink(void)   { return menu_standard() ? RGB565(10,12,18) : COLOR_TEXT; }
#endif
