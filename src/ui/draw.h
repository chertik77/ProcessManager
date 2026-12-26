#ifndef PROCESSIK_DRAW_H
#define PROCESSIK_DRAW_H

#include <stdbool.h>
#include <stdint.h>

#define DRAW_BOLD 0x01000000U

void draw_set_truecolor(bool enabled);

int draw_width(void);

int draw_height(void);

void draw_clear(uint32_t background);

void draw_fill(int x, int y, int width, int height, uint32_t background);

int draw_text(int x, int y, int max_width, uint32_t foreground,
              uint32_t background, const char *text);

int draw_text_width(const char *text);

void draw_text_clipped(int x, int y, int max_width, uint32_t foreground,
                       uint32_t background, const char *text);

void draw_hline(int x, int y, int width, uint32_t color, uint32_t background);

void draw_box(int x, int y, int width, int height, uint32_t border);

void draw_card(int x, int y, int width, int height, const char *title);

void draw_progress(int x, int y, int width, double fraction, uint32_t color,
                   uint32_t background);

void draw_sparkline(int x, int y, const double *values, int count,
                    uint32_t color, uint32_t background);

void draw_chart(int x, int y, int width, int height, const double *values,
                int count, double max, uint32_t color);

int draw_badge(int x, int y, const char *text, uint32_t foreground,
               uint32_t background);

int draw_key_hint(int x, int y, const char *key, const char *label);

int draw_key_hint_width(const char *key, const char *label);

void draw_dot(int x, int y, uint32_t color, uint32_t background);

void draw_spinner(int x, int y, int frame, uint32_t color, uint32_t background);

void draw_skeleton(int x, int y, int width, int frame, uint32_t background);

void draw_dim(uint32_t color);

void draw_present(void);

#endif
