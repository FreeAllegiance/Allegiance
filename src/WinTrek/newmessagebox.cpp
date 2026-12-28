#include "pch.h"
#include "scriptvalue.h"
#include "newmessagebox.h"

#include <chrono>

TRef<Image> DrawNewMessageBox(UiEngine& uiEngine, const MessageBoxContent& content, const std::string& strButtonLook)
{
    const char* szScript = "global/messagebox.lua";
    TRef<SimpleModifiableValue<bool>> pbChecked = new SimpleModifiableValue<bool>(content.bChecked);

    std::map<std::string, std::function<bool()>> actions;
    actions["ok"] = [fnChoose = content.fnChoose]() {
        fnChoose(IDOK);
        return true;
    };
    actions["cancel"] = [fnChoose = content.fnChoose]() {
        fnChoose(IDCANCEL);
        return true;
    };
    actions["check"] = [fnCheck = content.fnCheck, pbChecked]() {
        pbChecked->SetValue(!pbChecked->GetValue());
        fnCheck(pbChecked->GetValue());
        return true;
    };

    std::map<std::string, std::shared_ptr<Exposer>> map;
    map["Text"] = Expose<ZString>(new SimpleModifiableValue<ZString>(content.strText));
    map["Has OK"] = TypeExposer<bool>::Create(content.bOK);
    map["Has cancel"] = TypeExposer<bool>::Create(content.bCancel);
    map["Check box"] = TypeExposer<std::string>::Create(std::string((PCC)content.strCheckBox));
    map["Checked"] = Expose<bool>(pbChecked);
    map["Buttons start look"] = TypeExposer<std::string>::Create(strButtonLook);

    const auto start = std::chrono::steady_clock::now();
    TRef<Image> pimage = uiEngine.LoadImageFromLua(UiScreenConfiguration::Create(szScript, actions, map));
    pimage->Update();
    const bool bEmpty = pimage->GetBounds().GetRect().IsEmpty();
    const auto elapsed = std::chrono::steady_clock::now() - start;
    debugf("Message box: %s took %d ms\n", szScript, (int)std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());

    if (bEmpty) {
        debugf("Message box: %s failed, see lua.log. The old one shows.\n", szScript);
        return nullptr;
    }
    return pimage;
}

class UnseenBox : public IPopup
{
    std::function<void()> m_fnCancel;

public:
    UnseenBox(const std::function<void()>& fnCancel) : m_fnCancel(fnCancel) {}

    Pane* GetPane() override { return NULL; }
    bool FillsWindow() override { return true; }    // so that nobody asks for its size
    bool LetsClicksThrough() override { return true; }
    TRef<Image> GetImage(Engine* pengine) override { return Image::GetEmpty(); }

    bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate) override
    {
        if (ks.bDown && ks.vk == VK_ESCAPE) {
            TRef<UnseenBox> pthis = this; // cancelling closes the box
            const std::function<void()> fnCancel = m_fnCancel;
            fnCancel();
        }
        return true;
    }
};

TRef<IPopup> CreateUnseenBox(const std::function<void()>& fnCancel)
{
    return new UnseenBox(fnCancel);
}
