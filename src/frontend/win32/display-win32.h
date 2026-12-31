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
