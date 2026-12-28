#ifndef CARDFADE_H
#define CARDFADE_H

constexpr bool c_bCardFade = true;
constexpr int c_cardFadeMs = 200;

inline bool NearHudPart(float x, float y, float left, float top, float width, float height, float scale)
{
  const float pad = 40 * scale;
  return width > 0 && height > 0 &&
    x >= left - pad && x <= left + width + pad &&
    y >= top - pad && y <= top + height + pad;
}

inline float HudHandleAlpha(bool pointer, bool nearPart, bool held, bool fade, int awayMs, bool enabled = c_bCardFade)
{
  if (!pointer)
    return 0;
  if (!enabled || !fade || nearPart || held || awayMs <= 0)
    return 1;
  return awayMs >= c_cardFadeMs ? 0.0f : 1.0f - (float)awayMs / c_cardFadeMs;
}

#endif
