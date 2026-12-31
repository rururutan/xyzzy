#include "stdafx.h"
#include "eaw.h"
#include "width-data.h"

static unsigned
properties (unsigned cp)
{
  unsigned lo = 0, hi = sizeof width_ranges / sizeof width_ranges[0];
  while (lo < hi)
    {
      unsigned mid = (lo + hi) / 2;
      const auto &r = width_ranges[mid];
      if (cp < r.first)
        hi = mid;
      else if (cp > r.last)
        lo = mid + 1;
      else
        return r.flags;
    }
  return 0;
}

bool
emoji_selector (unsigned cp, unsigned next)
{
  return (next == 0xfe0e || next == 0xfe0f) && (properties (cp) & UcdEmojiVariant);
}

bool
emoji_cell (unsigned cp, unsigned next)
{
  if (cp < 0x80 && next != 0xfe0f)
    return false;
  unsigned f = properties (cp);
  if ((f & UcdEmojiVariant) && next == 0xfe0e)
    return false;
  return !(f & UcdMark) && ((f & UcdEmojiDefault)
                            || ((f & UcdEmojiVariant) && next == 0xfe0f));
}

int
unicode_cell_width (unsigned cp, unsigned next, int ambiguous_is_wide)
{
  if (cp < 0x80 && next != 0xfe0f)
    return 1;
  unsigned f = properties (cp);
  if ((f & UcdMark) || (cp >= 0x200b && cp <= 0x200f) || cp == 0xfeff
      || cp == 0x2060 || (cp >= 0xe0020 && cp <= 0xe007f))
    return 0;
  if ((f & UcdWide) || ((f & UcdEmojiVariant) && next == 0xfe0f))
    return 2;
  return ambiguous_is_wide && (f & UcdAmbiguous) && !(f & UcdPrivate) ? 2 : 1;
}

int
unicode_width_ex (unsigned cp, int ambiguous_is_wide)
{
  return unicode_cell_width (cp, 0, ambiguous_is_wide);
}

int
unicode_width (unsigned cp)
{
  return unicode_cell_width (cp, 0);
}
