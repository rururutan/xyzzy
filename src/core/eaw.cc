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

#include "emoji.h"

struct EmojiNode
{
  unsigned cp;
  unsigned short parent, first, count;
  unsigned char depth, complete;
  unsigned short flag;
};
#include "emoji-data.h"

unsigned
emoji_step (unsigned id, unsigned cp)
{
  const EmojiNode &node = emoji_nodes[id];
  unsigned lo = node.first, hi = lo + node.count;
  while (lo < hi)
    {
      unsigned mid = (lo + hi) / 2;
      if (cp < emoji_nodes[mid].cp)
        hi = mid;
      else if (cp > emoji_nodes[mid].cp)
        lo = mid + 1;
      else
        return mid;
    }
  return 0;
}

unsigned emoji_depth (unsigned id) { return id ? emoji_nodes[id].depth : 1; }
unsigned emoji_flag (unsigned id) { return emoji_nodes[id].flag; }
bool emoji_complete (unsigned id) { return emoji_nodes[id].complete != 0; }
bool emoji_text_style (unsigned id) { return emoji_nodes[id].cp == 0xfe0e; }

int
emoji_unpack (unsigned id, unsigned *points)
{
  int count = emoji_nodes[id].depth;
  for (int i = count; i > 0; id = emoji_nodes[id].parent)
    points[--i] = emoji_nodes[id].cp;
  return count;
}
