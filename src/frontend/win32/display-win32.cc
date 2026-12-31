#include <windows.h>
#include <dwmapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include "display-win32.h"
#include "emoji.h"
#include <wincodec.h>

static bool
read_dark_mode ()
{
  HIGHCONTRASTW hc = { sizeof hc };
  if (!SystemParametersInfoW (SPI_GETHIGHCONTRAST, sizeof hc, &hc, 0)
      || (hc.dwFlags & HCF_HIGHCONTRASTON))
    return false;
  DWORD light = 1, size = sizeof light;
  return RegGetValueW (HKEY_CURRENT_USER,
                       L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                       L"AppsUseLightTheme", RRF_RT_REG_DWORD, 0, &light, &size)
    == ERROR_SUCCESS && !light;
}

static bool &
dark_setting ()
{
  static bool dark_mode = read_dark_mode ();
  return dark_mode;
}

bool
editor_dark_mode ()
{
  return dark_setting ();
}

bool
update_display_theme (HWND hwnd, bool initial)
{
  bool &dark_mode = dark_setting ();
  BOOL dark = read_dark_mode ();
  bool changed = (dark != FALSE) != dark_mode;
  if (initial || changed)
    DwmSetWindowAttribute (hwnd, 20, &dark, sizeof dark);
  dark_mode = dark;
  return changed;
}

// The UI thread owns the target. BindDC resets its origin to each emoji cell.
struct emoji_renderer
{
  ID2D1Factory *factory = nullptr;
  IDWriteFactory *write = nullptr;
  ID2D1DCRenderTarget *target = nullptr;
  ID2D1SolidColorBrush *brush = nullptr;
  IDWriteTextFormat *format = nullptr;
  float em = 0;
  ID2D1Bitmap *flags = nullptr;

  // Decode the embedded 16-column Twemoji sheet once per render target.
  bool load_flags ()
  {
    if (flags)
      return true;
    HRSRC res = FindResourceW (nullptr, L"XYZ_EMOJI_FLAGS", MAKEINTRESOURCEW (10));
    if (!res)
      return false;
    BYTE *data = static_cast<BYTE *> (LockResource (LoadResource (nullptr, res)));
    if (!data)
      return false;
    IWICImagingFactory *wic = nullptr;
    IWICStream *stream = nullptr;
    IWICBitmapDecoder *decoder = nullptr;
    IWICBitmapFrameDecode *frame = nullptr;
    IWICFormatConverter *pixels = nullptr;
    if (SUCCEEDED (CoCreateInstance (CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                     IID_PPV_ARGS (&wic)))
        && SUCCEEDED (wic->CreateStream (&stream))
        && SUCCEEDED (stream->InitializeFromMemory (data, SizeofResource (nullptr, res)))
        && SUCCEEDED (wic->CreateDecoderFromStream (stream, nullptr, WICDecodeMetadataCacheOnLoad,
                                                     &decoder))
        && SUCCEEDED (decoder->GetFrame (0, &frame))
        && SUCCEEDED (wic->CreateFormatConverter (&pixels))
        && SUCCEEDED (pixels->Initialize (frame, GUID_WICPixelFormat32bppPBGRA,
                                         WICBitmapDitherTypeNone, nullptr, 0,
                                         WICBitmapPaletteTypeCustom)))
      {
        D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties (
          D2D1::PixelFormat (DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
        target->CreateBitmapFromWicBitmap (pixels, &props, &flags);
      }
    if (pixels) pixels->Release ();
    if (frame) frame->Release ();
    if (decoder) decoder->Release ();
    if (stream) stream->Release ();
    if (wic) wic->Release ();
    return flags != nullptr;
  }

  emoji_renderer ()
  {
    D2D1CreateFactory (D2D1_FACTORY_TYPE_SINGLE_THREADED, &factory);
    DWriteCreateFactory (DWRITE_FACTORY_TYPE_SHARED, __uuidof (IDWriteFactory),
                         reinterpret_cast<IUnknown **> (&write));
  }

  void reset ()
  {
    if (flags) flags->Release ();
    flags = nullptr;
    if (brush) brush->Release ();
    if (target) target->Release ();
    brush = nullptr;
    target = nullptr;
  }

  ~emoji_renderer ()
  {
    reset ();
    if (format) format->Release ();
    if (write) write->Release ();
    if (factory) factory->Release ();
  }

  static D2D1_COLOR_F color (COLORREF c)
  {
    return D2D1::ColorF (GetRValue (c) / 255.f, GetGValue (c) / 255.f,
                         GetBValue (c) / 255.f);
  }

  bool draw (HDC dc, RECT cell, const RECT *clip, const wchar_t *text, int length, unsigned flag)
  {
    RECT visible = cell;
    if (clip && !IntersectRect (&visible, &cell, clip))
      return true;
    if (!factory || !write)
      return false;
    if (!target)
      {
        auto props = D2D1::RenderTargetProperties (
          D2D1_RENDER_TARGET_TYPE_DEFAULT,
          D2D1::PixelFormat (DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
          96, 96);
        if (FAILED (factory->CreateDCRenderTarget (&props, &target)))
          return false;
      }
    if (FAILED (target->BindDC (dc, &visible)))
      return false;
    if (!brush && FAILED (target->CreateSolidColorBrush (color (0), &brush)))
      return false;
    brush->SetColor (color (GetTextColor (dc)));
    LONG w = cell.right - cell.left, h = cell.bottom - cell.top;
    float size = (w < h ? w : h) * 0.8f;
    if (!format || size != em)
      {
        if (format) format->Release ();
        format = nullptr;
        if (FAILED (write->CreateTextFormat (L"Segoe UI Emoji", nullptr,
                     DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                     DWRITE_FONT_STRETCH_NORMAL, size, L"ja-JP", &format)))
          return false;
        em = size;
        format->SetTextAlignment (DWRITE_TEXT_ALIGNMENT_CENTER);
        format->SetParagraphAlignment (DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        format->SetWordWrapping (DWRITE_WORD_WRAPPING_NO_WRAP);
      }
    bool bitmap = flag && load_flags ();
    target->BeginDraw ();
    target->Clear (color (GetBkColor (dc)));
    float left = float (cell.left - visible.left), top = float (cell.top - visible.top);
    if (bitmap)
      {
        float sx = float ((flag - 1) % 16 * 72), sy = float ((flag - 1) / 16 * 72);
        float x = left + (w - size) / 2, y = top + (h - size) / 2;
        target->DrawBitmap (flags, D2D1::RectF (x, y, x + size, y + size), 1,
                            D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,
                            D2D1::RectF (sx, sy, sx + 72, sy + 72));
      }
    else
      target->DrawText (text, length, format, D2D1::RectF (left, top, left + w, top + h),
                        brush, D2D1_DRAW_TEXT_OPTIONS (4));
    if (SUCCEEDED (target->EndDraw ()))
      return true;
    reset ();
    return false;
  }
};

void
draw_cell_text (HDC dc, int x, int y, int ox, int oy, UINT flags,
                const RECT *clip, const wchar_t *text, int n, const INT *dx)
{
  // Keep the usual single GDI call for runs without emoji. The transparent
  // bold pass must not overprint a color glyph with a missing-glyph box.
  if (!clip)
    {
      ExtTextOutW (dc, x + ox, y + oy, flags, clip, text, n, dx);
      return;
    }
  int start = 0, advance = 0;
  for (int i = 0; i < n; ++i)
    {
      unsigned cp = text[i];
      int length = 1;
      if (cp >= 0xd800 && cp <= 0xdbff && i + 1 < n
          && text[i + 1] >= 0xdc00 && text[i + 1] <= 0xdfff)
        {
          cp = 0x10000 + ((cp - 0xd800) << 10) + text[i + 1] - 0xdc00;
          length = 2;
        }
      int end = i + length;
      while (end < n && !dx[end] && end - i < emoji_max_units)
        ++end;
      unsigned id = end > i + length ? emoji_match (text + i, text + end) : 0;
      if (emoji_text_style (id) || (!id && !emoji_cell (cp)))
        {
          i = end - 1;
          continue;
        }
      length = end - i;
      if (!start && (flags & ETO_OPAQUE))
        ExtTextOutW (dc, x, y, flags, clip, L"", 0, nullptr);
      if (i > start)
        ExtTextOutW (dc, x + advance + ox, y + oy, flags & ~ETO_OPAQUE,
                     clip, text + start, i - start, dx + start);
      for (; start < i; ++start)
        advance += dx[start];
      int width = 0;
      for (int j = 0; j < length; ++j)
        width += dx[i + j];
      if (flags & ETO_OPAQUE)
        {
          static emoji_renderer renderer;
          RECT cell = { x + advance, y, x + advance + width, clip->bottom };
          if (!renderer.draw (dc, cell, clip, text + i, length, emoji_flag (id)))
            ExtTextOutW (dc, cell.left + ox, y + oy, flags & ~ETO_OPAQUE,
                         clip, text + i, length, dx + i);
        }
      advance += width;
      start = i + length;
      i = start - 1;
    }
  if (!start || start < n)
    ExtTextOutW (dc, x + advance + ox, y + oy, start ? flags & ~ETO_OPAQUE : flags,
                 clip, text + start, n - start, n ? dx + start : nullptr);
}
