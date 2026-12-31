#pragma once
#include "xcolor.h"

inline int
window_dpi (HWND hwnd)
{
  typedef UINT (WINAPI *dpi_fn) (HWND);
  static dpi_fn fn = (dpi_fn)GetProcAddress (GetModuleHandleW (L"user32.dll"),
                                             "GetDpiForWindow");
  if (fn)
    {
      UINT dpi = fn (hwnd);
      if (dpi) return dpi;
    }
  HDC dc = GetDC (hwnd);
  int dpi = GetDeviceCaps (dc, LOGPIXELSY);
  ReleaseDC (hwnd, dc);
  return dpi > 0 ? dpi : 96;
}

inline int
display_height (int height, int from, int to, bool pixel)
{
  return pixel || !from || !to ? height : MulDiv (height, to, from);
}

inline COLORREF
display_color (XCOLORREF color, bool dark)
{
  if (dark)
    switch (color.syscolor_index ())
      {
      case COLOR_WINDOW: return RGB (30, 30, 30);
      case COLOR_BTNFACE: return RGB (50, 50, 50);
      case COLOR_BTNSHADOW: return RGB (22, 22, 22);
      case COLOR_GRAYTEXT: return RGB (155, 155, 155);
      case COLOR_INFOBK: return RGB (45, 45, 45);
      case COLOR_INFOTEXT:
      case COLOR_WINDOWTEXT:
      case COLOR_BTNTEXT: return RGB (230, 230, 230);
      case COLOR_BTNHIGHLIGHT: return RGB (65, 65, 65);
      }
  return color;
}

// The original 16-color palette encodes R/G/B in bits 0/1/2 and dim in bit 3.
// Only translate the factory value for this slot, never a custom RGB value.
inline COLORREF
attribute_color (int index, COLORREF color, bool background, bool dark)
{
  if (!dark || !index)
    return color;
  int level = index < 8 ? 255 : 128;
  if (color != RGB (index & 1 ? level : 0, index & 2 ? level : 0, index & 4 ? level : 0))
    return color;
  static const COLORREF foreground[] = {
    0, RGB (255, 146, 146), RGB (148, 230, 154), RGB (255, 228, 135),
    RGB (135, 193, 255), RGB (243, 160, 234), RGB (129, 226, 232), RGB (255, 255, 255),
    RGB (193, 193, 193), RGB (233, 118, 118), RGB (117, 193, 122), RGB (213, 189, 106),
    RGB (109, 165, 240), RGB (208, 132, 210), RGB (96, 193, 197), RGB (161, 161, 161)
  };
  if (!background)
    return foreground[index];
  // Muted fills keep the editor foreground legible on diff and search marks.
  int high = index < 8 ? 90 : 69;
  return RGB (index & 1 ? high : 34, index & 2 ? high : 34, index & 4 ? high : 34);
}

bool editor_dark_mode ();
void update_editor_dpi (int);
void draw_cell_text (HDC, int, int, int, int, UINT, const RECT *,
                     const wchar_t *, int, const INT *);
bool update_display_theme (HWND, bool);
void refresh_editor_colors ();
void apply_window_theme (HWND, bool);
void start_ui_theme ();
void stop_ui_theme ();
void refresh_ui_theme (HWND);
bool draw_dark_menu (HWND, UINT, LPARAM);
COLORREF misc_display_color (int);
void theme_toolbar (HWND);
void theme_editor_scrollbars (HWND, bool);

inline COLORREF
sample_color (XCOLORREF color, XCOLORREF bg, bool dark)
{
  return display_color (color, dark && bg.syscolor_index () == COLOR_WINDOW);
}
void refresh_file_view (HWND);
