#include <windows.h>
#include <commctrl.h>
#include "toolbar-dpi.h"

static HIMAGELIST
scaled_images (HBITMAP strip, int w, int h, COLORREF mask)
{
  BITMAP bm;
  if (!GetObjectW (strip, sizeof bm, &bm) || bm.bmWidth < 16 || bm.bmHeight < 15)
    return nullptr;
  int count = bm.bmWidth / 16;
  HDC screen = GetDC (nullptr);
  HDC src = CreateCompatibleDC (screen), dst = CreateCompatibleDC (screen);
  HBITMAP scaled = CreateCompatibleBitmap (screen, w * count, h);
  ReleaseDC (nullptr, screen);
  HIMAGELIST result = nullptr;
  if (src && dst && scaled)
    {
      HGDIOBJ original = SelectObject (src, strip);
      HGDIOBJ previous = SelectObject (dst, scaled);
      // Keep sprite boundaries and the exact transparency key at fractional DPI.
      SetStretchBltMode (dst, COLORONCOLOR);
      int i = 0;
      for (; i < count; ++i)
        if (!StretchBlt (dst, i * w, 0, w, h, src, i * 16, 0, 16, 15, SRCCOPY))
          break;
      SelectObject (src, original);
      SelectObject (dst, previous);
      if (i == count)
        {
          result = ImageList_Create (w, h, ILC_COLOR24 | ILC_MASK, count, 1);
          if (result && ImageList_AddMasked (result, scaled, mask) < 0)
            {
              ImageList_Destroy (result);
              result = nullptr;
            }
        }
    }
  if (scaled) DeleteObject (scaled);
  if (src) DeleteDC (src);
  if (dst) DeleteDC (dst);
  return result;
}

bool
resize_toolbar (HWND bar, HBITMAP strip, int dpi, COLORREF mask, HIMAGELIST &images)
{
  int w = MulDiv (16, dpi, 96), h = MulDiv (15, dpi, 96);
  int bw = MulDiv (23, dpi, 96), bh = MulDiv (22, dpi, 96);
  HIMAGELIST next = scaled_images (strip, w, h, mask);
  if (!next)
    return false;

  SendMessageW (bar, TB_SETIMAGELIST, 0, LPARAM (next));
  if (images)
    ImageList_Destroy (images);
  images = next;
  SendMessageW (bar, TB_SETPADDING, 0, MAKELPARAM (bw - w, bh - h));
  SendMessageW (bar, TB_SETBUTTONSIZE, 0, MAKELPARAM (bw, bh));
  int count = int (SendMessageW (bar, TB_BUTTONCOUNT, 0, 0));
  for (int i = 0; i < count; ++i)
    {
      TBBUTTON button;
      if (SendMessageW (bar, TB_GETBUTTON, i, LPARAM (&button))
          && (button.fsStyle & TBSTYLE_SEP))
        {
          TBBUTTONINFOW info = {};
          info.cbSize = sizeof info;
          info.dwMask = TBIF_BYINDEX | TBIF_SIZE | TBIF_IMAGE;
          info.iImage = MulDiv (8, dpi, 96);
          info.cx = WORD (MulDiv (8, dpi, 96));
          SendMessageW (bar, TB_SETBUTTONINFOW, i, LPARAM (&info));
        }
    }
  InvalidateRect (bar, nullptr, TRUE);
  return true;
}
