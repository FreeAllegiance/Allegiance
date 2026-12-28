#ifndef _scriptpopup_h_
#define _scriptpopup_h_

//////////////////////////////////////////////////////////////////////////////
//
// A popup that a script draws, as large as the window. The panels in
// newpanels.cpp, controlspanel.cpp and escapemenu.cpp are made from it.
//
//////////////////////////////////////////////////////////////////////////////

#include "scriptvalue.h"
#include "newpanels.h"

#include <chrono>

typedef std::map<std::string, std::shared_ptr<Exposer>> ScriptValues;

inline std::shared_ptr<Exposer> Plain(bool value) { return TypeExposer<bool>::Create(value); }
inline std::shared_ptr<Exposer> Plain(int value) { return TypeExposer<float>::Create((float)value); }
inline std::shared_ptr<Exposer> Plain(const std::string& value) { return TypeExposer<std::string>::Create(value); }

typedef TRef<SimpleModifiableValue<ZString>> ScriptText;
typedef TRef<SimpleModifiableValue<float>> ScriptNumber;

inline ScriptText MakeText(ScriptValues& values, const std::string& strName)
{
    ScriptText ptext = new SimpleModifiableValue<ZString>("");
    values[strName] = Expose<ZString>(ptext);
    return ptext;
}

inline ScriptNumber MakeNumber(ScriptValues& values, const std::string& strName, float value = 0)
{
    ScriptNumber pnumber = new SimpleModifiableValue<float>(value);
    values[strName] = Expose<float>(pnumber);
    return pnumber;
}

// One that the script changes too, such as where a scroll bar is
inline ScriptNumber MakeSharedNumber(ScriptValues& values, const std::string& strName, float value = 0)
{
    ScriptNumber pnumber = new SimpleModifiableValue<float>(value);
    values[strName] = TypeExposer<TRef<SimpleModifiableValue<float>>>::Create(pnumber);
    return pnumber;
}

inline void SetText(SimpleModifiableValue<ZString>* ptext, const std::string& strText) { SetIfChanged<ZString>(ptext, ZString(strText.c_str())); }
inline void SetNumber(SimpleModifiableValue<float>* pnumber, float value) { SetIfChanged<float>(pnumber, value); }

// Calls a function about once in each frame, outside of the drawing, from Start until Stop
class FrameLoop
{
private:
    TRef<IEventSink>      m_psink;
    std::shared_ptr<bool> m_pbRuns;

public:
    void Start(std::function<void()> fnFrame)
    {
        Stop();
        m_pbRuns = std::make_shared<bool>(true);
        m_psink = new CallbackSink([fnFrame, pbRuns = m_pbRuns]() {
            if (*pbRuns)
                fnFrame();
            return *pbRuns; // false if the function itself called Stop
        });
        // not 0: the window calls a timer again and again until the clock has moved
        ((ITimerEventSource*)GetWindow())->AddSink(m_psink, 0.01f);
    }

    void Stop()
    {
        if (m_psink) {
            *m_pbRuns = false;
            ((ITimerEventSource*)GetWindow())->RemoveSink(m_psink);
            m_psink = NULL;
        }
    }
};

typedef std::map<std::string, std::function<bool()>> ScriptActions;

class NewPanelPopup : public IPopup
{
protected:
    TRef<Image>     m_pimage;       // as large as the window
    NextFrameCall   m_nextFrame;    // for the buttons

    void Close()
    {
        TRef<NewPanelPopup> pthis = this;
        if (m_ppopupOwner)
            m_ppopupOwner->ClosePopup(this);
        else
            m_pcontainer->ClosePopup(this);
    }

    bool Draw(UiEngine& uiEngine, const char* szScript, const ScriptActions& actions, const ScriptValues& values)
    {
        const auto start = std::chrono::steady_clock::now();
        m_pimage = uiEngine.LoadImageFromLua(UiScreenConfiguration::Create(szScript, actions, values));
        m_pimage->Update();
        const bool bEmpty = m_pimage->GetBounds().GetRect().IsEmpty();
        const auto elapsed = std::chrono::steady_clock::now() - start;
        debugf("Panel: %s took %d ms\n", szScript, (int)std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
        if (bEmpty)
            debugf("Panel: %s failed, see lua.log. The old one shows.\n", szScript);
        return !bEmpty;
    }

public:
    static TRef<IPopup> Create(UiEngine& uiEngine, const char* szScript, const ScriptValues& values)
    {
        TRef<NewPanelPopup> ppopup = new NewPanelPopup();
        const ScriptActions actions = { { "close", ppopup->m_nextFrame.For([ppopup = (NewPanelPopup*)ppopup]() { ppopup->Close(); }) } };
        return ppopup->Draw(uiEngine, szScript, actions, values) ? (IPopup*)ppopup : NULL;
    }

    //
    // IPopup methods
    //

    Pane* GetPane() override { return NULL; }
    bool FillsWindow() override { return true; }
    TRef<Image> GetImage(Engine* pengine) override { return m_pimage; }

    void OnClose() override
    {
        m_nextFrame.Forget();
    }

    //
    // IKeyboardInput methods
    //

    bool OnChar(IInputProvider* pprovider, const KeyState& ks) override
    {
        return true;
    }

    bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate) override
    {
        if (ks.bDown && (ks.vk == VK_ESCAPE || ks.vk == VK_RETURN))
            Close();
        return true;
    }
};

#endif
