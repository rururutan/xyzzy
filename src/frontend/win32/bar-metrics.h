#pragma once

// All dimensions are derived from the 96 DPI design, never from the last
// monitor. Tab widths stored by Lisp remain in the same logical units.
struct BarMetrics
{
  int dpi;
  explicit BarMetrics (int value = 96) : dpi (value > 0 ? value : 96) {}
  int px (int logical) const {return MulDiv (logical, dpi, 96);}
  int logical (int pixels) const {return MulDiv (pixels, 96, dpi);}
  int function_height (int text) const {return text + px (10);}
  int popup_height () const {return px (200);}
  int tab_height () const {return px (22);}
  int ruler_height () const {return px (13);}

  HFONT create_font (int angle, bool ruler) const
  {
    LOGFONTW lf = {};
    lf.lfHeight = px (12);
    lf.lfEscapement = angle;
    if (!ruler)
      lf.lfCharSet = SHIFTJIS_CHARSET;
    lstrcpyW (lf.lfFaceName, ruler ? L"Arial" : L"Yu Gothic UI");
    return CreateFontIndirectW (&lf);
  }
};
