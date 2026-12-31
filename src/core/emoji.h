#pragma once
#include "eaw.h"

// IDs are immutable trie offsets shared by glyphs and terminal cells.
// Zero represents an ordinary code point. A terminal may hold a prefix
// while a ZWJ sequence is arriving one code point at a time.
enum { emoji_max_points = 16, emoji_max_units = 2 * emoji_max_points };
unsigned emoji_step (unsigned id, unsigned cp);
unsigned emoji_depth (unsigned id);
unsigned emoji_flag (unsigned id);
bool emoji_complete (unsigned id);
bool emoji_text_style (unsigned id);
int emoji_unpack (unsigned id, unsigned *points);

inline unsigned
emoji_start (unsigned cp)
{
  return (cp < 0xa9 && cp != '#' && cp != '*' && (cp < '0' || cp > '9'))
         || (cp >= 0x3300 && cp < 0x1f000) || cp > 0x1faff
         ? 0 : emoji_step (0, cp);
}

inline int
emoji_width (unsigned cp, unsigned id, int ambiguous = 1)
{
  return id && emoji_complete (id) && !emoji_text_style (id)
         ? 2 : unicode_width_ex (cp, ambiguous);
}

template<class T> inline int
emoji_utf16 (unsigned id, T *out)
{
  unsigned points[emoji_max_points];
  int count = emoji_unpack (id, points), n = 0;
  for (int i = 0; i < count; i++)
    {
      unsigned cp = points[i];
      if (cp >= 0x10000)
        {
          out[n++] = T (0xd800 + ((cp - 0x10000) >> 10));
          cp = 0xdc00 + (cp & 1023);
        }
      out[n++] = T (cp);
    }
  return n;
}

// Longest complete match, so a valid shorter emoji survives a broken suffix.
template<class T> inline unsigned
emoji_match (const T *p, const T *end)
{
  unsigned best = 0, node = 0;
  while (p < end)
    {
      unsigned cp = *p++;
      if (cp >= 0xd800 && cp < 0xdc00 && p < end && *p >= 0xdc00 && *p < 0xe000)
        cp = 0x10000 + ((cp - 0xd800) << 10) + (*p++ - 0xdc00);
      node = node ? emoji_step (node, cp) : emoji_start (cp);
      if (!node)
        break;
      if (emoji_complete (node))
        best = node;
    }
  return best;
}
