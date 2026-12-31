#include <windows.h>
#include <commctrl.h>
#include <uxtheme.h>
#ifdef _MSC_VER
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif
#undef NDEBUG
#include <cassert>
#include <cmath>
#include "emoji.h"
#include "xcolor.h"
#include "display-win32.h"
#include "toolbar-dpi.h"
#include "bar-metrics.h"
#include "filer-metrics.h"

// Exercise the real DC path with an emoji surrounded by ASCII.
static void
test_emoji (const wchar_t *text, int len)
{
  HDC dc = CreateCompatibleDC (nullptr);
  BITMAPINFO info = {};
  info.bmiHeader.biSize = sizeof (BITMAPINFOHEADER);
  info.bmiHeader.biWidth = 80;
  info.bmiHeader.biHeight = -40;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  void *pixels;
  HBITMAP bitmap = CreateDIBSection (dc, &info, DIB_RGB_COLORS, &pixels, 0, 0);
  HGDIOBJ old = SelectObject (dc, bitmap);
  RECT clip = { 0, 0, 80, 40 };
  INT dx[emoji_max_units + 2] = { 20, 40 };
  dx[len - 1] = 20;
  SetBkColor (dc, RGB (255, 255, 255));
  draw_cell_text (dc, 0, 0, 0, 0, ETO_OPAQUE | ETO_CLIPPED,
                  &clip, text, len, dx);
  int colored = 0, trailing = 0;
  for (int y = 0; y < 40; y++)
    for (int x = 20; x < 80; x++)
      {
        COLORREF c = GetPixel (dc, x, y);
        if (x < 60 && abs (int (GetRValue (c)) - int (GetBValue (c))) > 32)
          colored++;
        if (x >= 60 && c != RGB (255, 255, 255))
          trailing++;
      }
  assert (colored && trailing);
  SelectObject (dc, old);
  DeleteObject (bitmap);
  DeleteDC (dc);
}

static INT_PTR CALLBACK
empty_dialog (HWND, UINT, WPARAM, LPARAM)
{
  return FALSE;
}

static LRESULT CALLBACK
count_theme_changes (HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data)
{
  if (msg == WM_THEMECHANGED)
    ++*reinterpret_cast<int *> (data);
  return DefSubclassProc (hwnd, msg, wp, lp);
}

static void
test_owned_popups (HWND owner)
{
  InitCommonControls ();
  WNDCLASSW cls = {};
  assert (GetClassInfoW (nullptr, L"ListBox", &cls));
  cls.hInstance = GetModuleHandleW (nullptr);
  cls.lpszClassName = L"PopupList";
  assert (RegisterClassW (&cls));
  HWND list = CreateWindowW (cls.lpszClassName, L"", WS_POPUP | WS_VSCROLL,
                             0, 0, 200, 120, owner, nullptr, cls.hInstance, nullptr);
  HWND tip = CreateWindowW (TOOLTIPS_CLASSW, L"", WS_POPUP,
                            0, 0, 0, 0, owner, nullptr, cls.hInstance, nullptr);
  assert (list && tip);
  for (int i = 0; i < 30; ++i)
    assert (SendMessageW (list, LB_ADDSTRING, 0, LPARAM (L"Item")) == i);
  assert (GetWindowLongW (list, GWL_STYLE) & WS_VSCROLL);
  if (IsAppThemed () && editor_dark_mode ())
    {
      HDC screen = GetDC (nullptr);
      HDC dc = CreateCompatibleDC (screen);
      HBITMAP bitmap = CreateCompatibleBitmap (screen, 200, 120);
      HGDIOBJ old = SelectObject (dc, bitmap);
      PatBlt (dc, 0, 0, 200, 120, WHITENESS);
      SendMessageW (list, WM_PRINT, WPARAM (dc), PRF_NONCLIENT);
      assert (GetRValue (GetPixel (dc, 195, 55)) < 160);
      SelectObject (dc, old);
      DeleteObject (bitmap);
      DeleteDC (dc);
      ReleaseDC (nullptr, screen);
    }
  int list_changes = 0, tip_changes = 0;
  assert (SetWindowSubclass (list, count_theme_changes, 1, DWORD_PTR (&list_changes)));
  assert (SetWindowSubclass (tip, count_theme_changes, 1, DWORD_PTR (&tip_changes)));
  refresh_ui_theme (owner);
  if (IsAppThemed ())
    assert (list_changes && tip_changes);
  DestroyWindow (tip);
  DestroyWindow (list);
  assert (UnregisterClassW (cls.lpszClassName, cls.hInstance));
}

static void
test_dialog_and_menu ()
{
  start_ui_theme ();
  struct Template
  {
    DLGTEMPLATE dialog;
    WORD menu, cls, title;
  } t = {};
  t.dialog.style = WS_POPUP | WS_CAPTION;
  t.dialog.cx = 100;
  t.dialog.cy = 50;
  HWND dialog = CreateDialogIndirectParamW (GetModuleHandleW (nullptr), &t.dialog,
                                             nullptr, empty_dialog, 0);
  assert (dialog);
  test_owned_popups (dialog);
  HDC dc = GetDC (dialog);
  SendMessageW (dialog, WM_CTLCOLORDLG, WPARAM (dc), LPARAM (dialog));
  if (editor_dark_mode ())
    assert (GetBkColor (dc) == RGB (50, 50, 50));
  ReleaseDC (dialog, dc);
  HMENU menu = CreateMenu ();
  AppendMenuW (menu, MF_STRING, 123, L"&File");
  assert (SetMenu (dialog, menu));
  HDC mem = CreateCompatibleDC (nullptr);
  HDC screen = GetDC (nullptr);
  HBITMAP bitmap = CreateCompatibleBitmap (screen, 120, 30);
  HGDIOBJ old = SelectObject (mem, bitmap);
  struct { DRAWITEMSTRUCT draw; struct { HMENU menu; HDC dc; DWORD flags; } bar; int pos; } item = {};
  item.bar.menu = menu;
  item.bar.dc = mem;
  item.draw.rcItem = {0, 0, 120, 30};
  item.draw.itemState = ODS_HOTLIGHT;
  assert (draw_dark_menu (dialog, 0x92, LPARAM (&item)) == editor_dark_mode ());
  if (editor_dark_mode ())
    assert (GetPixel (mem, 1, 1) == RGB (65, 65, 65));
  assert (GetMenuItemID (menu, 0) == 123);
  SelectObject (mem, old);
  DeleteObject (bitmap);
  DeleteDC (mem);
  ReleaseDC (nullptr, screen);
  DestroyWindow (dialog);
  stop_ui_theme ();
}

static void
test_controls ()
{
  InitCommonControls ();
  HWND parent = CreateWindowW (L"Static", L"", WS_POPUP, 0, 0, 200, 100,
                               nullptr, nullptr, nullptr, nullptr);
  HWND edit = CreateWindowW (L"Edit", L"", WS_CHILD, 0, 0, 100, 20,
                             parent, nullptr, nullptr, nullptr);
  HWND list = CreateWindowW (WC_LISTVIEWW, L"", WS_CHILD, 0, 20, 100, 80,
                             parent, nullptr, nullptr, nullptr);
  HWND status = CreateWindowW (STATUSCLASSNAMEW, L"", WS_CHILD, 0, 80, 200, 20,
                               parent, nullptr, nullptr, nullptr);
  HWND radio = CreateWindowW (L"Button", L"Radio", WS_CHILD | BS_AUTORADIOBUTTON,
                              0, 0, 160, 30, parent, nullptr, nullptr, nullptr);
  HWND group = CreateWindowW (L"Button", L"Group", WS_CHILD | BS_GROUPBOX,
                              0, 0, 160, 40, parent, nullptr, nullptr, nullptr);
  HWND spin = CreateWindowW (UPDOWN_CLASSW, L"", WS_CHILD, 0, 0, 20, 40,
                             parent, nullptr, nullptr, nullptr);
  assert (parent && edit && list && status && radio && group && spin);
  SendMessageW (status, SB_SETTEXTW, 0, LPARAM (L"Ready"));
  HDC dc = GetDC (edit);
  COLORREF original = ListView_GetBkColor (list);
  COLORREF original_text = ListView_GetTextColor (list);
  COLORREF original_text_bg = ListView_GetTextBkColor (list);
  apply_window_theme (parent, true);
  HDC mem = CreateCompatibleDC (dc);
  HBITMAP bitmap = CreateCompatibleBitmap (dc, 200, 40);
  HGDIOBJ old = SelectObject (mem, bitmap);
  SendMessageW (status, WM_PRINTCLIENT, WPARAM (mem), PRF_CLIENT);
  assert (GetPixel (mem, 100, 2) == RGB (50, 50, 50));
  HWND labels[] = {group, radio};
  for (HWND label : labels)
    {
      PatBlt (mem, 0, 0, 200, 40, BLACKNESS);
      SendMessageW (label, WM_PRINTCLIENT, WPARAM (mem), PRF_CLIENT);
      int bright = 0;
      for (int y = 0; y < 26; ++y)
        for (int x = 30; x < 100; ++x)
          if (GetRValue (GetPixel (mem, x, y)) > 200)
            bright++;
      assert (bright > 10 && bright < 600);
    }
  PatBlt (mem, 0, 0, 200, 40, WHITENESS);
  SendMessageW (spin, WM_PRINTCLIENT, WPARAM (mem), PRF_CLIENT);
  assert (GetRValue (GetPixel (mem, 3, 3)) < 100);
  SelectObject (mem, old);
  DeleteObject (bitmap);
  DeleteDC (mem);
  assert (SendMessageW (parent, WM_CTLCOLOREDIT, WPARAM (dc), LPARAM (edit)));
  assert (GetTextColor (dc) == RGB (230, 230, 230));
  assert (GetBkColor (dc) == RGB (30, 30, 30));
  assert (ListView_GetBkColor (list) == RGB (30, 30, 30));
  assert (ListView_GetTextColor (list) == RGB (230, 230, 230));
  apply_window_theme (parent, false);
  assert (ListView_GetBkColor (list) == original);
  assert (ListView_GetTextColor (list) == original_text);
  assert (ListView_GetTextBkColor (list) == original_text_bg);
  ListView_SetTextColor (list, RGB (42, 143, 99));
  apply_window_theme (parent, true);
  assert (ListView_GetTextColor (list) == RGB (42, 143, 99));
  ReleaseDC (edit, dc);
  DestroyWindow (parent);
}

static void
test_toolbar ()
{
  HWND parent = CreateWindowW (L"Static", L"", WS_POPUP, 0, 0, 500, 100,
                               nullptr, nullptr, nullptr, nullptr);
  HWND bar = CreateWindowW (TOOLBARCLASSNAMEW, L"", WS_CHILD | TBSTYLE_FLAT
                            | CCS_NORESIZE | CCS_NOPARENTALIGN | CCS_NODIVIDER,
                            0, 0, 500, 100, parent, nullptr, nullptr, nullptr);
  assert (bar);
  SendMessageW (bar, TB_BUTTONSTRUCTSIZE, sizeof (TBBUTTON), 0);
  HDC dc = GetDC (parent);
  HBITMAP strip = CreateCompatibleBitmap (dc, 32, 15);
  HDC mem = CreateCompatibleDC (dc);
  HGDIOBJ old = SelectObject (mem, strip);
  PatBlt (mem, 0, 0, 16, 15, BLACKNESS);
  PatBlt (mem, 16, 0, 16, 15, WHITENESS);
  SelectObject (mem, old);
  DeleteDC (mem);
  ReleaseDC (parent, dc);
  TBBUTTON buttons[3] = {};
  buttons[0].idCommand = 42;
  buttons[0].fsState = TBSTATE_ENABLED | TBSTATE_CHECKED;
  buttons[1].fsStyle = TBSTYLE_SEP;
  buttons[1].iBitmap = 8;
  buttons[2].idCommand = 43;
  buttons[2].iBitmap = 1;
  HIMAGELIST images = nullptr;
  assert (resize_toolbar (bar, strip, 144, RGB (192, 192, 192), images));
  assert (SendMessageW (bar, TB_GETBUTTONSIZE, 0, 0) == MAKELPARAM (35, 33));
  buttons[1].iBitmap = 12;
  assert (SendMessageW (bar, TB_ADDBUTTONSW, 3, LPARAM (buttons)));
  RECT initial;
  assert (SendMessageW (bar, TB_GETITEMRECT, 0, LPARAM (&initial)));
  assert (initial.right - initial.left == 35 && initial.bottom - initial.top == 33);
  const int changes[] = {144, 192, 120, 96};
  for (int dpi : changes)
    {
      // Two 16x15 cells, rescaled from the original on every monitor change.
      HIMAGELIST list = scale_list_images (strip, 16, dpi, RGB (0, 0, 255));
      int cx, cy;
      assert (list && ImageList_GetImageCount (list) == 2);
      assert (ImageList_GetIconSize (list, &cx, &cy));
      assert (cx == MulDiv (16, dpi, 96) && cy == MulDiv (15, dpi, 96));
      ImageList_Destroy (list);
      assert (resize_toolbar (bar, strip, dpi, RGB (192, 192, 192), images));
      RECT r;
      assert (SendMessageW (bar, TB_GETITEMRECT, 0, LPARAM (&r)));
      assert (r.right - r.left == MulDiv (23, dpi, 96));
      assert (r.bottom - r.top == MulDiv (22, dpi, 96));
      assert (SendMessageW (bar, TB_GETITEMRECT, 1, LPARAM (&r)));
      assert (r.right - r.left == MulDiv (8, dpi, 96));
      TBBUTTON sep;
      assert (SendMessageW (bar, TB_GETBUTTON, 1, LPARAM (&sep)));
      assert (sep.iBitmap == MulDiv (8, dpi, 96));
      int w, h;
      assert (ImageList_GetIconSize (images, &w, &h));
      assert (w == MulDiv (16, dpi, 96) && h == MulDiv (15, dpi, 96));
      assert (ImageList_GetImageCount (images) == 2);
      assert (SendMessageW (bar, TB_GETSTATE, 42, 0) == (TBSTATE_ENABLED | TBSTATE_CHECKED));
    }
  DestroyWindow (parent);
  ImageList_Destroy (images);
  DeleteObject (strip);
}

static void
test_file_list ()
{
  HWND root = CreateWindowW (L"Static", L"", WS_POPUP, 0, 0, 200, 100,
                             nullptr, nullptr, nullptr, nullptr);
  HWND view = CreateWindowW (L"Static", L"", WS_CHILD, 0, 0, 200, 100,
                             root, HMENU (0x461), nullptr, nullptr);
  HWND list = CreateWindowW (WC_LISTVIEWW, L"", WS_CHILD | LVS_REPORT,
                             0, 0, 200, 100, view, HMENU (1), nullptr, nullptr);
  LVCOLUMNW col = {};
  col.mask = LVCF_WIDTH;
  col.cx = 100;
  SendMessageW (list, LVM_INSERTCOLUMNW, 0, LPARAM (&col));
  ListView_SetSelectedColumn (list, 0);
  apply_window_theme (root, true);
  assert (int (ListView_GetSelectedColumn (list)) == -1);
  ListView_SetSelectedColumn (list, 1);
  assert (int (ListView_GetSelectedColumn (list)) == -1);
  apply_window_theme (root, false);
  assert (ListView_GetSelectedColumn (list) == 1);
  DestroyWindow (root);
}

static void
test_bar_dpi ()
{
  const int changes[] = {96, 144, 192, 120, 96};
  for (int dpi : changes)
    {
      BarMetrics metrics (dpi);
      assert (metrics.function_height (20) == 20 + MulDiv (10, dpi, 96));
      assert (metrics.popup_height () == MulDiv (200, dpi, 96));
      assert (metrics.tab_height () == MulDiv (22, dpi, 96));
      assert (metrics.ruler_height () == MulDiv (13, dpi, 96));
      for (int angle = 0; angle <= 2700; angle += 900)
        {
          HFONT font = metrics.create_font (angle, false);
          LOGFONTW lf;
          assert (GetObjectW (font, sizeof lf, &lf));
          assert (lf.lfHeight == MulDiv (12, dpi, 96) && lf.lfEscapement == angle);
          assert (!wcscmp (lf.lfFaceName, L"Yu Gothic UI"));
          DeleteObject (font);
        }
      HFONT ruler = metrics.create_font (0, true);
      LOGFONTW lf;
      assert (GetObjectW (ruler, sizeof lf, &lf));
      assert (lf.lfHeight == MulDiv (12, dpi, 96));
      DeleteObject (ruler);
    }
  XCOLORREF fg (0, COLOR_WINDOWTEXT), bg (0xffffff, COLOR_WINDOW);
  assert (sample_color (fg, bg, true) == RGB (230, 230, 230));
  assert (sample_color (bg, bg, true) == RGB (30, 30, 30));
  assert (sample_color (fg, XCOLORREF (0xffffff), true) == GetSysColor (COLOR_WINDOWTEXT));
}

static LRESULT CALLBACK
filer_test_proc (HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
  if (msg == WM_MEASUREITEM)
    {
      auto *mis = (MEASUREITEMSTRUCT *)lp;
      auto *metrics = (FilerMetrics *)GetWindowLongPtr (hwnd, GWLP_USERDATA);
      if (metrics)
        mis->itemHeight = metrics->row_height (GetDlgItem (hwnd, int (wp)));
      return TRUE;
    }
  return DefWindowProcW (hwnd, msg, wp, lp);
}

static void
test_filer_dpi ()
{
  WNDCLASSW wc = {};
  wc.lpfnWndProc = filer_test_proc;
  wc.hInstance = GetModuleHandleW (nullptr);
  wc.lpszClassName = L"FilerDpiTest";
  assert (RegisterClassW (&wc));
  HWND parent = CreateWindowW (wc.lpszClassName, L"", WS_OVERLAPPEDWINDOW,
                               0, 0, 480, 320, nullptr, nullptr, wc.hInstance, nullptr);
  HWND list = CreateWindowW (WC_LISTVIEWW, L"", WS_CHILD | LVS_REPORT | LVS_OWNERDRAWFIXED,
                             0, 0, 400, 200, parent, HMENU (101), wc.hInstance, nullptr);
  assert (list);
  LVITEMW item = {};
  assert (!SendMessageW (list, LVM_INSERTITEMW, 0, LPARAM (&item)));
  HFONT old = nullptr;
  FilerMetrics metrics (96);
  SetWindowLongPtr (parent, GWLP_USERDATA, LONG_PTR (&metrics));
  const int changes[] = {96, 144, 192, 120, 96};
  for (int dpi : changes)
    {
      metrics = FilerMetrics (dpi);
      HIMAGELIST images = ImageList_Create (metrics.px (16), metrics.px (14),
                                            ILC_COLOR24 | ILC_MASK, 9, 1);
      assert (images);
      HIMAGELIST previous = ListView_SetImageList (list, images, LVSIL_SMALL);
      if (previous) assert (ImageList_Destroy (previous));
      HFONT font = metrics.create_font ();
      assert (font);
      metrics.apply_list_font (list, font);
      LOGFONTW lf;
      assert (GetObjectW (font, sizeof lf, &lf));
      assert (!wcscmp (lf.lfFaceName, L"Yu Gothic UI"));
      assert (lf.lfHeight == -MulDiv (9, dpi, 72));
      assert (SendMessage (ListView_GetHeader (list), WM_GETFONT, 0, 0) == LRESULT (font));
      RECT r;
      assert (ListView_GetItemRect (list, 0, &r, LVIR_BOUNDS));
      assert (r.bottom - r.top == metrics.row_height (list));
      assert (r.bottom - r.top >= MulDiv (21, dpi, 96));
      assert (ListView_GetItemRect (list, 0, &r, LVIR_ICON));
      assert (r.right - r.left >= metrics.px (16));
      if (old) DeleteObject (old);
      old = font;
    }
  DestroyWindow (parent);
  DeleteObject (old);
  UnregisterClassW (wc.lpszClassName, wc.hInstance);
}

static double
luminance (COLORREF color)
{
  auto linear = [] (BYTE channel) {
    double v = channel / 255.0;
    return v <= 0.04045 ? v / 12.92 : std::pow ((v + 0.055) / 1.055, 2.4);
  };
  return 0.2126 * linear (GetRValue (color)) + 0.7152 * linear (GetGValue (color))
    + 0.0722 * linear (GetBValue (color));
}

static void
test_attribute_colors ()
{
  double text = luminance (display_color (XCOLORREF (0, COLOR_WINDOWTEXT), true));
  double paper = luminance (display_color (XCOLORREF (0, COLOR_WINDOW), true));
  COLORREF navy = RGB (0, 0, 128);
  COLORREF custom = RGB (9, 80, 210);
  assert (attribute_color (12, navy, false, false) == navy);
  assert (attribute_color (12, custom, false, true) == custom);
  assert (attribute_color (0, 0, false, true) == 0);
  for (int i = 1; i < 16; ++i)
    {
      int level = i < 8 ? 255 : 128;
      COLORREF base = RGB (i & 1 ? level : 0, i & 2 ? level : 0, i & 4 ? level : 0);
      COLORREF fg = attribute_color (i, base, false, true);
      COLORREF bg = attribute_color (i, base, true, true);
      assert ((luminance (fg) + 0.05) / (paper + 0.05) >= 4.5);
      assert ((text + 0.05) / (luminance (bg) + 0.05) >= 4.5);
      assert (attribute_color (i, base, true, false) == base);
    }
}

int main ()
{
  assert (SUCCEEDED (CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED)));
  test_attribute_colors ();
  test_dialog_and_menu ();
  HWND editor = CreateWindowW (L"Static", L"", WS_POPUP | WS_VSCROLL | WS_HSCROLL,
                               0, 0, 200, 150, nullptr, nullptr, nullptr, nullptr);
  assert (editor);
  SetScrollPos (editor, SB_VERT, 25, FALSE);
  SetScrollPos (editor, SB_HORZ, 30, FALSE);
  theme_editor_scrollbars (editor, true);
  if (IsAppThemed () && editor_dark_mode ())
    {
      HDC screen = GetDC (nullptr);
      HDC mem = CreateCompatibleDC (screen);
      HBITMAP bitmap = CreateCompatibleBitmap (screen, 200, 150);
      HGDIOBJ old = SelectObject (mem, bitmap);
      PatBlt (mem, 0, 0, 200, 150, WHITENESS);
      SendMessageW (editor, WM_PRINT, WPARAM (mem), PRF_NONCLIENT);
      assert (GetRValue (GetPixel (mem, 195, 55)) < 160);
      assert (GetRValue (GetPixel (mem, 52, 145)) < 160);
      SelectObject (mem, old);
      DeleteObject (bitmap);
      DeleteDC (mem);
      ReleaseDC (nullptr, screen);
    }
  assert (GetScrollPos (editor, SB_VERT) == 25);
  theme_editor_scrollbars (editor, false);
  assert (GetScrollPos (editor, SB_HORZ) == 30);
  DestroyWindow (editor);
  test_toolbar ();
  test_controls ();
  test_file_list ();
  test_bar_dpi ();
  test_filer_dpi ();
  test_emoji (L"A\U0001f469\u200d\U0001f4bbB", 7);
  test_emoji (L"A\U0001f1ef\U0001f1f5B", 6);
  test_emoji (L"A\U0001f600B", 4);
  test_emoji (L"A\u26c4B", 3);
  test_emoji (L"A\u2603\ufe0fB", 4);
  test_emoji (L"A\u2744\ufe0fB", 4);
  assert (display_height (-16, 96, 144, false) == -24);
  assert (display_height (16, 96, 192, true) == 16);
  assert (display_color (XCOLORREF (0, COLOR_WINDOW), true) == RGB (30, 30, 30));
  assert (display_color (XCOLORREF (RGB (1, 2, 3)), true) == RGB (1, 2, 3));
  assert (display_color (XCOLORREF (0, COLOR_WINDOW), false) == GetSysColor (COLOR_WINDOW));
  assert (emoji_cell (0x1f600) && !emoji_cell (0x20000));
  assert (emoji_cell (0x1facc) && unicode_width (0x1facc) == 2);
  assert (emoji_cell (0x26c4) && !emoji_cell (0x26c4, 0xfe0e));
  assert (!emoji_cell (0x2744) && emoji_cell (0x2744, 0xfe0f));
  assert (unicode_cell_width (0x2744, 0xfe0f) == 2);
  assert (unicode_cell_width (0x2744, 0xfe0e) == 1);
  assert (unicode_cell_width ('A', 0xfe0f) == 1);
  assert (unicode_width (0xfe0f) == 0);
  assert (unicode_width_ex (0xe0100, 0) == 0);
  assert (unicode_width (0xe01ef) == 0);
  assert (unicode_width (0xfe10) == 2);
  assert (unicode_width (0x1d400) == 1);
  assert (unicode_width (0x3099) == 0);
  assert (unicode_width (0x1b000) == 2);
  assert (unicode_width (0x1f600) == 2);
  assert (unicode_width (0x20000) == 2);
  assert (unicode_width_ex (0x2192, 0) == 1);
}
