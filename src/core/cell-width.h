#pragma once
#include "eaw.h"

// Chunk boundaries never split a surrogate pair, but can precede VS15/VS16.
struct DisplayChar
{
  unsigned cp, next;
  int units;

  DisplayChar (const Chunk *chunk, const Char *p) : cp (*p++), units (1)
  {
    const Char *end = chunk->c_text + chunk->c_used;
    if (is_high_surrogate (cp) && p < end && is_low_surrogate (*p))
      {
        cp = 0x10000 + ((cp - 0xd800) << 10) + (*p++ - 0xdc00);
        units++;
      }
    next = p < end ? *p : chunk->c_next && chunk->c_next->c_used
                          ? chunk->c_next->c_text[0] : 0;
  }

  explicit DisplayChar (const Point &p)
    : DisplayChar (p.p_chunk, p.p_chunk->c_text + p.p_offset) {}

  int width () const { return unicode_cell_width (cp, next); }
  int columns (long col, int tab) const
    { return cp == '\t' ? tab - col % tab : width (); }
  bool has_selector () const { return emoji_selector (cp, next); }
};
