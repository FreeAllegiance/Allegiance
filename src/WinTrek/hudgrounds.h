#ifndef _hudgrounds_h_
#define _hudgrounds_h_

//////////////////////////////////////////////////////////////////////////////
//
// How much of space shows through the panels of the HUD, each by itself. The
// rules are in src/Inc/hudground.h, and the player changes it in a window of
// its own (Escape menu, Graphics, Transparency). A script reads its part's
// number with Artwork/global/ground.lua. A panel is painted again when its
// number changes, and never because of it otherwise.
//
//////////////////////////////////////////////////////////////////////////////

#include <cardlook.h>
#include <gameoption.h>
#include <hudground.h>
#include <hudtable.h>
#include "scriptvalue.h"
#include <resetline.h>
#include <resetdisplay.h>
#include <resetpage.h>
#include <GameScreen.h>

constexpr bool c_bGroupReset = c_bResetLines && c_bResetDisplay && c_bResetPage;
enum class ResetOrder { Ordinary, Screen, Colors, Home };
using ResetWriter = std::function<void(double)>;

struct ResetLine
{
    ResetStart start;
    std::function<double()> read;
    ResetWriter write;
    ResetOrder order = ResetOrder::Ordinary;
    bool places = false, second = false;
    std::function<ResetWriter()> remember;
    std::function<bool()> allowed, masked;
};

struct ResetChange
{
    ResetWriter write;
    double value;
    ResetOrder order = ResetOrder::Ordinary;
    std::function<bool()> allowed;
    std::function<bool()> keys;
};
using ResetUndo = std::vector<ResetChange>;

namespace HudGrounds {
    std::vector<int> GetPercents();
    void SetGround(int ground, int percent);
    void SetAll(int percent);
    ResetWriter RememberGrounds();
    ResetWriter RememberPlaces();
    void ResetPlaces(double);
}

// Carried in a None option, taken out before the menu makes its rows.
struct ResetLines
{
    std::map<int, ResetLine> lines;
    ResetUndo* undo = nullptr;
    std::function<bool(ResetChange&, ResetChange&)> prepareKeys;
    void operator()() const {}
};

// "Ground map" and the others: 1 for a ground as it was drawn, and less while space shows through it
void AddHudGroundsTo(std::map<std::string, std::shared_ptr<Exposer>>& map);

GameOption MakeGroundSlider(int ground, bool works);

class HudPart;
TRef<IPopup> CreateHudTablePopup(UiEngine& uiEngine, const std::vector<TRef<HudPart>>& parts, bool bModernStyle, bool bLiveHangar,
    GameOption target, GameOption bars, std::function<void(HudPart*)> fnCard, std::function<void()> fnBack,
    std::function<void(int)> fnStyleAndReopen);

TRef<IPopup> CreateHudCardPopup(UiEngine& uiEngine, HudPart* ppart, const std::string& name, HudScreen screen, bool bLiveHangar,
    std::function<GameOption(int)> fnStyle, std::function<void(int, int)> fnSetStyle, GameOption target, GameOption bars, std::function<void()> fnAll);

// The window with the sliders. Null if its script failed. bModernStyle is "HUD style": the older ones have no ground to see through. bLiveHangar is
// whether the hangar shows the sector
TRef<IPopup> CreateTransparencyPopup(UiEngine& uiEngine, bool bModernStyle, bool bLiveHangar, ResetUndo* undo = nullptr);

// While it is open, the messages that come and go show an example, so that the player sees what the slider does
bool IsTransparencyOpen();
bool IsHudSettingsOpen();

#endif
