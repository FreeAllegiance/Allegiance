#ifndef BASEWINDOWS_H
#define BASEWINDOWS_H

constexpr bool c_bBaseWindows = true;

enum class BaseWindow { None, Teams, Investments };

inline BaseWindow LargeBaseWindow(bool live, bool setup, bool teleport, bool teams, bool teamLarge,
                                  bool invest, bool investLarge, bool on = c_bBaseWindows);
inline bool BaseWindowShown(BaseWindow active, bool teams);

inline BaseWindow LargeBaseWindow(bool live, bool setup, bool teleport, bool teams, bool teamLarge,
                                  bool invest, bool investLarge, bool on)
{
  if (!on || !live || setup || teleport)
    return BaseWindow::None;
  if (teams)
    return teamLarge ? BaseWindow::Teams : BaseWindow::None;
  return invest && investLarge ? BaseWindow::Investments : BaseWindow::None;
}

inline bool BaseWindowShown(BaseWindow active, bool teams)
{
  return active == (teams ? BaseWindow::Teams : BaseWindow::Investments);
}

#endif
