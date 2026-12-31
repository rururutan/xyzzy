#pragma once
#include "emoji.h"

// A surrogate pair stays in one chunk. An emoji sequence may span chunks.
struct DisplayChar
{
  unsigned cp, sequence;
  Chunk *last;
  const Char *end;

  static unsigned read (const Chunk *chunk, const Char *&p)
  {
    unsigned c = *p++;
    if (is_high_surrogate (c) && p < chunk->c_text + chunk->c_used
        && is_low_surrogate (*p))
      c = 0x10000 + ((c - 0xd800) << 10) + (*p++ - 0xdc00);
    return c;
  }

  DisplayChar (Chunk *chunk, const Char *p, long limit = emoji_max_points)
    : cp (read (chunk, p)), sequence (0), last (chunk), end (p)
  {
    unsigned node = emoji_start (cp);
    while (node && --limit > 0)
      {
        if (p == chunk->c_text + chunk->c_used)
          {
            chunk = chunk->c_next;
            if (!chunk || !chunk->c_used)
              break;
            p = chunk->c_text;
          }
        node = emoji_step (node, read (chunk, p));
        if (emoji_complete (node))
          {
            sequence = node;
            end = p;
            last = chunk;
          }
      }
  }

  explicit DisplayChar (const Point &p)
    : DisplayChar (p.p_chunk, p.p_chunk->c_text + p.p_offset) {}

  int count () const { return emoji_depth (sequence); }
  int width () const { return emoji_width (cp, sequence); }
  int columns (long col, int tab) const
    { return cp == '\t' ? tab - col % tab : width (); }

  void advance (Point &p) const
  {
    p.p_point += count ();
    p.p_chunk = last;
    p.p_offset = int (end - last->c_text);
    if (p.p_offset == last->c_used && last->c_next)
      {
        p.p_chunk = last->c_next;
        p.p_offset = 0;
      }
  }
};
