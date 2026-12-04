#ifndef UI_H
#define UI_H

#include <stdint.h>

#define UI_COLS  21
#define UI_LINES 4

/* рядок тексту шрифтом 5×7 у сторінку SSD1306 (128 стовпців по 8 пікселів) */
void ui_render(const char *s, uint8_t out[128]);

#endif
