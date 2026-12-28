#ifndef _HUDCARD_H_
#define _HUDCARD_H_

#include <algorithm>

constexpr bool c_bPartCard = true;

struct CardBox { float x, y, width, height; };

inline CardBox PlaceHudCard(CardBox part, float width, float height)
{
  if (width <= 0 || height <= 0)
    return {};
  const float scale = std::min(width / 1920, height / 1080);
  const float w = 400 * scale, h = 520 * scale, gap = 20 * scale;
  const float right = width - part.x - part.width;
  const bool useRight = right >= w + gap || (part.x < w + gap && right >= part.x);
  const float x = useRight ? part.x + part.width + gap : part.x - gap - w;
  return { std::max(0.0f, std::min(x, width - w)), std::max(0.0f, std::min(part.y, height - h)), w, h };
}

inline int CardSizePercent(int button)
{
  return button == 0 ? 75 : button == 2 ? 125 : 100;
}

inline int CardSizeButton(int percent)
{
  for (int i = 0; i < 3; ++i)
    if (CardSizePercent(i) == percent)
      return i;
  return -1;
}

inline bool CanOpenHudCard(bool shown, bool older, bool dragging, bool busy, bool enabled = c_bPartCard)
{
  return enabled && shown && !older && !dragging && !busy;
}

#endif
