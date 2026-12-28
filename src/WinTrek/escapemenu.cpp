#include "pch.h"
#include "scriptpopup.h"
#include "optionrows.h"
#include "hudgrounds.h"
#include <cardlook.h>
#include <hudcard.h>
#include <hudgroups.h>
#include <hudtable.h>
#include <algorithm>
#include <newscreens.h>

//////////////////////////////////////////////////////////////////////////////
//
// The Escape menu of the new screens: the sections on the left, and on the
// right the settings of the chosen one, or all that fit what is typed in the
// search box. WinTrek.cpp has the settings (GetEscapeMenuContent). A change
// works at once.
//
//////////////////////////////////////////////////////////////////////////////

static HudGroup s_hudGroup = HudGroup::Flying;

class EscapeMenuPopup : public NewPanelPopup
{
private:
    static const int c_cRows = 9;
    static const int c_cSections = 8;

    EscapeMenuContent   m_content;
    std::string         m_strSearch;
    int                 m_section = 0;
    OptionRows          m_options;
    ScriptText          m_psearch, m_ptitle, m_pempty;
    ScriptNumber        m_psection;
    ScriptNumber        m_phudSelected;
    std::shared_ptr<bool> m_pbHudTabs;
    FrameLoop           m_frames;

    ResetLines m_reset;
    ResetQuestion m_question;
    ScriptNumber m_tick[6], m_count, m_open, m_confirm;
    ScriptText m_label, m_questionText, m_error;
    ScriptText m_back[c_cRows];
    ScriptNumber m_hudBack, m_position, m_pageBack, m_canUndo, m_fraction[c_cRows];
    float m_askedAt[c_cRows], m_askedPosition;
    std::vector<int> m_found, m_page, m_asking;
    int m_first = 0;

    void UpdateReset()
    {
        const char* names[] = { "Controls (keys and joystick too)", "Sound", "Graphics", "HUD style", "Window places and sizes", "Game and chat" };
        std::string groups;
        for (int i = 0; i < 6; ++i) {
            SetNumber(m_tick[i], (m_question.ticks & (1u << i)) ? 1 : 0);
            if (m_question.pending & (1u << i))
                groups += (groups.empty() ? "" : ", ") + std::string(names[i]);
        }
        SetNumber(m_count, ResetTickCount(m_question.ticks));
        SetText(m_label, ResetTickLabel(m_question.ticks));
        SetNumber(m_confirm, m_question.pending ? 1 : 0);
        SetText(m_questionText, groups.empty() ? "" : "Reset " + groups + "?");
        SetText(m_error, "");
    }

    void AddReset(ScriptValues& values, ScriptActions& actions, std::shared_ptr<bool> ready)
    {
        values["Reset ready"] = TypeExposer<std::function<void(bool)>>::Create([ready](bool on) { *ready = on; });
        m_open = MakeNumber(values, "Reset open");
        m_count = MakeNumber(values, "Tick count");
        m_confirm = MakeNumber(values, "Asking reset");
        m_label = MakeText(values, "Tick label");
        m_error = MakeText(values, "Reset error");
        m_questionText = MakeText(values, "Reset question");
        actions["open reset"] = [this]() {
            if (m_content.sections.back() == "Reset") {
                m_section = (int)m_content.sections.size() - 1;
                m_strSearch.clear();
                Show();
            }
            return true;
        };
        for (int i = 0; i < 6; ++i) {
            const auto n = std::to_string(i + 1);
            m_tick[i] = MakeNumber(values, "Tick " + n);
            actions["tick " + n] = [this, i]() {
                m_question = TickReset(m_question, 1u << i);
                UpdateReset();
                return true;
            };
        }
        for (bool all : { false, true })
            actions[all ? "ask everything" : "ask ticked"] = [this, all]() {
                m_question = AskReset(m_question, all);
                UpdateReset();
                return true;
            };
        actions["cancel reset"] = [this]() { CancelPage(); return true; };
        actions["accept reset"] = [this]() {
            const unsigned groups = FinishReset(m_question, true);
            if (!groups) return true;
            UpdateReset();
            std::vector<int> rows;
            for (const auto& entry : m_reset.lines) {
                const auto& line = entry.second;
                const auto& section = entry.first < 0 ? "HUD style" : m_options.GetOptions()[entry.first].strSection;
                if (!line.second && !line.places && (groups & ResetGroup(section, line.places)))
                    rows.push_back(entry.first);
            }
            Apply(rows, groups);
            return true;
        };
        UpdateReset();
    }

    int First() const
    {
        return FirstRowAt(m_position->GetValue(), (int)m_found.size(), c_cRows);
    }

    bool ChangedLine(int i, bool single) const
    {
        const auto it = m_reset.lines.find(i);
        if (it == m_reset.lines.end())
            return false;
        const auto& line = it->second;
        return (!single || !line.masked || !line.masked()) &&
            (!line.allowed || line.allowed()) && HasResetArrow(line.start, line.read());
    }

    void RefreshBack()
    {
        if (!m_reset.undo)
            return;
        const auto& page = m_content.sections[m_section];
        const bool display = c_bResetDisplay && (page == "HUD style" || page == "Graphics");
        std::vector<std::string> sections;
        std::vector<bool> changed;
        for (int i : m_found) {
            sections.push_back(m_options.GetOptions()[i].strSection);
            changed.push_back(ChangedLine(i, true));
        }
        m_page.clear();
        if (display && m_strSearch.empty()) {
            for (const auto& entry : m_reset.lines) {
                const auto& line = entry.second;
                const auto& section = entry.first < 0 ? "HUD style" : m_options.GetOptions()[entry.first].strSection;
                if (!line.second && IncludeDisplayLine(section, page, line.places, false) && ChangedLine(entry.first, false))
                    m_page.push_back(entry.first);
            }
        } else {
            for (int row : ResetPageRows(sections, changed, page, !m_strSearch.empty()))
                m_page.push_back(m_found[row]);
        }
        if (m_hudBack)
            SetNumber(m_hudBack, page == "HUD style" && !m_page.empty() ? 1 : 0);
        for (int row = 0; row < c_cRows; ++row) {
            int at = m_first + row;
            SetText(m_back[row], at < (int)changed.size() && changed[at] ? m_reset.lines.at(m_found[at]).start.label : "");
        }
        SetNumber(m_pageBack, !m_asking.empty() ? 2 : m_page.empty() ? 0 : 1);
        SetNumber(m_canUndo, CanUndo() ? 1 : 0);
    }

    bool CanUndo() const
    {
        for (const auto& change : *m_reset.undo)
            if (change.allowed && !change.allowed())
                return false;
        return !m_reset.undo->empty();
    }

    void CancelPage()
    {
        if (m_question.pending) {
            FinishReset(m_question, false);
            UpdateReset();
        }
        if (!m_asking.empty()) {
            m_asking.clear();
            RefreshBack();
        }
    }

    void CheckPage()
    {
        if (m_asking.empty())
            return;
        if (m_position->GetValue() != m_askedPosition)
            CancelPage();
        for (int i = 0; i < c_cRows; ++i)
            if (m_fraction[i]->GetValue() != m_askedAt[i])
                CancelPage();
    }

    void Run(ResetUndo changes, ResetUndo before = {}, std::vector<std::function<double()>> reads = {})
    {
        if (m_error) SetText(m_error, "");
        auto allowed = [](const ResetUndo& changes) {
            for (const auto& change : changes)
                if (change.allowed && !change.allowed())
                    return false;
            return true;
        };
        const bool keys = !changes.empty() && changes.front().keys;
        if (keys && !allowed(changes)) return;
        if (keys && !changes.front().keys()) {
            SetText(m_error, "Could not reset keys");
            RefreshBack();
            return;
        }
        const bool rebuild = !changes.empty() && changes.back().order != ResetOrder::Ordinary;
        auto run = [changes, before, reads, keys, allowed, saved = m_reset.undo]() {
            if (!keys && !allowed(changes)) return;
            for (const auto& change : changes)
                if (change.write)
                    change.write(change.value);
            ResetUndo undo;
            for (size_t i = 0; i < before.size(); ++i)
                if (!reads[i] || reads[i]() != before[i].value)
                    undo.push_back(before[i]);
            if (before.empty() || !undo.empty())
                *saved = std::move(undo);
        };
        if (rebuild) {
            CloseAnd([run, reopen = m_content.fnReopen, page = m_content.sections[m_section]]() {
                run();
                s_hudGroup = HudGroup::Flying;
                reopen(page);
            })();
        } else {
            run();
            m_options.Refresh();
            RefreshBack();
        }
    }

    void Apply(std::vector<int> rows, unsigned groups = 0)
    {
        m_asking.clear();
        std::stable_sort(rows.begin(), rows.end(), [this](int a, int b) {
            return m_reset.lines.at(a).order < m_reset.lines.at(b).order;
        });
        ResetUndo changes, before;
        std::vector<std::function<double()>> reads;
        if (groups & resetControls) {
            ResetChange change{}, old{};
            if (!m_reset.prepareKeys(change, old)) {
                SetText(m_error, "Could not reset keys");
                RefreshBack();
                return;
            }
            if (change.keys) {
                changes.push_back(change);
                before.push_back(old);
                reads.push_back({});
            }
        }
        if (groups & resetPlaces) {
            auto restore = HudGrounds::RememberPlaces();
            if (restore) {
                changes.push_back({ HudGrounds::ResetPlaces, 0 });
                before.push_back({ restore, 0 });
                reads.push_back({});
            }
        }
        for (int i : rows) {
            const auto& line = m_reset.lines.at(i);
            const double now = line.read();
            if (!HasResetArrow(line.start, now) || (line.allowed && !line.allowed()))
                continue;
            auto restore = line.remember ? line.remember() : line.write;
            if (!restore)
                continue;
            before.push_back({ restore, now, line.order, line.allowed });
            changes.push_back({ line.write, line.start.value, line.order, line.allowed });
            reads.push_back(line.read);
        }
        if (!changes.empty())
            Run(changes, before, reads);
        else
            RefreshBack();
    }

    void AddBack(ScriptValues& values, ScriptActions& actions)
    {
        const ScriptNumber& position = *values.at("Option position");
        m_position = position;
        if (c_bResetDisplay)
            m_hudBack = MakeNumber(values, "HUD page reset");
        m_pageBack = MakeNumber(values, "Page back");
        m_canUndo = MakeNumber(values, "Can undo");
        for (int row = 0; row < c_cRows; ++row) {
            const std::string n = std::to_string(row + 1);
            const ScriptNumber& fraction = *values.at("Option " + n + " fraction");
            m_fraction[row] = fraction;
            m_back[row] = MakeText(values, "Back " + n);
            actions["back " + n] = [this, row]() {
                const int at = m_first + row;
                if (!m_asking.empty())
                    CancelPage();
                else if (First() == m_first && at < (int)m_found.size() && ChangedLine(m_found[at], true))
                    Apply({ m_found[at] });
                return true;
            };
        }
        actions["page back"] = [this]() {
            if (m_asking.empty() && First() == m_first) {
                m_asking = m_page;
                m_askedPosition = m_position->GetValue();
                for (int i = 0; i < c_cRows; ++i)
                    m_askedAt[i] = m_fraction[i]->GetValue();
                RefreshBack();
            }
            return true;
        };
        actions["cancel page"] = [this]() { CancelPage(); return true; };
        actions["accept page"] = [this]() {
            CheckPage();
            if (!m_asking.empty())
                Apply(m_asking);
            return true;
        };
        actions["undo reset"] = [this]() {
            if (m_question.pending || !m_asking.empty())
                CancelPage();
            else if (CanUndo())
                Run(*m_reset.undo);
            return true;
        };
    }

    void Show()
    {
        const bool bSearch = !m_strSearch.empty();
        const std::string strSection = m_content.sections[m_section];
        SetText(m_psearch, m_strSearch);
        SetText(m_ptitle, bSearch ? "Found" : strSection);
        SetNumber(m_psection, (float)(bSearch ? -1 : m_section));
        const auto& options = m_options.GetOptions();
        std::vector<int> found = FindOptions(options, strSection, m_strSearch);
        if (c_bHudGroups) {
            const bool bHud = !bSearch && strSection == "HUD style";
            SetNumber(m_phudSelected, bHud ? (float)s_hudGroup : -1.0f);
            // An older script needs all the rows in one list.
            if (bHud && *m_pbHudTabs) {
                found.erase(std::remove_if(found.begin(), found.end(), [&](int i) {
                    const std::string& name = options[i].strName;
                    const bool flying = (c_bPartCard && name.compare(0, 7, "Adjust ") == 0)
                        || (c_bHudTable && name == "Your screen")
                        || (c_bCardLook && name == "Target in cockpit");
                    const HudGroup group = flying ? HudGroup::Flying : GetHudGroup(name);
                    return !ShowHudOption(group, s_hudGroup, bSearch);
                }), found.end());
            }
        }
        const bool reset = !bSearch && strSection == "Reset";
        if (m_open) {
            FinishReset(m_question, false);
            UpdateReset();
            SetNumber(m_open, reset ? 1 : 0);
            if (reset) found.clear();
        }
        SetText(m_pempty, !reset && found.empty() ? "No setting has that name." : "");
        m_options.Show(found);
        if (m_reset.undo) {
            m_found = std::move(found);
            m_first = 0;
            m_asking.clear();
            RefreshBack();
        }
    }

    // The menu is gone when the function runs, which may open something else
    std::function<bool()> CloseAnd(std::function<void()> fn)
    {
        return m_nextFrame.For([this, fn]() {
            TRef<EscapeMenuPopup> pthis = this;
            Close();
            fn();
        });
    }

    bool Press(const GameOption& option)
    {
        CancelPage();
        if (option.bCloses || option.bReopens) {
            const std::string strSection = m_content.sections[m_section];
            return CloseAnd([fnPress = option.fnPress, bReopens = option.bReopens, fnReopen = m_content.fnReopen, strSection]() {
                fnPress();
                if (bReopens)
                    fnReopen(strSection);
            })();
        }
        option.fnPress();
        m_options.Refresh();
        RefreshBack();
        return true;
    }

public:
    // False if the script failed
    bool Create(UiEngine& uiEngine, const EscapeMenuContent& content)
    {
        m_content = content;
        if (c_bResetLines) {
            auto& options = m_content.options;
            for (auto it = options.begin(); it != options.end(); ++it)
                if (it->kind == OptionKind::None)
                    if (auto reset = it->fnPress.target<ResetLines>()) {
                        m_reset = *reset;
                        options.erase(it);
                        break;
                    }
        }
        if (c_bHudGroups) {
            for (GameOption& option : m_content.options)
                if (option.strSection == "Graphics" && GetHudGroup(option.strName) != HudGroup::None)
                    option.strSection = "HUD style";
            auto& sections = m_content.sections;
            sections.insert(std::find(sections.begin(), sections.end(), "Controls"), "HUD style");
        }
        if ((int)m_content.sections.size() > c_cSections)
            m_content.sections.resize(c_cSections);
        for (int i = 0; i < (int)m_content.sections.size(); ++i)
            if (m_content.sections[i] == m_content.strSection)
                m_section = i;

        ScriptValues values;
        ScriptActions actions;
        m_psearch = MakeText(values, "Search");
        m_ptitle = MakeText(values, "Title");
        m_pempty = MakeText(values, "Empty");
        m_psection = MakeNumber(values, "Section");
        if (c_bHudGroups) {
            const int cGroups = (int)HudGroup::None;
            values["Small menu"] = Plain(GetEngine()->GetResolutionSizeModifiable()->GetValue().X() < 1366);
            values["HUD groups"] = Plain(cGroups);
            m_phudSelected = MakeNumber(values, "HUD selected", -1);
            for (int i = 0; i < cGroups; ++i) {
                const HudGroup group = (HudGroup)i;
                values["HUD group " + std::to_string(i + 1)] = Plain(std::string(HudGroupName(group)));
                actions["hud group " + std::to_string(i + 1)] = [this, group]() {
                    s_hudGroup = group;
                    Show();
                    return true;
                };
            }
            m_pbHudTabs = std::make_shared<bool>(false);
            values["HUD tabs ready"] = TypeExposer<std::function<void(bool)>>::Create([ready = m_pbHudTabs](bool bReady) { *ready = bReady; });
        }
        values["Note"] = Plain(m_content.strNote);
        values["Leave"] = Plain(m_content.strLeave);
        values["Section count"] = Plain((int)m_content.sections.size());
        for (int i = 0; i < (int)m_content.sections.size(); ++i) {
            values["Section " + std::to_string(i + 1)] = Plain(m_content.sections[i]);
            actions["section " + std::to_string(i + 1)] = [this, i]() {
                m_section = i;
                m_strSearch.clear();
                Show();
                return true;
            };
        }
        actions["close"] = CloseAnd([]() {});
        actions["leave"] = CloseAnd(m_content.fnLeave ? m_content.fnLeave : []() {});
        actions["quit"] = CloseAnd(m_content.fnQuit);
        m_options.Create(c_cRows, m_content.options, values, actions, [this](const GameOption& option) { return Press(option); });

        if (m_reset.undo)
            AddBack(values, actions);
        auto ready = std::make_shared<bool>(false);
        if (c_bGroupReset && c_bHudGroups && m_reset.prepareKeys)
            AddReset(values, actions, ready);
        if (!Draw(uiEngine, "global/escapemenu.lua", actions, values))
            return false;
        if (*ready && *m_pbHudTabs) {
            m_content.sections.push_back("Reset");
            if (m_content.strSection == "Reset")
                m_section = (int)m_content.sections.size() - 1;
        }
        Show();
        m_frames.Start([this]() {
            CheckPage();
            const bool moved = m_options.OnFrame();
            if (m_reset.undo && (moved || First() != m_first)) {
                m_first = First();
                m_asking.clear();
                RefreshBack();
            }
        });
        return true;
    }

    //
    // IPopup methods
    //

    void OnClose() override
    {
        FinishReset(m_question, false);
        m_frames.Stop();
        NewPanelPopup::OnClose();
    }

    //
    // IKeyboardInput methods
    //

    // Escape goes back one step: out of the search, then out of the menu
    bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate) override
    {
        if (!ks.bDown)
            return true;
        const int cSections = (int)m_content.sections.size();
        switch (ks.vk) {
        case VK_ESCAPE:
            if (m_question.pending || !m_asking.empty())
                CancelPage();
            else if (IsClassicMenuKey(ks.vk, ks.bDown, ks.bShift, ks.bControl, ks.bAlt) && m_content.fnClassic)
                CloseAnd(m_content.fnClassic)();
            else if (m_strSearch.empty())
                Close();
            else {
                m_strSearch.clear();
                Show();
            }
            break;
        case VK_UP:
        case VK_DOWN:
            m_section = (m_section + (ks.vk == VK_UP ? cSections - 1 : 1)) % cSections;
            m_strSearch.clear();
            Show();
            break;
        case VK_PRIOR:  CancelPage(); m_options.Scroll(1 - c_cRows);  break;
        case VK_NEXT:   CancelPage(); m_options.Scroll(c_cRows - 1);  break;
        default:
            fForceTranslate = true; // so that OnChar gets it
        }
        return true;
    }

    bool OnChar(IInputProvider* pprovider, const KeyState& ks) override
    {
        const int option = m_question.pending || (m_open && !m_asking.empty()) ? -1 : FindKeyOption(m_options.GetOptions(), m_strSearch, ks.vk);
        if (option >= 0)
            Press(m_options.GetOptions()[option]);
        else if (TypeInSearch(m_strSearch, ks.vk))
            Show();
        return true;
    }
};

TRef<IPopup> CreateEscapeMenu(UiEngine& uiEngine, const EscapeMenuContent& content)
{
    TRef<EscapeMenuPopup> ppopup = new EscapeMenuPopup();
    return ppopup->Create(uiEngine, content) ? (IPopup*)ppopup : NULL;
}
