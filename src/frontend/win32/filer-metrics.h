#pragma once

// The filer can live on a different monitor from the editor.
struct FilerMetrics
{
  int dpi;
  explicit FilerMetrics (int value) : dpi (value > 0 ? value : 96) {}

  static int window_dpi (HWND hwnd)
  {
    typedef UINT (WINAPI *dpi_fn) (HWND);
    static dpi_fn fn = (dpi_fn)GetProcAddress (GetModuleHandleW (L"user32.dll"),
                                               "GetDpiForWindow");
    if (fn)
      return fn (hwnd);
    HDC dc = GetDC (hwnd);
    int value = GetDeviceCaps (dc, LOGPIXELSY);
    ReleaseDC (hwnd, dc);
    return value;
  }

  int px (int value) const { return MulDiv (value, dpi, 96); }

  HFONT create_font () const
  {
    LOGFONTW lf = {};
    lf.lfHeight = -MulDiv (9, dpi, 72);
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = SHIFTJIS_CHARSET;
    lstrcpyW (lf.lfFaceName, L"Yu Gothic UI");
    return CreateFontIndirectW (&lf);
  }

  int row_height (HWND list) const
  {
    HDC dc = GetDC (list);
    HGDIOBJ old = SelectObject (dc, HFONT (SendMessage (list, WM_GETFONT, 0, 0)));
    TEXTMETRICW tm = {};
    GetTextMetricsW (dc, &tm);
    SelectObject (dc, old);
    ReleaseDC (list, dc);
    int text = tm.tmHeight + tm.tmExternalLeading;
    int icon = px (16), cx, cy;
    HIMAGELIST images = ListView_GetImageList (list, LVSIL_SMALL);
    if (images && ImageList_GetIconSize (images, &cx, &cy) && cy > icon)
      icon = cy;
    return (text > icon ? text : icon) + px (5);
  }

  void apply_list_font (HWND list, HFONT font) const
  {
    SendMessage (list, WM_SETFONT, WPARAM (font), FALSE);
    HWND header = ListView_GetHeader (list);
    if (header)
      SendMessage (header, WM_SETFONT, WPARAM (font), FALSE);

    // Owner-drawn report lists cache their row height across WM_SETFONT.
    // Repeat the size notification even when the list bounds did not change.
    RECT r;
    GetWindowRect (list, &r);
    WINDOWPOS pos = {list, 0, 0, 0, r.right - r.left, r.bottom - r.top,
                     SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER};
    SendMessage (list, WM_WINDOWPOSCHANGED, 0, LPARAM (&pos));
  }
};
