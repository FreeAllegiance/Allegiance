#ifndef _optionrows_h_
#define _optionrows_h_

//////////////////////////////////////////////////////////////////////////////
//
// The lines with settings of the Escape menu and of the controls screen. The
// script draws a fixed number of rows (create_option_rows in
// Artwork/global/menuparts.lua), and this fills them with the settings that
// the scroll bar has reached.
//
//////////////////////////////////////////////////////////////////////////////

#include "scriptpopup.h"

class OptionRows
{
private:
    struct Row
    {
        ScriptText   pname, pdescription, ptext;
        ScriptNumber pkind, pon, pfraction;
        float        fraction;      // what pfraction was given, so a change by the script shows
    };

    std::vector<GameOption> m_options;
    std::vector<int>        m_found;
    std::vector<Row>        m_rows;
    ScriptNumber            m_pposition, m_pcount;
    int                     m_first = 0;
    int                     m_moved = -1;   // the row whose slider moved last

    const GameOption* GetOption(int row) const
    {
        const int index = m_first + row;
        return index < (int)m_found.size() ? &m_options[m_found[index]] : nullptr;
    }

    // After fnSet, because its own text says what the setting is now
    static std::string GetSliderText(const GameOption& option, float fraction)
    {
        return option.fnText ? option.fnText() : std::to_string((int)(fraction * 100 + 0.5f));
    }

public:
    // fnPress gets the setting whose button was clicked, while the script still runs
    void Create(int cRows, std::vector<GameOption> options, ScriptValues& values, ScriptActions& actions, std::function<bool(const GameOption&)> fnPress)
    {
        m_options = std::move(options);
        values["Option rows"] = Plain(cRows);
        m_pposition = MakeSharedNumber(values, "Option position");
        m_pcount = MakeNumber(values, "Option count");
        for (int i = 0; i < cRows; ++i) {
            const std::string strRow = "Option " + std::to_string(i + 1) + " ";
            Row row;
            row.pname = MakeText(values, strRow + "name");
            row.pdescription = MakeText(values, strRow + "description");
            row.ptext = MakeText(values, strRow + "text");
            row.pkind = MakeNumber(values, strRow + "kind");
            row.pon = MakeNumber(values, strRow + "on");
            row.pfraction = MakeSharedNumber(values, strRow + "fraction");
            row.fraction = 0;
            m_rows.push_back(row);
            actions["press option " + std::to_string(i + 1)] = [this, i, fnPress]() {
                const GameOption* poption = GetOption(i);
                return !poption || !poption->fnPress || fnPress(*poption);
            };
        }
    }

    const std::vector<GameOption>& GetOptions() const { return m_options; }
    int GetFoundCount() const { return (int)m_found.size(); }

    void Show(const std::vector<int>& found)
    {
        m_found = found;
        m_first = 0;
        m_pposition->SetValue(0.0f);
        SetNumber(m_pcount, (float)found.size());
        Refresh();
    }

    // Without the row that moved last, if bOthers: the mouse holds that one, and a setting in whole steps would pull it back
    void Refresh(bool bOthers = false)
    {
        for (int i = 0; i < (int)m_rows.size(); ++i) {
            if (bOthers && i == m_moved)
                continue;
            Row& row = m_rows[i];
            const GameOption* poption = GetOption(i);
            SetNumber(row.pkind, (float)(poption ? (int)poption->kind : 0));
            SetText(row.pname, poption ? poption->strName : "");
            SetText(row.pdescription, poption ? poption->strDescription : "");
            if (!poption)
                continue;
            const bool bOn = poption->fnIsOn && poption->fnIsOn();
            SetNumber(row.pon, bOn ? 1.0f : 0.0f);
            if (poption->kind == OptionKind::Slider) {
                row.fraction = poption->fnGet();
                SetNumber(row.pfraction, row.fraction);
                SetText(row.ptext, GetSliderText(*poption, row.fraction));
            }
            else
                SetText(row.ptext, poption->kind == OptionKind::Switch ? (bOn ? "On" : "Off") : poption->fnText ? poption->fnText() : "");
        }
    }

    // What the script changed since the last frame: the scroll bar or a slider. True if a slider moved
    bool OnFrame()
    {
        const int first = FirstRowAt(m_pposition->GetValue(), (int)m_found.size(), (int)m_rows.size());
        if (first != m_first) {
            m_first = first;
            Refresh();
            return false;
        }
        bool bMoved = false;
        for (int i = 0; i < (int)m_rows.size(); ++i) {
            Row& row = m_rows[i];
            const GameOption* poption = GetOption(i);
            if (!poption || poption->kind != OptionKind::Slider || row.pfraction->GetValue() == row.fraction)
                continue;
            row.fraction = row.pfraction->GetValue();
            poption->fnSet(row.fraction);
            SetText(row.ptext, GetSliderText(*poption, row.fraction));
            m_moved = i;
            bMoved = true;
        }
        return bMoved;
    }

    void Scroll(int cRows)
    {
        const int cHidden = (int)m_found.size() - (int)m_rows.size();
        if (cHidden > 0)
            m_pposition->SetValue(std::max(0.0f, std::min(1.0f, (float)(m_first + cRows) / cHidden)));
    }
};

// Text typed into the search box of a popup. True if it changed
inline bool TypeInSearch(std::string& strSearch, int ch)
{
    if (ch == VK_BACK) {
        if (strSearch.empty())
            return false;
        strSearch.pop_back();
        return true;
    }
    if (ch < ' ' || ch == 127 || ch > 255 || strSearch.size() >= 40 || (ch == ' ' && strSearch.empty()))
        return false;
    strSearch += (char)ch;
    return true;
}

#endif
