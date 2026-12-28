#include "pch.h"
#include "hudgrounds.h"
#include <hudkeep.h>
#include <hudrows.h>
#include "hudparts.h"
#include "flighttarget.h"
#include "flightmapbox.h"
#include "flightlists.h"
#include "scriptpopup.h"
#include "optionrows.h"

void AddInvestCard(ScriptValues& values, ScriptActions& actions, std::function<bool()> current); // investpanel.cpp

namespace {
    struct Ground
    {
        int percent = 0;
        TRef<SimpleModifiableValue<float>> pfShare;
    };

    Ground& GetGround(int ground)
    {
        static Ground s_grounds[(int)HudGround::Count];
        Ground& result = s_grounds[ground];
        if (!result.pfShare) {
            result.percent = ReadHudTransparency(GetConfiguration()->GetIntValue(c_hudGrounds[ground].szSetting, 0));
            result.pfShare = new SimpleModifiableValue<float>(GetHudGroundShare(result.percent));
        }
        return result;
    }
}

namespace HudGrounds {
    void ResetPlaces(double)
    {
        const int lines = GetWindow()->GetChatLines();
        HudPart::PutAllBack();
        GetWindow()->ShowChatLines(lines, true);
    }

    ResetWriter RememberPlaces()
    {
        const auto keys = ResetPlaceKeys(GetConfiguration()->GetStringValue("HudPlaces_names", ""));
        std::map<std::string, std::string> texts;
        std::map<std::string, int> numbers;
        const float bars = GetHudMiddleSize(HudMiddle::RoundBars), aim = GetHudMiddleSize(HudMiddle::AimingMark);
        bool changed = bars != 1 || aim != 1;
        auto text = [&](const std::string& key) {
            texts[key] = GetConfiguration()->GetStringValue(key, "");
            changed |= !texts[key].empty();
        };
        auto number = [&](const std::string& key) {
            numbers[key] = GetConfiguration()->GetIntValue(key, 0);
            changed |= numbers[key] != 0;
        };
        for (size_t i = 0; i < keys.size(); ++i) {
            const auto& key = keys[i];
            const int screen = (int)(i / (keys.size() / 3));
            const auto part = key.substr(key.find('_') + 1);
            text(key);
            if (part == "order") continue;
            text(key + "_want");
            if (HasPlace(part, screen)) number(OffKey(key));
            if (c_bCardFade) number(key + "_fade");
            // Same parts as HasSizeMarker in hudparts.cpp.
            if ((c_bFlightChatBox && (part == "news" || (part == "chat" && screen == 0))) ||
                (c_bFlightTarget && (part == "target" || part == "tips")) ||
                (c_bFlightMapBox && part == "map") || (c_bFlightLists && (part == "weapons" || part == "cargo")))
                text(key + "_new");
        }
        if (!changed) return {};
        return [=](double) {
            ResetPlaces(0);
            for (const auto& entry : texts)
                GetConfiguration()->SetStringValue(entry.first, entry.second);
            for (const auto& entry : numbers)
                GetConfiguration()->SetIntValue(entry.first, entry.second);
            SetHudMiddleSize(HudMiddle::RoundBars, bars);
            SetHudMiddleSize(HudMiddle::AimingMark, aim);
        };
    }

    void SetGround(int ground, int percent)
    {
        Ground& changed = GetGround(ground);
        if (changed.percent == percent)
            return;
        changed.percent = percent;
        GetConfiguration()->SetIntValue(c_hudGrounds[ground].szSetting, percent);
        changed.pfShare->SetValue(GetHudGroundShare(percent));
    }

    std::vector<int> GetPercents()
    {
        std::vector<int> percents;
        for (int i = 0; i < (int)HudGround::Count; ++i)
            percents.push_back(GetGround(i).percent);
        return percents;
    }

    void SetAll(int percent)
    {
        for (int i = 0; i < (int)HudGround::Count; ++i)
            SetGround(i, percent);
    }

    ResetWriter RememberGrounds()
    {
        return [before = GetPercents()](double) {
            for (int i = 0; i < (int)before.size(); ++i)
                SetGround(i, before[i]);
        };
    }
}

using namespace HudGrounds;

namespace {
    std::string GetPercentText(int percent)
    {
        return std::to_string(percent) + "%";
    }

    int GetPercent(float slider)
    {
        if (c_bCardLook)
            return CardTransparency(slider);
        return ReadHudTransparency((int)floorf(slider * 100.0f + 0.5f));
    }

    bool GroundWorks(int ground, bool bModernStyle, bool bLiveHangar)
    {
        const HudStylePart part = c_hudGrounds[ground].stylePart;
        const int look = part == HudStylePart::Count ? hudModern : GetWindow()->GetPartStyle(part);
        return HasHudGround((HudGround)ground, bModernStyle, look, bLiveHangar);
    }

    bool g_bOpen = false;
    bool g_bHudSettingsOpen = false;
}

GameOption MakeGroundSlider(int ground, bool works)
{
    GameOption option = MakeSlider("", c_hudGrounds[ground].szName, "",
        [ground]() { return GetGround(ground).percent / 100.0f; },
        [ground](float value) { SetGround(ground, GetPercent(value)); });
    option.fnText = [ground]() { return GetPercentText(GetGround(ground).percent); };
    if (!works) {
        option.kind = OptionKind::Gray;
        option.fnText = [ground]() { return std::string(ground == (int)HudGround::Hangar ? "Other view" : "Older look"); };
    }
    return option;
}

void AddHudGroundsTo(std::map<std::string, std::shared_ptr<Exposer>>& map)
{
    for (int i = 0; i < (int)HudGround::Count; ++i)
        map[std::string("Ground ") + c_hudGrounds[i].szValue] = Expose<float>(GetGround(i).pfShare);
}

bool IsHudSettingsOpen()
{
    return g_bHudSettingsOpen;
}

bool IsTransparencyOpen()
{
    return g_bOpen;
}

//////////////////////////////////////////////////////////////////////////////
//
// The window: small and at the left, without a shade over the rest, so that
// the player sees the panels change behind it
//
//////////////////////////////////////////////////////////////////////////////

class TransparencyPopup : public NewPanelPopup
{
private:
    OptionRows  m_options;
    FrameLoop   m_frames;

    std::vector<ScriptText> m_back;

    bool Changed(int row, const std::vector<int>& now) const
    {
        return m_options.GetOptions()[row].kind == OptionKind::Slider &&
            (row == 0 ? AnyGroundChanged(now) : now[row - 1] != 0);
    }

    void RefreshBack()
    {
        if (m_back.empty())
            return;
        const auto now = GetPercents();
        for (int i = 0; i < (int)m_back.size(); ++i)
            SetText(m_back[i], Changed(i, now) ? "0%" : "");
    }

    static std::vector<GameOption> MakeOptions(bool bModernStyle, bool bLiveHangar)
    {
        std::vector<bool> works;
        for (int i = 0; i < (int)HudGround::Count; ++i)
            works.push_back(GroundWorks(i, bModernStyle, bLiveHangar));

        std::vector<GameOption> options;
        // It sets the gray ones too, so that they fit when the player takes the Modern look again
        GameOption all = MakeSlider("", "All of them", "",
            [works]() { return GetHudTransparencyOfAll(GetPercents(), works).percent / 100.0f; },
            [](float value) { SetAll(GetPercent(value)); });
        all.fnText = [works]() {
            const HudTransparencyOfAll now = GetHudTransparencyOfAll(GetPercents(), works);
            return now.bSame ? GetPercentText(now.percent) : std::string("Mixed");
        };
        if (std::find(works.begin(), works.end(), true) == works.end()) {
            all.kind = OptionKind::Gray;
            all.fnText = []() { return std::string("Older look"); };
        }
        options.push_back(all);

        for (int i = 0; i < (int)HudGround::Count; ++i)
            options.push_back(MakeGroundSlider(i, works[i]));
        return options;
    }

public:
    // False if the script failed
    bool Create(UiEngine& uiEngine, bool bModernStyle, bool bLiveHangar, ResetUndo* undo)
    {
        ScriptValues values;
        ScriptActions actions;
        const std::vector<GameOption> options = MakeOptions(bModernStyle, bLiveHangar);
        const int cRows = (int)options.size();
        m_options.Create(cRows, options, values, actions, [](const GameOption&) { return true; });
        if (c_bResetLines && c_bResetDisplay && undo) {
            values["Ground arrows"] = Plain(1);
            for (int i = 0; i < cRows; ++i) {
                const std::string key = "Ground back " + std::to_string(i + 1);
                m_back.push_back(MakeText(values, key));
                actions[key] = [this, i, undo]() {
                    const auto now = GetPercents();
                    if (!Changed(i, now))
                        return true;
                    if (i == 0) {
                        *undo = { { RememberGrounds(), 0 } };
                        SetAll(0);
                    } else {
                        *undo = { { [i](double value) { SetGround(i - 1, (int)value); }, (double)now[i - 1] } };
                        SetGround(i - 1, 0);
                    }
                    m_options.Refresh();
                    RefreshBack();
                    return true;
                };
            }
            RefreshBack();
        }
        actions["put back"] = [this]() {
            SetAll(0);
            RefreshBack();
            m_options.Refresh();
            return true;
        };
        actions["close"] = m_nextFrame.For([this]() { Close(); });

        if (!Draw(uiEngine, "global/transparency.lua", actions, values))
            return false;
        std::vector<int> found(cRows);
        for (int i = 0; i < cRows; ++i)
            found[i] = i;
        m_options.Show(found);
        // The slider for all of them moves the others, and they move that one. The one that the mouse holds is there already
        m_frames.Start([this]() {
            if (m_options.OnFrame()) {
                m_options.Refresh(true);
                RefreshBack();
            }
        });
        g_bOpen = true;
        return true;
    }

    //
    // IPopup methods
    //

    void OnClose() override
    {
        g_bOpen = false;
        m_frames.Stop();
        NewPanelPopup::OnClose();
    }
};

TRef<IPopup> CreateTransparencyPopup(UiEngine& uiEngine, bool bModernStyle, bool bLiveHangar, ResetUndo* undo)
{
    TRef<TransparencyPopup> ppopup = new TransparencyPopup();
    return ppopup->Create(uiEngine, bModernStyle, bLiveHangar, undo) ? (IPopup*)ppopup : NULL;
}

// The three windows opened by keys have to stay reachable by those keys.
static GameOption PlaceSwitch(const std::string& key, HudScreen screen, const GameOption& target, const GameOption& bars)
{
    if (screen == HudScreen::Flight) {
        if (key == "target")
            return target;
        if (key == "rings")
            return bars;
    }
    if (!SwitchWorks(key, (int)screen, GetWindow()->IsModernHUD()) || key == "investments" || key == "teams" || key == "scores")
        return {};
    return MakeSwitch("", "", "",
        [key, screen]() { return !HudPart::IsPartOff(key, screen); },
        [key, screen]() { HudPart::SetPartOff(key, screen, !HudPart::IsPartOff(key, screen)); });
}

class HudCardPopup : public NewPanelPopup
{
    TRef<HudPart> m_ppart;
    HudScreen     m_screen;
    TrekWindow::ViewMode m_view;
    FrameLoop     m_frames;
    ScriptNumber  m_px, m_py, m_pwidth, m_pheight;
    CardKeep      m_kept;
    ScriptNumber  m_pleft, m_ptop, m_pwide, m_phigh, m_poff;
    ScriptNumber  m_psize, m_ppinned, m_pfade;
    ScriptText    m_ppercent;
    GameOption    m_slider;
    ScriptNumber  m_pfraction;
    ScriptText    m_pthrough;
    float         m_fraction = 0;

    void AddLook(ScriptValues& values, ScriptActions& actions, const CardLook& look, bool bLiveHangar,
        std::function<GameOption(int)> fnStyle, std::function<void(int, int)> fnSetStyle, GameOption target)
    {
        const bool slider = look.ground >= 0 && GroundWorks(look.ground, GetWindow()->IsModernHUD(), bLiveHangar);
        values["Has ground"] = Plain(slider);
        if (slider) {
            m_slider = MakeGroundSlider(look.ground, true);
            const bool shared = look.ground == (int)HudGround::Hangar || look.ground == (int)HudGround::Others;
            values["Ground label"] = Plain(shared ? m_slider.strName : "See-through");
            m_fraction = m_slider.fnGet();
            m_pfraction = MakeSharedNumber(values, "Ground fraction", m_fraction);
            m_pthrough = MakeText(values, "Ground percent");
            SetText(m_pthrough, m_slider.fnText());
        }

        const GameOption style = look.style >= 0 ? fnStyle(look.style) : GameOption();
        values["Has style"] = Plain(style.kind == OptionKind::Choice);
        if (style.kind == OptionKind::Choice) {
            ScriptText pstyle = MakeText(values, "Style");
            SetText(pstyle, style.fnText());
            actions["style"] = Change([style, pstyle](HudPart*) {
                style.fnPress();
                SetText(pstyle, style.fnText());
            });
            if (c_bHudOnOff) {
                const int part = look.style;
                ScriptNumber modern = MakeNumber(values, "Modern", GetWindow()->GetPartStyle((HudStylePart)part) == hudModern ? 1.0f : 0.0f);
                for (int choice : { hudClassic, hudModern }) {
                    actions[choice == hudClassic ? "classic" : "modern"] = [this, fnSetStyle, part, choice, modern]() {
                        if (Current()) {
                            fnSetStyle(part, choice);
                            SetNumber(modern, choice == hudModern ? 1.0f : 0.0f);
                        }
                        return true;
                    };
                }
            }
        }

        values["Has cockpit"] = Plain(look.cockpit);
        if (look.cockpit) {
            const GameOption cockpit = target;
            ScriptNumber pon = MakeNumber(values, "Cockpit", cockpit.fnIsOn() ? 1.0f : 0.0f);
            actions["cockpit"] = Change([cockpit, pon](HudPart*) {
                cockpit.fnPress();
                SetNumber(pon, cockpit.fnIsOn() ? 1.0f : 0.0f);
            });
        }
    }

    bool Current() const
    {
        return m_ppart && GetWindow()->GetViewMode() == m_view && m_ppart->GetCardScreen() == m_screen && (c_bHudOnOff || !m_ppart->IsOlder());
    }

    void Refresh()
    {
        const CardBox part = m_ppart->PartBox();
        const WinPoint room = GetEngine()->GetResolutionSizeModifiable()->GetValue();
        if (!c_bHudOnOff || NewCardPlace(m_kept, room.X(), room.Y())) {
            const CardBox card = PlaceHudCard(part, (float)room.X(), (float)room.Y());
            m_kept = { card.x, card.y, room.X(), room.Y(), true };
            SetNumber(m_px, card.x);
            SetNumber(m_py, card.y);
            SetNumber(m_pwidth, card.width);
            SetNumber(m_pheight, card.height);
        }
        if (c_bHudOnOff) {
            SetNumber(m_pleft, part.x);
            SetNumber(m_ptop, part.y);
            SetNumber(m_pwide, part.width);
            SetNumber(m_phigh, part.height);
        }
        if (!m_ppart->CanAdjust())
            return;
        const int percent = m_ppart->CardPercent();
        SetNumber(m_psize, (float)CardSizeButton(percent));
        SetText(m_ppercent, GetPercentText(percent));
        SetNumber(m_ppinned, m_ppart->IsLoose() ? 0.0f : 1.0f);
        if (c_bCardFade)
            SetNumber(m_pfade, m_ppart->Fades() ? 1.0f : 0.0f);
    }

    std::function<bool()> Change(std::function<void(HudPart*)> fn)
    {
        return [this, fn]() {
            if (Current() && m_ppart->CanAdjust()) {
                fn(m_ppart);
                if (Current() && m_ppart->CanAdjust())
                    Refresh();
            }
            return true;
        };
    }

public:
    bool Create(UiEngine& uiEngine, HudPart* ppart, const CardLook& look, bool bLiveHangar,
        std::function<GameOption(int)> fnStyle, std::function<void(int, int)> fnSetStyle, GameOption target, GameOption bars, std::function<void()> fnAll)
    {
        g_bHudSettingsOpen = false;
        if (!ppart || !ppart->CanAdjust())
            return false;
        m_ppart = ppart;
        m_screen = ppart->GetCardScreen();
        m_view = GetWindow()->GetViewMode();

        ScriptValues values;
        ScriptActions actions;
        values["Card version"] = Plain(1);
        values["Title"] = Plain(ppart->GetCardTitle());
        m_px = MakeNumber(values, "Card x");
        m_py = MakeNumber(values, "Card y");
        m_pwidth = MakeNumber(values, "Card width");
        m_pheight = MakeNumber(values, "Card height");
        if (c_bHudOnOff) {
            m_pleft = MakeNumber(values, "Part left");
            m_ptop = MakeNumber(values, "Part top");
            m_pwide = MakeNumber(values, "Part width");
            m_phigh = MakeNumber(values, "Part height");
            m_poff = MakeNumber(values, "Part off");
            const char* names[] = { "Cockpit", "F3", "In base" };
            for (int i = 0; i < c_cHudScreens; ++i) {
                const GameOption option = PlaceSwitch(ppart->GetName(), (HudScreen)i, target, bars);
                if (!option.fnPress)
                    continue;
                const std::string key = std::string("Show ") + names[i];
                ScriptNumber on = MakeNumber(values, key, option.fnIsOn() ? 1.0f : 0.0f);
                const bool here = i == (int)(ppart->GetName() == "eye" ? HudScreen::Flight : m_screen);
                actions[key] = [this, option, on, here]() {
                    if (Current()) {
                        option.fnPress();
                        SetNumber(on, option.fnIsOn() ? 1.0f : 0.0f);
                        if (here)
                            SetNumber(m_poff, option.fnIsOn() ? 0.0f : 1.0f);
                    }
                    return true;
                };
            }
        }
        m_psize = MakeNumber(values, "Size");
        m_ppercent = MakeText(values, "Percent");
        m_ppinned = MakeNumber(values, "Pinned");
        if (c_bCardFade) {
            m_pfade = MakeNumber(values, "Fade");
            actions["fade"] = Change([](HudPart* part) { part->SetFade(!part->Fades()); });
        }
        Refresh();
        for (int i = 0; i < 3; ++i)
            actions["size " + std::to_string(i)] = Change([i](HudPart* part) { part->SetCardPercent(CardSizePercent(i)); });
        actions["pin"] = Change([](HudPart* part) { part->FlipPin(); });
        actions["put back"] = Change([](HudPart* part) { part->PutBack(); });
        actions["close"] = m_nextFrame.For([this]() { Close(); });
        actions["all parts"] = m_nextFrame.For([this, fnAll]() {
            TRef<HudCardPopup> pthis = this;
            const bool current = Current();
            Close();
            if (current)
                fnAll();
        });
        if (c_bCardLook)
            AddLook(values, actions, look, bLiveHangar, fnStyle, fnSetStyle, target);
        if (ppart->GetName() == "investments")
            AddInvestCard(values, actions, [this]() { return Current() && m_ppart->CanAdjust(); });
        if (!Draw(uiEngine, "global/hudcard.lua", actions, values))
            return false;
        m_frames.Start([this]() {
            if (!Current()) {
                Close();
                return;
            }
            if (!m_ppart->CanAdjust()) {
                if (c_bHudOnOff)
                    Refresh();
                return;
            }
            if (m_pfraction && m_pfraction->GetValue() != m_fraction) {
                m_fraction = m_pfraction->GetValue();
                m_slider.fnSet(m_fraction);
                SetText(m_pthrough, m_slider.fnText());
            }
            Refresh();
        });
        g_bHudSettingsOpen = true;
        return true;
    }

    void OnClose() override
    {
        g_bHudSettingsOpen = false;
        m_frames.Stop();
        m_ppart = NULL;
        NewPanelPopup::OnClose();
    }
};

TRef<IPopup> CreateHudCardPopup(UiEngine& uiEngine, HudPart* ppart, const std::string& name, HudScreen screen, bool bLiveHangar,
    std::function<GameOption(int)> fnStyle, std::function<void(int, int)> fnSetStyle, GameOption target, GameOption bars, std::function<void()> fnAll)
{
    TRef<HudCardPopup> ppopup = new HudCardPopup();
    const CardLook look = GetCardLook(name, screen == HudScreen::Hangar, screen == HudScreen::Command);
    return ppopup->Create(uiEngine, ppart, look, bLiveHangar, fnStyle, fnSetStyle, target, bars, fnAll) ? (IPopup*)ppopup : NULL;
}

class HudTablePopup : public NewPanelPopup
{
    struct Item
    {
        std::string name;
        TRef<HudPart> ppart;
        HudScreen screen = HudScreen::Flight;
        unsigned box = 0;
        GameOption size, ground, cockpit, other[2];

        bool Current() const
        {
            return ppart && ppart->GetCardScreen() == screen && ppart->CardBoxId() == box && ppart->CanAdjust();
        }
    };

    struct Slider
    {
        ScriptNumber phas, pvalue;
        float fraction = 0;

        void Create(ScriptValues& values, const std::string& name)
        {
            phas = MakeNumber(values, name + " present");
            pvalue = MakeSharedNumber(values, name);
        }

        void Bind(const GameOption& option)
        {
            const bool works = option.kind == OptionKind::Slider;
            SetNumber(phas, works ? 1.0f : 0.0f);
            fraction = works ? option.fnGet() : 0.0f;
            SetNumber(pvalue, fraction);
        }

        void Read(const GameOption& option)
        {
            if (option.kind == OptionKind::Slider && pvalue->GetValue() != fraction) {
                fraction = pvalue->GetValue();
                option.fnSet(fraction);
            }
        }
    };

    struct Row
    {
        ScriptText pname, pswitch;
        ScriptNumber pcard, pcockpit, pon;
        ScriptNumber other[2];
        Slider size, ground;

        void ShowSwitch(const GameOption& option)
        {
            const bool on = option.fnIsOn && option.fnIsOn();
            SetNumber(pon, on ? 1.0f : 0.0f);
            SetText(pswitch, on ? "On" : "Off");
        }
    };

    struct Start
    {
        HudStartValues look;
        ScriptNumber pselected;
    };

    TrekWindow::ViewMode m_view;
    std::vector<Start> m_starts;
    static const int c_visible = 11;
    std::vector<Item> m_items;
    Row m_rows[c_visible];
    int m_first = 0;
    ScriptNumber m_pposition;
    FrameLoop m_frames;

    int First() const
    {
        return FirstRowAt(m_pposition->GetValue(), (int)m_items.size(), c_visible);
    }

    static const char* LookKey(KeptLook look)
    {
        return look == KeptLook::Mine ? "HudMine1" : "HudBefore1";
    }

    static bool LoadLook(KeptLook look, MineValues& saved)
    {
        return ReadMine(GetConfiguration()->GetStringValue(LookKey(look), ""), saved);
    }

    static std::string SizeKey(KeptLook look, HudPart* part, bool high)
    {
        return KeptSizeKey(look, (int)part->GetCardScreen(), part->GetName(), high);
    }

    static WantedSize LoadSize(KeptLook look, HudPart* part)
    {
        const std::string key = SizeKey(look, part, false);
        if (key.empty())
            return {};
        const int wide = GetConfiguration()->GetIntValue(key, 0);
        // Older copies of Mine kept only the width.
        const int high = GetConfiguration()->GetIntValue(SizeKey(look, part, true), look == KeptLook::Mine ? wide : 0);
        if (!ValidMineSize(wide) || !ValidMineSize(high))
            return {};
        return { wide, high };
    }

    bool SaveLook(KeptLook look, const MineValues& now, bool swap = false)
    {
        const std::string text = WriteMine(now);
        if (text.empty())
            return false;
        for (const auto& part : HudPart::ViewParts()) {
            const std::string key = SizeKey(look, part, false);
            if (key.empty())
                continue;
            const WantedSize size = part->KeptSize();
            if (look == KeptLook::Before)
                part->KeepPlace(swap && LoadSize(look, part).wide != 0);
            GetConfiguration()->SetIntValue(key, size.wide);
            GetConfiguration()->SetIntValue(SizeKey(look, part, true), size.high);
        }
        GetConfiguration()->SetStringValue(LookKey(look), text);
        return true;
    }

    static int BarsPercent()
    {
        return (int)floorf(GetHudMiddleSize(HudMiddle::RoundBars) * 100.0f + 0.5f);
    }

    void RefreshStarts()
    {
        if (m_starts.empty())
            return;
        std::vector<int> sizes;
        for (const Item& item : m_items) {
            if (item.Current()) {
                const WantedSize size = item.ppart->KeptSize();
                sizes.push_back(size.wide);
                if (item.ppart->HasHeight())
                    sizes.push_back(size.high);
            }
        }
        const auto grounds = GetPercents();
        const int style = (int)GetWindow()->GetHUDStyle();
        const int bars = BarsPercent();
        for (const Start& start : m_starts)
            SetNumber(start.pselected, LightsHudStart(start.look, style, sizes, bars, grounds) ? 1.0f : 0.0f);
    }

    void AddMine(ScriptValues& values, ScriptActions& actions, GameOption target, GameOption bars,
        std::function<void(int)> fnStyleAndReopen)
    {
        MineValues saved;
        values["Mine version"] = Plain(1);
        values["Has before"] = Plain(LoadLook(KeptLook::Before, saved) ? 1 : 0);
        ScriptNumber pvalid = MakeNumber(values, "Has mine", LoadLook(KeptLook::Mine, saved) ? 1.0f : 0.0f);
        ScriptText plabel = MakeText(values, "Save label");
        SetText(plabel, "Save as mine");
        auto current = [target, bars]() {
            MineValues now;
            now.grounds = GetPercents();
            now.bars = BarsPercent();
            now.target = target.fnIsOn();
            now.center = bars.fnIsOn();
            now.style = (int)GetWindow()->GetHUDStyle();
            return now;
        };
        actions["save as mine"] = [this, current, pvalid, plabel]() {
            if (GetWindow()->GetViewMode() == m_view && SaveLook(KeptLook::Mine, current())) {
                SetNumber(pvalid, 1.0f);
                SetText(plabel, "Saved as mine");
            }
            return true;
        };

        auto apply = [this, current, target, bars, fnStyleAndReopen](KeptLook look, bool reset, const HudStartValues* start) {
            if (GetWindow()->GetViewMode() != m_view)
                return true;
            const MineValues now = current();
            MineValues chosen;
            if (start) {
                chosen.style = start->style;
                chosen.bars = start->bars;
                chosen.grounds = start->grounds;
                chosen.target = now.target;
                chosen.center = now.center;
            }
            else if (reset) {
                chosen.target = now.target;
                chosen.center = now.center;
                chosen.style = now.style;
                chosen.grounds.assign(now.grounds.size(), 0);
            }
            else if (!LoadLook(look, chosen))
                return true;

            // Back swaps the whole place, even when only the position changed.
            const bool swap = look == KeptLook::Before;
            struct Change
            {
                TRef<HudPart> part;
                WantedSize size;
            };
            std::vector<Change> changes;
            if (!swap) {
                for (const auto& part : HudPart::ViewParts()) {
                    const WantedSize from = part->KeptSize();
                    const int percent = start ? start->size : 100;
                    const WantedSize to = reset || start ? WantedSize{ percent, percent } : LoadSize(look, part);
                    if (!to.wide)
                        continue;
                    if (reset ? PartDiffers(from.wide, from.high, part->HasHeight()) :
                        from.wide != to.wide || (part->HasHeight() && from.high != to.high))
                        changes.push_back({ part, to });
                }
            }
            if (!swap && changes.empty() && WriteMine(now) == WriteMine(chosen))
                return true;
            return m_nextFrame.For([this, changes, swap, now, chosen, target, bars, fnStyleAndReopen]() {
                TRef<HudTablePopup> pthis = this;
                if (GetWindow()->GetViewMode() != m_view || !SaveLook(KeptLook::Before, now, swap))
                    return;
                Close();
                for (int i = 0; i < (int)chosen.grounds.size(); ++i)
                    SetGround(i, chosen.grounds[i]);
                SetHudMiddleSize(HudMiddle::RoundBars, chosen.bars / 100.0f);
                for (const auto& change : changes)
                    change.part->WantSize(change.size.wide, change.size.high);
                if (target.fnIsOn() != chosen.target)
                    target.fnPress();
                if (bars.fnIsOn() != chosen.center)
                    bars.fnPress();
                fnStyleAndReopen(chosen.style);
            })();
        };
        actions["mine"] = [apply]() { return apply(KeptLook::Mine, false, nullptr); };
        actions["back to how it was"] = [apply]() { return apply(KeptLook::Before, false, nullptr); };
        actions["put everything back"] = [apply]() { return apply(KeptLook::Mine, true, nullptr); };
        if (c_bHudStarts) {
            values["Starts version"] = Plain(1);
            auto add = [&](HudStart start, const std::string& key, const std::string& title, const std::string& note) {
                const HudStartValues look = GetHudStart(start);
                values[key + " title"] = Plain(title);
                values[key + " note"] = Plain(note);
                m_starts.push_back({ look, MakeNumber(values, key + " selected") });
                actions[key] = [apply, look]() { return apply(KeptLook::Mine, false, &look); };
            };
            add(HudStart::Pilot, "pilot", "Pilot", "A clear view");
            add(HudStart::Commander, "commander", "Commander", "All of it, small");
            add(HudStart::Classic, "classic", "Classic", "As in 2000");
            RefreshStarts();
        }
    }

    void BindRow(int i)
    {
        Row& row = m_rows[i];
        Item& item = m_items[m_first + i];
        const bool available = !item.ppart || (item.ppart->GetCardScreen() == item.screen && item.ppart->CanAdjust());
        item.box = available && item.ppart ? item.ppart->CardBoxId() : 0;
        SetText(row.pname, item.name);
        SetNumber(row.pcard, item.box ? 1.0f : 0.0f);
        SetNumber(row.pcockpit, (c_bHudOnOff || available) && item.cockpit.fnPress ? 1.0f : 0.0f);
        row.ShowSwitch(item.cockpit);
        if (c_bHudOnOff) {
            for (int j = 0; j < 2; ++j) {
                const auto& option = item.other[j];
                SetNumber(row.other[j], !option.fnIsOn ? -1.0f : option.fnIsOn() ? 1.0f : 0.0f);
            }
        }
        row.size.Bind(available ? item.size : GameOption());
        row.ground.Bind(available ? item.ground : GameOption());
    }

    void Show()
    {
        m_first = First();
        for (int i = 0; i < c_visible; ++i)
            BindRow(i);
    }

    void OnFrame()
    {
        if (GetWindow()->GetViewMode() != m_view) {
            Close();
            return;
        }
        // Bind both sliders before reading anything from a different page.
        if (First() != m_first) {
            Show();
            return;
        }
        for (int i = 0; i < c_visible; ++i) {
            const Item& item = m_items[m_first + i];
            if (item.ppart && !item.Current()) {
                if (item.box || item.ppart->CanAdjust())
                    BindRow(i);
                continue;
            }
            m_rows[i].size.Read(item.size);
            m_rows[i].ground.Read(item.ground);
        }
        RefreshStarts();
    }

public:
    bool Create(UiEngine& uiEngine, const std::vector<TRef<HudPart>>& parts, bool bModernStyle, bool bLiveHangar,
        GameOption target, GameOption bars, std::function<void(HudPart*)> fnCard, std::function<void()> fnBack,
        std::function<void(int)> fnStyleAndReopen)
    {
        g_bHudSettingsOpen = false;
        m_view = GetWindow()->GetViewMode();
        std::vector<std::string> names;
        for (const auto& part : parts)
            names.push_back(part->GetName());
        const bool hangar = !parts.empty() && parts.front()->GetCardScreen() == HudScreen::Hangar;
        auto entries = GetHudTable(names, hangar);
        if (c_bHudOnOff) {
            // A closed part still has switches, even if this view has no box for it.
            for (const char* key : { "orders", "eye", "status" }) {
                if (std::find(names.begin(), names.end(), key) == names.end())
                    entries.push_back({ key });
            }
            // Round bars already have a row with their own switch.
            for (auto it = entries.begin(); it != entries.end(); ++it) {
                if (it->name == "rings") {
                    entries[(int)HudGround::RoundBars].part = it->part;
                    entries.erase(it);
                    break;
                }
            }
        }
        for (const auto& entry : entries) {
            Item item;
            item.name = entry.name;
            std::string key = entry.ground >= 0 ? PartKey(c_hudGrounds[entry.ground].szValue) : entry.name;
            if (entry.ground == (int)HudGround::RoundBars)
                key = "rings";
            if (hangar && entry.ground == (int)HudGround::Chat && std::find(names.begin(), names.end(), "chat") != names.end())
                key.clear();
            if (entry.part >= 0) {
                const auto part = parts[entry.part];
                key = part->GetName();
                item.ppart = part;
                item.screen = part->GetCardScreen();
                item.box = part->CardBoxId();
                item.name = part->GetCardTitle();
                if (entry.ground == (int)HudGround::Hangar)
                    item.name += " (See-through: Live hangar)";
                item.size = MakeSlider("", "", "",
                    [part]() { return HudTableFraction(part->CardPercent()); },
                    [part](float value) { part->SetCardPercent(HudTablePercent(value)); });
            }
            else if (entry.ground == (int)HudGround::RoundBars)
                item.size = MakeHudSizeOption(HudMiddle::RoundBars, "", "Round bars", "");
            if (entry.ground >= 0)
                item.ground = MakeGroundSlider(entry.ground, GroundWorks(entry.ground, bModernStyle, bLiveHangar));
            if (entry.cockpit >= 0)
                item.cockpit = entry.cockpit == 0 ? target : bars;
            if (c_bHudOnOff) {
                if (key == "orders") item.name = "Your orders";
                if (key == "eye") item.name = "The original's eye";
                if (key == "status") item.name = "Software status bar";
                item.cockpit = PlaceSwitch(key, HudScreen::Flight, target, bars);
                item.other[0] = PlaceSwitch(key, HudScreen::Command, target, bars);
                item.other[1] = PlaceSwitch(key, HudScreen::Hangar, target, bars);
            }
            m_items.push_back(item);
        }
        if (m_items.empty())
            return false;

        ScriptValues values;
        ScriptActions actions;
        if (c_bHudMine)
            AddMine(values, actions, target, bars, fnStyleAndReopen);
        values["Table version"] = Plain(1);
        values["Rows"] = Plain(c_visible);
        MakeNumber(values, "Count", (float)m_items.size());
        m_pposition = MakeSharedNumber(values, "Position");
        for (int i = 0; i < c_visible; ++i) {
            Row& row = m_rows[i];
            const std::string key = "Row " + std::to_string(i + 1) + " ";
            row.pname = MakeText(values, key + "name");
            row.pcard = MakeNumber(values, key + "card");
            row.pcockpit = MakeNumber(values, key + "cockpit");
            row.pon = MakeNumber(values, key + "on");
            row.pswitch = MakeText(values, key + "switch");
            row.size.Create(values, key + "size");
            row.ground.Create(values, key + "ground");
            if (c_bHudOnOff) {
                for (int j = 0; j < 2; ++j) {
                    const std::string place = key + (j == 0 ? "f3" : "base");
                    row.other[j] = MakeNumber(values, place);
                    actions[place] = [this, i, j]() {
                        const auto& option = m_items[m_first + i].other[j];
                        if (First() == m_first && option.fnPress) {
                            option.fnPress();
                            SetNumber(m_rows[i].other[j], option.fnIsOn() ? 1.0f : 0.0f);
                        }
                        return true;
                    };
                }
            }
            actions[key + "toggle"] = [this, i]() {
                const Item& item = m_items[m_first + i];
                if (First() == m_first && item.cockpit.fnPress && (c_bHudOnOff || !item.ppart || item.Current())) {
                    item.cockpit.fnPress();
                    m_rows[i].ShowSwitch(item.cockpit);
                }
                return true;
            };
            actions[key + "open"] = [this, i, fnCard]() {
                const int index = m_first + i;
                if (First() != m_first || !m_items[index].Current())
                    return true;
                return m_nextFrame.For([this, index, fnCard]() {
                    TRef<HudTablePopup> pthis = this;
                    const Item& item = m_items[index];
                    if (item.Current()) {
                        Close();
                        fnCard(item.ppart);
                    }
                })();
            };
        }
        actions["back"] = m_nextFrame.For([this, fnBack]() {
            TRef<HudTablePopup> pthis = this;
            Close();
            fnBack();
        });
        Show();
        if (!Draw(uiEngine, "global/yourscreen.lua", actions, values))
            return false;
        m_frames.Start([this]() { OnFrame(); });
        g_bHudSettingsOpen = true;
        return true;
    }

    void OnClose() override
    {
        g_bHudSettingsOpen = false;
        m_frames.Stop();
        NewPanelPopup::OnClose();
    }
};

TRef<IPopup> CreateHudTablePopup(UiEngine& uiEngine, const std::vector<TRef<HudPart>>& parts, bool bModernStyle, bool bLiveHangar,
    GameOption target, GameOption bars, std::function<void(HudPart*)> fnCard, std::function<void()> fnBack,
    std::function<void(int)> fnStyleAndReopen)
{
    TRef<HudTablePopup> ppopup = new HudTablePopup();
    return ppopup->Create(uiEngine, parts, bModernStyle, bLiveHangar, target, bars, fnCard, fnBack, fnStyleAndReopen) ? (IPopup*)ppopup : NULL;
}
