#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <vssym32.h>
#include <vector>
#include "display-win32.h"

namespace {
COLORREF
palette (int index)
{
  return display_color (XCOLORREF (0, index), true);
}

HBRUSH
background (HDC dc, int index)
{
  COLORREF c = palette (index);
  SetBkColor (dc, c);
  SetDCBrushColor (dc, c);
  return HBRUSH (GetStockObject (DC_BRUSH));
}

bool
is_class (HWND hwnd, const wchar_t *name)
{
  wchar_t cls[64];
  return GetClassNameW (hwnd, cls, 64) && !lstrcmpiW (cls, name);
}

// Status bars mix plain text with xyzzy owner-drawn messages. Preserve the
// owner callback and the part rectangles computed by the native control.
void
paint_status (HWND hwnd, HDC dc)
{
  RECT r;
  GetClientRect (hwnd, &r);
  FillRect (dc, &r, background (dc, COLOR_BTNFACE));
  SelectObject (dc, (HFONT) SendMessageW (hwnd, WM_GETFONT, 0, 0));
  SetTextColor (dc, palette (COLOR_BTNTEXT));
  SetBkMode (dc, TRANSPARENT);
  int count = int (SendMessageW (hwnd, SB_GETPARTS, 0, 0));
  for (int i = 0; i < count; ++i)
    {
      if (!SendMessageW (hwnd, SB_GETRECT, i, LPARAM (&r)))
        continue;
      LRESULT info = SendMessageW (hwnd, SB_GETTEXTLENGTHW, i, 0);
      if (HIWORD (info) & SBT_OWNERDRAW)
        {
          DRAWITEMSTRUCT dis = {};
          dis.CtlType = ODT_STATIC;
          dis.CtlID = GetDlgCtrlID (hwnd);
          dis.itemID = i;
          dis.itemAction = ODA_DRAWENTIRE;
          dis.hwndItem = hwnd;
          dis.hDC = dc;
          dis.rcItem = r;
          dis.itemData = SendMessageW (hwnd, SB_GETTEXTW, i, 0);
          SendMessageW (GetParent (hwnd), WM_DRAWITEM, dis.CtlID, LPARAM (&dis));
        }
      else
        {
          std::vector<wchar_t> text (LOWORD (info) + 1);
          SendMessageW (hwnd, SB_GETTEXTW, i, LPARAM (text.data ()));
          r.left += 3;
          DrawTextW (dc, text.data (), -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        }
    }
}

void
paint_tabs (HWND hwnd, HDC dc)
{
  RECT r;
  GetClientRect (hwnd, &r);
  FillRect (dc, &r, background (dc, COLOR_BTNFACE));
  SelectObject (dc, (HFONT) SendMessageW (hwnd, WM_GETFONT, 0, 0));
  SetTextColor (dc, palette (COLOR_BTNTEXT));
  SetBkMode (dc, TRANSPARENT);
  int selected = TabCtrl_GetCurSel (hwnd);
  for (int i = 0; i < TabCtrl_GetItemCount (hwnd); ++i)
    {
      wchar_t text[256];
      TCITEMW item = {};
      item.mask = TCIF_TEXT;
      item.pszText = text;
      item.cchTextMax = 256;
      if (!TabCtrl_GetItemRect (hwnd, i, &r)
          || !SendMessageW (hwnd, TCM_GETITEMW, i, LPARAM (&item)))
        continue;
      FillRect (dc, &r, background (dc, i == selected ? COLOR_BTNHIGHLIGHT : COLOR_WINDOW));
      DrawTextW (dc, text, -1, &r, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
      if (GetFocus () == hwnd && i == selected)
        DrawFocusRect (dc, &r);
    }
}

static void
paint_option (HWND hwnd, HDC dc)
{
  RECT r;
  GetClientRect (hwnd, &r);
  DWORD style = GetWindowLongW (hwnd, GWL_STYLE);
  bool group = (style & BS_TYPEMASK) == BS_GROUPBOX;
  bool enabled = IsWindowEnabled (hwnd) != FALSE;
  SelectObject (dc, (HFONT) SendMessageW (hwnd, WM_GETFONT, 0, 0));
  SetTextColor (dc, palette (enabled ? COLOR_BTNTEXT : COLOR_GRAYTEXT));
  SetBkMode (dc, TRANSPARENT);
  std::vector<wchar_t> text (GetWindowTextLengthW (hwnd) + 1);
  GetWindowTextW (hwnd, text.data (), int (text.size ()));
  LRESULT ui = SendMessageW (hwnd, WM_QUERYUISTATE, 0, 0);
  UINT flags = (ui & UISF_HIDEACCEL) ? DT_HIDEPREFIX : 0;
  TEXTMETRICW tm;
  GetTextMetricsW (dc, &tm);
  int gap = (tm.tmHeight + 3) / 4;
  if (group)
    {
      // The other controls in a group are siblings. Never fill its interior.
      r.top += tm.tmHeight / 2;
      FrameRect (dc, &r, background (dc, COLOR_GRAYTEXT));
      if (!text[0])
        return;
      RECT label = {};
      DrawTextW (dc, text.data (), -1, &label, flags | DT_SINGLELINE | DT_CALCRECT);
      OffsetRect (&label, gap * 2, 0);
      InflateRect (&label, gap, 0);
      FillRect (dc, &label, background (dc, COLOR_BTNFACE));
      DrawTextW (dc, text.data (), -1, &label, flags | DT_SINGLELINE | DT_CENTER);
      return;
    }

  FillRect (dc, &r, background (dc, COLOR_BTNFACE));
  bool checked = SendMessageW (hwnd, BM_GETCHECK, 0, 0) == BST_CHECKED;
  LRESULT state = SendMessageW (hwnd, BM_GETSTATE, 0, 0);
  int part = !enabled ? RBS_UNCHECKEDDISABLED : (state & BST_PUSHED)
    ? RBS_UNCHECKEDPRESSED : (state & BST_HOT) ? RBS_UNCHECKEDHOT : RBS_UNCHECKEDNORMAL;
  if (checked)
    part += RBS_CHECKEDNORMAL - RBS_UNCHECKEDNORMAL;
  HTHEME theme = OpenThemeData (hwnd, L"Button");
  SIZE size = { tm.tmHeight, tm.tmHeight };
  if (theme)
    GetThemePartSize (theme, dc, BP_RADIOBUTTON, part, nullptr, TS_TRUE, &size);
  bool right = (style & BS_LEFTTEXT) != 0;
  LONG x = right ? r.right - size.cx : 0, y = (r.bottom - size.cy) / 2;
  RECT mark = {x, y, x + size.cx, y + size.cy};
  if (!theme || FAILED (DrawThemeBackground (theme, dc, BP_RADIOBUTTON, part, &mark, nullptr)))
    DrawFrameControl (dc, &mark, DFC_BUTTON, DFCS_BUTTONRADIO | (checked ? DFCS_CHECKED : 0));
  if (theme)
    CloseThemeData (theme);
  if (right)
    r.right -= size.cx + gap;
  else
    r.left += size.cx + gap;
  DrawTextW (dc, text.data (), -1, &r, flags | DT_SINGLELINE | DT_VCENTER
             | (right ? DT_RIGHT : DT_LEFT));
  if (GetFocus () == hwnd && !(ui & UISF_HIDEFOCUS))
    DrawFocusRect (dc, &r);
}

static void
paint_spin (HWND hwnd, HDC dc)
{
  RECT full;
  GetClientRect (hwnd, &full);
  bool horizontal = (GetWindowLongW (hwnd, GWL_STYLE) & UDS_HORZ) != 0;
  POINT cursor;
  GetCursorPos (&cursor);
  ScreenToClient (hwnd, &cursor);
  bool enabled = IsWindowEnabled (hwnd) != FALSE;
  FillRect (dc, &full, background (dc, COLOR_WINDOW));
  for (int i = 0; i < 2; ++i)
    {
      RECT r = full;
      if (horizontal)
        (i ? r.left : r.right) = full.right / 2;
      else
        (i ? r.top : r.bottom) = full.bottom / 2;
      bool hot = enabled && PtInRect (&r, cursor);
      InflateRect (&r, -1, -1);
      FillRect (dc, &r, background (dc, hot ? (GetCapture () == hwnd
                ? COLOR_BTNSHADOW : COLOR_BTNHIGHLIGHT) : COLOR_BTNFACE));
      LONG x = (r.left + r.right) / 2, y = (r.top + r.bottom) / 2;
      int n = int ((horizontal ? r.bottom - r.top : r.right - r.left) / 5);
      int sign = i ? 1 : -1;
      SelectObject (dc, GetStockObject (DC_PEN));
      SetDCPenColor (dc, palette (enabled ? COLOR_BTNTEXT : COLOR_GRAYTEXT));
      for (int j = -n; j <= n; ++j)
        {
          int d = sign * (n / 2 - abs (j));
          int px = x + (horizontal ? d : j), py = y + (horizontal ? j : d);
          MoveToEx (dc, px, py, nullptr);
          LineTo (dc, px + (horizontal ? 2 : 0), py + (horizontal ? 0 : 2));
        }
    }
}

void
paint_places (HWND hwnd, HDC dc)
{
  RECT r;
  GetClientRect (hwnd, &r);
  FillRect (dc, &r, background (dc, COLOR_WINDOW));
  SelectObject (dc, HFONT (SendMessageW (hwnd, WM_GETFONT, 0, 0)));
  SetTextColor (dc, palette (COLOR_WINDOWTEXT));
  SetBkMode (dc, TRANSPARENT);
  HIMAGELIST images = HIMAGELIST (SendMessageW (hwnd, TB_GETIMAGELIST, 0, 0));
  int w = 0, h = 0;
  ImageList_GetIconSize (images, &w, &h);
  int hot = int (SendMessageW (hwnd, TB_GETHOTITEM, 0, 0));
  int count = int (SendMessageW (hwnd, TB_BUTTONCOUNT, 0, 0));
  for (int i = 0; i < count; ++i)
    {
      TBBUTTON b;
      if (!SendMessageW (hwnd, TB_GETBUTTON, i, LPARAM (&b))
          || !SendMessageW (hwnd, TB_GETITEMRECT, i, LPARAM (&r)))
        continue;
      if (hot == i || (b.fsState & (TBSTATE_CHECKED | TBSTATE_PRESSED)))
        FillRect (dc, &r, background (dc, COLOR_BTNHIGHLIGHT));
      ImageList_Draw (images, b.iBitmap, dc, (r.left + r.right - w) / 2, r.top + 2, ILD_TRANSPARENT);
      int len = int (SendMessageW (hwnd, TB_GETBUTTONTEXTW, b.idCommand, 0));
      if (len > 0)
        {
          std::vector<wchar_t> label (len + 1);
          SendMessageW (hwnd, TB_GETBUTTONTEXTW, b.idCommand, LPARAM (label.data ()));
          r.top += h + 2;
          DrawTextW (dc, label.data (), -1, &r, DT_CENTER | DT_SINGLELINE | DT_VCENTER
                     | DT_END_ELLIPSIS | DT_NOPREFIX);
        }
    }
}

using Paint = void (*) (HWND, HDC);

LRESULT CALLBACK
paint_control (HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data)
{
  if (msg == WM_NCDESTROY)
    RemoveWindowSubclass (hwnd, paint_control, id);
  if (msg == WM_ERASEBKGND)
    return 1;
  if ((data == DWORD_PTR (paint_option) || data == DWORD_PTR (paint_spin)
       || data == DWORD_PTR (paint_places))
      && (msg == BM_SETCHECK || msg == BM_SETSTATE || msg == WM_ENABLE
          || msg == WM_MOUSEMOVE || msg == WM_MOUSELEAVE || msg == WM_CAPTURECHANGED
          || msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP || msg == WM_SETFOCUS
          || msg == WM_KILLFOCUS || msg == WM_UPDATEUISTATE))
    {
      LRESULT result = DefSubclassProc (hwnd, msg, wp, lp);
      if (IsWindow (hwnd))
        InvalidateRect (hwnd, nullptr, FALSE);
      return result;
    }
  if (msg != WM_PAINT && msg != WM_PRINTCLIENT)
    return DefSubclassProc (hwnd, msg, wp, lp);
  PAINTSTRUCT ps;
  HDC dc = msg == WM_PAINT ? BeginPaint (hwnd, &ps) : HDC (wp);
  int saved = SaveDC (dc);
  reinterpret_cast<Paint> (data) (hwnd, dc);
  RestoreDC (dc, saved);
  if (msg == WM_PAINT)
    EndPaint (hwnd, &ps);
  return 0;
}

// The shell owns the location combo and draws the folder icons and indents.
// Let it lay out the row, then map the light surface and antialiased text.
LRESULT
draw_location (HWND hwnd, WPARAM wp, DRAWITEMSTRUCT &dis)
{
  const RECT &r = dis.rcItem;
  int w = r.right - r.left, h = r.bottom - r.top;
  if (w <= 0 || h <= 0 || (dis.itemState & ODS_SELECTED))
    return DefSubclassProc (hwnd, WM_DRAWITEM, wp, LPARAM (&dis));
  BITMAPINFO info = {};
  info.bmiHeader.biSize = sizeof (BITMAPINFOHEADER);
  info.bmiHeader.biWidth = w;
  info.bmiHeader.biHeight = -h;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  void *bits;
  HDC dc = CreateCompatibleDC (dis.hDC);
  HBITMAP bmp = CreateDIBSection (dis.hDC, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
  if (!dc || !bmp)
    {
      if (dc) DeleteDC (dc);
      if (bmp) DeleteObject (bmp);
      return DefSubclassProc (hwnd, WM_DRAWITEM, wp, LPARAM (&dis));
    }
  SelectObject (dc, bmp);
  LOGFONTW lf = {};
  GetObjectW (GetCurrentObject (dis.hDC, OBJ_FONT), sizeof lf, &lf);
  lf.lfQuality = ANTIALIASED_QUALITY;
  HFONT font = CreateFontIndirectW (&lf);
  SelectObject (dc, font);
  SetViewportOrgEx (dc, -r.left, -r.top, nullptr);
  FillRect (dc, &r, GetSysColorBrush (COLOR_WINDOW));
  DRAWITEMSTRUCT copy = dis;
  copy.hDC = dc;
  LRESULT result = DefSubclassProc (hwnd, WM_DRAWITEM, wp, LPARAM (&copy));
  GdiFlush ();
  auto pixels = static_cast<DWORD *> (bits);
  for (int i = 0; i < w * h; ++i)
    {
      DWORD c = pixels[i];
      int v = GetRValue (c);
      if (v == GetGValue (c) && v == GetBValue (c))
        {
          int value = 230 - v * 200 / 255;
          pixels[i] = RGB (value, value, value);
        }
    }
  BitBlt (dis.hDC, r.left, r.top, w, h, dc, r.left, r.top, SRCCOPY);
  DeleteDC (dc);
  DeleteObject (bmp);
  if (font) DeleteObject (font);
  return result;
}

LRESULT CALLBACK
dialog_proc (HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR)
{
  if (msg == WM_NCDESTROY)
    RemoveWindowSubclass (hwnd, dialog_proc, id);
  if (msg == WM_DRAWITEM && wp == 0x471 && lp && GetDlgItem (hwnd, 0x461))
    {
      auto &dis = *reinterpret_cast<DRAWITEMSTRUCT *> (lp);
      if (dis.CtlType == ODT_COMBOBOX)
        return draw_location (hwnd, wp, dis);
    }
  if (msg == WM_CTLCOLOREDIT || msg == WM_CTLCOLORLISTBOX
      || msg == WM_CTLCOLORBTN || msg == WM_CTLCOLORDLG || msg == WM_CTLCOLORSTATIC)
    {
      HDC dc = HDC (wp);
      bool field = msg == WM_CTLCOLOREDIT || msg == WM_CTLCOLORLISTBOX
        || (msg == WM_CTLCOLORSTATIC && is_class (HWND (lp), L"Edit"));
      SetTextColor (dc, palette (IsWindowEnabled (HWND (lp)) ? COLOR_WINDOWTEXT : COLOR_GRAYTEXT));
      return LRESULT (background (dc, field ? COLOR_WINDOW : COLOR_BTNFACE));
    }
  if (msg == WM_ERASEBKGND && is_class (hwnd, L"#32770"))
    {
      RECT r;
      GetClientRect (hwnd, &r);
      FillRect (HDC (wp), &r, background (HDC (wp), COLOR_BTNFACE));
      return 1;
    }
  return DefSubclassProc (hwnd, msg, wp, lp);
}

void
theme_dialog (HWND hwnd, bool dark)
{
  BOOL enabled = dark;
  DwmSetWindowAttribute (hwnd, 20, &enabled, sizeof enabled);
  if (dark)
    SetWindowSubclass (hwnd, dialog_proc, 1, 0);
  else
    RemoveWindowSubclass (hwnd, dialog_proc, 1);
}

// Native controls may report CLR_DEFAULT, CLR_NONE or a literal system RGB.
// Remember which one was used, and leave application-defined colors alone.
void
control_color (HWND hwnd, bool dark, UINT get, UINT set, int index, const wchar_t *key)
{
  COLORREF current = COLORREF (SendMessageW (hwnd, get, 0, 0));
  if (dark)
    {
      if (GetPropW (hwnd, key))
        return;
      int kind = current == CLR_DEFAULT ? 1 : current == CLR_NONE ? 2
        : current == GetSysColor (index) ? 3 : 0;
      if (kind && SetPropW (hwnd, key, HANDLE (INT_PTR (kind))))
        SendMessageW (hwnd, set, 0, palette (index));
    }
  else
    {
      INT_PTR kind = INT_PTR (RemovePropW (hwnd, key));
      if (kind && current == palette (index))
        SendMessageW (hwnd, set, 0, kind == 1 ? CLR_DEFAULT
                      : kind == 2 ? CLR_NONE : GetSysColor (index));
    }
}

LRESULT CALLBACK
file_list_proc (HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR)
{
  if (msg == WM_NCDESTROY)
    RemoveWindowSubclass (hwnd, file_list_proc, id);
  if (msg == WM_PAINT || msg == WM_PRINTCLIENT || msg == WM_PRINT)
    {
      // The shell can also change the column through its COM interface.
      int current = int (ListView_GetSelectedColumn (hwnd));
      if (current >= 0)
        ListView_SetSelectedColumn (hwnd, current);
    }
  if (msg == LVM_SETSELECTEDCOLUMN)
    {
      // Keep the shell sort order and arrow, suppress only the pale column tint.
      SetWindowSubclass (hwnd, file_list_proc, id, wp);
      wp = WPARAM (-1);
    }
  if (msg == WM_NOTIFY && lp)
    {
      auto draw = reinterpret_cast<NMCUSTOMDRAW *> (lp);
      if (draw->hdr.code == NM_CUSTOMDRAW && draw->hdr.hwndFrom == ListView_GetHeader (hwnd))
        {
          if (draw->dwDrawStage == CDDS_PREPAINT)
            return CDRF_NOTIFYITEMDRAW;
          if (draw->dwDrawStage == CDDS_ITEMPREPAINT)
            {
              SetTextColor (draw->hdc, palette (COLOR_BTNTEXT));
              return CDRF_NEWFONT;
            }
        }
    }
  return DefSubclassProc (hwnd, msg, wp, lp);
}

void
theme_file_list (HWND hwnd, bool dark)
{
  DWORD_PTR column;
  if (GetWindowSubclass (hwnd, file_list_proc, 1, &column))
    {
      if (!dark)
        {
          RemoveWindowSubclass (hwnd, file_list_proc, 1);
          ListView_SetSelectedColumn (hwnd, column);
        }
    }
  else if (dark)
    {
      column = ListView_GetSelectedColumn (hwnd);
      ListView_SetSelectedColumn (hwnd, -1);
      SetWindowSubclass (hwnd, file_list_proc, 1, column);
    }
}

BOOL CALLBACK
theme_child (HWND hwnd, LPARAM dark)
{
  if (is_class (hwnd, L"#32770"))
    {
      theme_dialog (hwnd, dark != 0);
      return TRUE;
    }
  Paint paint = nullptr;
  const wchar_t *theme = L"DarkMode_Explorer";
  if (is_class (hwnd, TOOLBARCLASSNAMEW) && GetDlgCtrlID (hwnd) == 0x4a0
      && is_class (GetParent (hwnd), L"#32770"))
    paint = paint_places;
  else if (is_class (hwnd, STATUSCLASSNAMEW))
    paint = paint_status;
  else if (is_class (hwnd, UPDOWN_CLASSW))
    paint = paint_spin;
  else if (is_class (hwnd, L"Button"))
    {
      DWORD style = GetWindowLongW (hwnd, GWL_STYLE);
      DWORD type = style & BS_TYPEMASK;
      if (type == BS_GROUPBOX || ((type == BS_RADIOBUTTON || type == BS_AUTORADIOBUTTON)
          && !(style & (BS_PUSHLIKE | BS_ICON | BS_BITMAP))))
        paint = paint_option;
    }
  else if (is_class (hwnd, WC_TABCONTROLW))
    {
      if (is_class (GetParent (hwnd), L"#32770")
          && !(GetWindowLongW (hwnd, GWL_STYLE) & TCS_OWNERDRAWFIXED))
        paint = paint_tabs;
    }
  else if (is_class (hwnd, WC_LISTVIEWW) || is_class (hwnd, L"SysListViewEx32"))
    {
      if (GetDlgCtrlID (GetParent (hwnd)) == 0x461 && GetDlgCtrlID (hwnd) == 1)
        theme_file_list (hwnd, dark != 0);
      control_color (hwnd, dark != 0, LVM_GETBKCOLOR, LVM_SETBKCOLOR,
                     COLOR_WINDOW, L"xyzzy.list.bg");
      control_color (hwnd, dark != 0, LVM_GETTEXTBKCOLOR, LVM_SETTEXTBKCOLOR,
                     COLOR_WINDOW, L"xyzzy.list.textbg");
      control_color (hwnd, dark != 0, LVM_GETTEXTCOLOR, LVM_SETTEXTCOLOR,
                     COLOR_WINDOWTEXT, L"xyzzy.list.fg");
    }
  else if (is_class (hwnd, WC_TREEVIEWW))
    {
      control_color (hwnd, dark != 0, TVM_GETBKCOLOR, TVM_SETBKCOLOR,
                     COLOR_WINDOW, L"xyzzy.tree.bg");
      control_color (hwnd, dark != 0, TVM_GETTEXTCOLOR, TVM_SETTEXTCOLOR,
                     COLOR_WINDOWTEXT, L"xyzzy.tree.fg");
    }
  else if (is_class (hwnd, L"ComboBox"))
    {
      theme = L"DarkMode_CFD";
      if (dark)
        SetWindowSubclass (hwnd, dialog_proc, 1, 0);
      else
        RemoveWindowSubclass (hwnd, dialog_proc, 1);
    }
  else if (is_class (hwnd, WC_HEADERW))
    theme = L"DarkMode_ItemsView";
  else if (!is_class (hwnd, L"Edit") && !is_class (hwnd, L"ListBox")
           && !is_class (hwnd, L"ScrollBar")
           && !is_class (hwnd, TOOLBARCLASSNAMEW) && !is_class (hwnd, TOOLTIPS_CLASSW))
    return TRUE;
  if (paint && dark)
    SetWindowSubclass (hwnd, paint_control, 1, DWORD_PTR (paint));
  else if (paint)
    RemoveWindowSubclass (hwnd, paint_control, 1);
  SetWindowTheme (hwnd, dark ? theme : nullptr, nullptr);
  return TRUE;
}

// These owned top-level windows are outside the child window enumeration.
void
theme_popup (HWND hwnd, bool dark)
{
  if (is_class (hwnd, L"PopupList"))
    theme_editor_scrollbars (hwnd, dark);
  else if (is_class (hwnd, TOOLTIPS_CLASSW))
    theme_child (hwnd, dark);
}

HHOOK dialog_hook;

LRESULT CALLBACK
after_message (int code, WPARAM wp, LPARAM lp)
{
  if (code == HC_ACTION)
    {
      auto &event = *reinterpret_cast<CWPRETSTRUCT *> (lp);
      if (event.message == WM_INITDIALOG && editor_dark_mode () && IsWindow (event.hwnd)
          && is_class (event.hwnd, L"#32770"))
        apply_window_theme (event.hwnd, true);
      else if (event.message == WM_CREATE && event.lResult != -1 && editor_dark_mode ())
        theme_popup (event.hwnd, true);
    }
  return CallNextHookEx (dialog_hook, code, wp, lp);
}
} // namespace

void
refresh_file_view (HWND dialog)
{
  HWND view = GetDlgItem (dialog, 0x461);
  if (view && editor_dark_mode ())
    EnumChildWindows (view, theme_child, TRUE);
}

void
apply_window_theme (HWND hwnd, bool dark)
{
  theme_dialog (hwnd, dark);
  EnumChildWindows (hwnd, theme_child, dark);
  RedrawWindow (hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
}

namespace {
// Windows 10 1903 changed ordinal 135 from AllowDarkModeForApp to
// SetPreferredAppMode. Earlier builds must not be called with the new ABI.
void
menu_theme (bool dark)
{
  HMODULE ux = GetModuleHandleW (L"uxtheme.dll");
  using Version = LONG (WINAPI *) (OSVERSIONINFOW *);
  auto version = reinterpret_cast<Version> (
    GetProcAddress (GetModuleHandleW (L"ntdll.dll"), "RtlGetVersion"));
  OSVERSIONINFOW os = {};
  os.dwOSVersionInfoSize = sizeof os;
  if (!ux || !version || version (&os) || os.dwMajorVersion != 10
      || os.dwBuildNumber < 18362)
    return;
  using Preferred = int (WINAPI *) (int);
  using Flush = void (WINAPI *) ();
  auto preferred = reinterpret_cast<Preferred> (GetProcAddress (ux, MAKEINTRESOURCEA (135)));
  auto flush = reinterpret_cast<Flush> (GetProcAddress (ux, MAKEINTRESOURCEA (136)));
  if (preferred && flush)
    {
      preferred (dark ? 2 : 0); // ForceDark / Default
      flush ();
    }
}

BOOL CALLBACK
update_dialog (HWND hwnd, LPARAM dark)
{
  if (is_class (hwnd, L"#32770"))
    apply_window_theme (hwnd, dark != 0);
  else
    theme_popup (hwnd, dark != 0);
  return TRUE;
}
} // namespace

void
start_ui_theme ()
{
  menu_theme (editor_dark_mode ());
  // Restrict the hook to the editor UI thread. WM_INITDIALOG has finished
  // creating the controls for both resource and Lisp-generated dialogs.
  dialog_hook = SetWindowsHookExW (WH_CALLWNDPROCRET, after_message, nullptr,
                                   GetCurrentThreadId ());
}

void
stop_ui_theme ()
{
  if (dialog_hook)
    UnhookWindowsHookEx (dialog_hook);
  dialog_hook = nullptr;
}

void
refresh_ui_theme (HWND hwnd)
{
  bool dark = editor_dark_mode ();
  menu_theme (dark);
  EnumChildWindows (hwnd, theme_child, dark);
  EnumThreadWindows (GetCurrentThreadId (), update_dialog, dark);
  DrawMenuBar (hwnd);
}

void
theme_toolbar (HWND hwnd)
{
  if (editor_dark_mode ())
    theme_child (hwnd, TRUE);
}

// UAH messages affect only non-client painting. The system still owns menu
// layout, the popup windows, keyboard navigation and command dispatch.
bool
draw_dark_menu (HWND hwnd, UINT msg, LPARAM lp)
{
  constexpr UINT draw_bar = 0x0091, draw_item = 0x0092;
  if ((msg != draw_bar && msg != draw_item) || !lp || !editor_dark_mode ())
    return false;
  struct Menu { HMENU menu; HDC dc; DWORD flags; };
  struct Item { DRAWITEMSTRUCT draw; Menu menu; int position; };
  auto item = reinterpret_cast<const Item *> (lp);
  const Menu &menu = msg == draw_bar ? *reinterpret_cast<const Menu *> (lp) : item->menu;
  if (!menu.dc || !menu.menu || GetMenu (hwnd) != menu.menu)
    return false;
  RECT r;
  UINT state = 0;
  wchar_t text[512];
  if (msg == draw_bar)
    {
      MENUBARINFO bar = {};
      bar.cbSize = sizeof bar;
      RECT window;
      if (!GetMenuBarInfo (hwnd, OBJID_MENU, 0, &bar) || !GetWindowRect (hwnd, &window))
        return false;
      r = bar.rcBar;
      OffsetRect (&r, -window.left, -window.top);
      ++r.bottom;
    }
  else
    {
      if (!GetMenuStringW (menu.menu, item->position, text, 512, MF_BYPOSITION))
        return false;
      state = item->draw.itemState;
      r = item->draw.rcItem;
    }
  int saved = SaveDC (menu.dc);
  FillRect (menu.dc, &r, background (menu.dc, state & (ODS_HOTLIGHT | ODS_SELECTED)
                                    ? COLOR_BTNHIGHLIGHT : COLOR_BTNFACE));
  if (msg == draw_item)
    {
      SetBkMode (menu.dc, TRANSPARENT);
      SetTextColor (menu.dc, palette (state & (ODS_DISABLED | ODS_GRAYED)
                                      ? COLOR_GRAYTEXT : COLOR_BTNTEXT));
      DrawTextW (menu.dc, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE
                 | ((state & ODS_NOACCEL) ? DT_HIDEPREFIX : 0));
    }
  RestoreDC (menu.dc, saved);
  return true;
}

// Editor scrollbars are non-client WS_HSCROLL/WS_VSCROLL parts of each
// split window, not separate ScrollBar controls.
void
theme_editor_scrollbars (HWND hwnd, bool dark)
{
  if (hwnd)
    {
      SetWindowTheme (hwnd, dark ? L"DarkMode_Explorer" : nullptr, nullptr);
      RedrawWindow (hwnd, nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE);
    }
}
