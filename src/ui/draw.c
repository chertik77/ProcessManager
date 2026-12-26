#include "ui/draw.h"

#include <termbox2.h>

#include "ui/theme.h"

#define GLYPH_HORIZONTAL   0x2500
#define GLYPH_VERTICAL     0x2502
#define GLYPH_TOP_LEFT     0x256D
#define GLYPH_TOP_RIGHT    0x256E
#define GLYPH_BOTTOM_LEFT  0x2570
#define GLYPH_BOTTOM_RIGHT 0x256F
#define GLYPH_FULL_BLOCK   0x2588
#define GLYPH_EIGHTH_BLOCK 0x258F
#define GLYPH_LOWER_BLOCK  0x2581
#define GLYPH_HALF_BLOCK   0x2584
#define GLYPH_DOT          0x25CF

static bool truecolor = true;

static int cube_level(int channel)
{
  if (channel < 48)
  {
    return 0;
  }

  if (channel < 115)
  {
    return 1;
  }

  return (channel - 35) / 40;
}

static int cube_value(int level)
{
  return level == 0 ? 0 : 55 + (level * 40);
}

static int distance(int r1, int g1, int b1, int r2, int g2, int b2)
{
  return ((r1 - r2) * (r1 - r2)) + ((g1 - g2) * (g1 - g2)) +
         ((b1 - b2) * (b1 - b2));
}

static uintattr_t palette_index(uint32_t rgb)
{
  int red = (int)((rgb >> 16U) & 0xFFU);
  int green = (int)((rgb >> 8U) & 0xFFU);
  int blue = (int)(rgb & 0xFFU);

  int r = cube_level(red);
  int g = cube_level(green);
  int b = cube_level(blue);
  int cube = 16 + (36 * r) + (6 * g) + b;
  int cube_distance =
      distance(red, green, blue, cube_value(r), cube_value(g), cube_value(b));

  int average = (red + green + blue) / 3;
  int gray = average < 8 ? 0 : (average - 8) / 10;

  if (gray > 23)
  {
    gray = 23;
  }

  int gray_value = 8 + (gray * 10);
  int gray_distance =
      distance(red, green, blue, gray_value, gray_value, gray_value);

  return gray_distance < cube_distance ? 232 + gray : cube;
}

static uintattr_t attribute(uint32_t color)
{
  uintattr_t style = (color & DRAW_BOLD) != 0 ? TB_BOLD : 0;
  uint32_t rgb = color & 0xFFFFFFU;

  if (truecolor)
  {
    return rgb | style;
  }

  return palette_index(rgb) | style;
}

static void put(int x, int y, uint32_t glyph, uint32_t foreground,
                uint32_t background)
{
  tb_set_cell(x, y, glyph, attribute(foreground), attribute(background));
}

void draw_set_truecolor(bool enabled)
{
  truecolor = enabled;
}

int draw_width(void)
{
  return tb_width();
}

int draw_height(void)
{
  return tb_height();
}

void draw_clear(uint32_t background)
{
  tb_set_clear_attrs(attribute(THEME_FOREGROUND), attribute(background));
  tb_clear();
}

void draw_fill(int x, int y, int width, int height, uint32_t background)
{
  for (int row = 0; row < height; row++)
  {
    for (int column = 0; column < width; column++)
    {
      put(x + column, y + row, ' ', THEME_FOREGROUND, background);
    }
  }
}

int draw_text(int x, int y, int max_width, uint32_t foreground,
              uint32_t background, const char *text)
{
  int width = 0;

  while (*text != '\0' && width < max_width)
  {
    uint32_t glyph = 0;
    int length = tb_utf8_char_to_unicode(&glyph, text);

    if (length <= 0)
    {
      break;
    }

    if (glyph < 32 || glyph == 127)
    {
      glyph = '?';
    }

    put(x + width, y, glyph, foreground, background);
    text += length;
    width++;
  }

  return width;
}

int draw_text_width(const char *text)
{
  int width = 0;

  while (*text != '\0')
  {
    int length = tb_utf8_char_length(*text);

    if (length <= 0)
    {
      break;
    }

    text += length;
    width++;
  }

  return width;
}

void draw_text_clipped(int x, int y, int max_width, uint32_t foreground,
                       uint32_t background, const char *text)
{
  if (draw_text_width(text) <= max_width)
  {
    draw_text(x, y, max_width, foreground, background, text);
    return;
  }

  int written = draw_text(x, y, max_width - 1, foreground, background, text);

  put(x + written, y, 0x2026, foreground, background);
}

void draw_hline(int x, int y, int width, uint32_t color, uint32_t background)
{
  for (int i = 0; i < width; i++)
  {
    put(x + i, y, GLYPH_HORIZONTAL, color, background);
  }
}

void draw_box(int x, int y, int width, int height, uint32_t border)
{
  draw_fill(x, y, width, height, THEME_BACKGROUND);
  draw_hline(x + 1, y, width - 2, border, THEME_BACKGROUND);
  draw_hline(x + 1, y + height - 1, width - 2, border, THEME_BACKGROUND);

  for (int row = 1; row < height - 1; row++)
  {
    put(x, y + row, GLYPH_VERTICAL, border, THEME_BACKGROUND);
    put(x + width - 1, y + row, GLYPH_VERTICAL, border, THEME_BACKGROUND);
  }

  put(x, y, GLYPH_TOP_LEFT, border, THEME_BACKGROUND);
  put(x + width - 1, y, GLYPH_TOP_RIGHT, border, THEME_BACKGROUND);
  put(x, y + height - 1, GLYPH_BOTTOM_LEFT, border, THEME_BACKGROUND);
  put(x + width - 1, y + height - 1, GLYPH_BOTTOM_RIGHT, border,
      THEME_BACKGROUND);
}

void draw_card(int x, int y, int width, int height, const char *title)
{
  draw_box(x, y, width, height, THEME_BORDER);

  if (title != NULL)
  {
    put(x + 2, y, ' ', THEME_MUTED, THEME_BACKGROUND);

    int written =
        draw_text(x + 3, y, width - 6, THEME_MUTED, THEME_BACKGROUND, title);

    put(x + 3 + written, y, ' ', THEME_MUTED, THEME_BACKGROUND);
  }
}

void draw_progress(int x, int y, int width, double fraction, uint32_t color,
                   uint32_t background)
{
  if (fraction < 0.0)
  {
    fraction = 0.0;
  }

  if (fraction > 1.0)
  {
    fraction = 1.0;
  }

  int eighths = (int)((fraction * width * 8) + 0.5);

  for (int i = 0; i < width; i++)
  {
    int filled = eighths - (i * 8);

    if (filled >= 8)
    {
      put(x + i, y, GLYPH_FULL_BLOCK, color, background);
    }
    else if (filled > 0)
    {
      put(x + i, y, GLYPH_EIGHTH_BLOCK + 1 - filled, color, THEME_TRACK);
    }
    else
    {
      put(x + i, y, ' ', color, THEME_TRACK);
    }
  }
}

void draw_sparkline(int x, int y, const double *values, int count,
                    uint32_t color, uint32_t background)
{
  for (int i = 0; i < count; i++)
  {
    int level = (int)((values[i] * 7) + 0.5);

    if (level < 0)
    {
      level = 0;
    }

    if (level > 7)
    {
      level = 7;
    }

    put(x + i, y, GLYPH_LOWER_BLOCK + level, color, background);
  }
}

void draw_chart(int x, int y, int width, int height, const double *values,
                int count, double max, uint32_t color)
{
  int offset = width - count;

  for (int column = 0; column < width; column++)
  {
    int index = column - offset;
    double fraction = 0.0;

    if (index >= 0 && max > 0.0)
    {
      fraction = values[index] / max;
    }

    if (fraction > 1.0)
    {
      fraction = 1.0;
    }

    int eighths = (int)((fraction * height * 8) + 0.5);

    for (int row = 0; row < height; row++)
    {
      int filled = eighths - (row * 8);
      int cell_y = y + height - 1 - row;

      if (filled >= 8)
      {
        put(x + column, cell_y, GLYPH_FULL_BLOCK, color, THEME_BACKGROUND);
      }
      else if (filled > 0)
      {
        put(x + column, cell_y, GLYPH_LOWER_BLOCK + filled - 1, color,
            THEME_BACKGROUND);
      }
      else if (row == 0)
      {
        put(x + column, cell_y, GLYPH_LOWER_BLOCK, THEME_SKELETON,
            THEME_BACKGROUND);
      }
    }
  }
}

int draw_badge(int x, int y, const char *text, uint32_t foreground,
               uint32_t background)
{
  put(x, y, ' ', foreground, background);

  int width = draw_text(x + 1, y, 64, foreground, background, text);

  put(x + 1 + width, y, ' ', foreground, background);
  return width + 2;
}

int draw_key_hint(int x, int y, const char *key, const char *label)
{
  int key_width = draw_badge(x, y, key, THEME_FOREGROUND, THEME_SURFACE);
  int label_width = draw_text(x + key_width + 1, y, 64, THEME_SUBTLE,
                              THEME_BACKGROUND, label);

  return key_width + 1 + label_width + 3;
}

int draw_key_hint_width(const char *key, const char *label)
{
  return draw_text_width(key) + 3 + draw_text_width(label);
}

void draw_dot(int x, int y, uint32_t color, uint32_t background)
{
  put(x, y, GLYPH_DOT, color, background);
}

void draw_spinner(int x, int y, int frame, uint32_t color, uint32_t background)
{
  static const uint32_t frames[] = {
      0x280B, 0x2819, 0x2839, 0x2838, 0x283C,
      0x2834, 0x2826, 0x2827, 0x2807, 0x280F,
  };

  put(x, y, frames[frame % 10], color, background);
}

void draw_skeleton(int x, int y, int width, int frame, uint32_t background)
{
  int highlight = (frame * 2) % (width + 24);

  for (int i = 0; i < width; i++)
  {
    int offset = i - highlight + 12;
    uint32_t color = offset > -5 && offset < 5 ? THEME_SHIMMER : THEME_SKELETON;

    put(x + i, y, GLYPH_HALF_BLOCK, color, background);
  }
}

void draw_dim(uint32_t color)
{
  int width = tb_width();
  int height = tb_height();

  for (int y = 0; y < height; y++)
  {
    for (int x = 0; x < width; x++)
    {
      struct tb_cell *cell = NULL;

      if (tb_get_cell(x, y, 1, &cell) == TB_OK && cell != NULL)
      {
        put(x, y, cell->ch, color, THEME_BACKGROUND);
      }
    }
  }
}

void draw_present(void)
{
  tb_present();
}
