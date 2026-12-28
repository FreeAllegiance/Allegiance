#include "pch.h"
#include "scriptpopup.h"
#include "optionrows.h"
#include "gamecontrols.h"
#include <lessonkeylist.h>

#include <set>

// How a key or a button is called on the screen, such as "Ctrl+A" or "Thumb 1"
std::string GetKeyName(int vk)
{
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'))
        return std::string(1, (char)vk);
    if (vk >= VK_F1 && vk <= VK_F24)
        return "F" + std::to_string(vk - VK_F1 + 1);
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)
        return "Num " + std::to_string(vk - VK_NUMPAD0);
    switch (vk) {
    case VK_BACK:       return "Backspace";
    case VK_TAB:        return "Tab";
    case VK_RETURN:     return "Enter";
    case VK_ESCAPE:     return "Esc";
    case VK_SPACE:      return "Space";
    case VK_SHIFT:      return "Shift";
    case VK_CONTROL:    return "Ctrl";
    case VK_MENU:       return "Alt";
    case VK_PAUSE:      return "Pause";
    case VK_CAPITAL:    return "Caps Lock";
    case VK_PRIOR:      return "Page Up";
    case VK_NEXT:       return "Page Down";
    case VK_END:        return "End";
    case VK_HOME:       return "Home";
    case VK_LEFT:       return "Left";
    case VK_UP:         return "Up";
    case VK_RIGHT:      return "Right";
    case VK_DOWN:       return "Down";
    case VK_SNAPSHOT:   return "Print Screen";
    case VK_INSERT:     return "Insert";
    case VK_DELETE:     return "Delete";
    case VK_CLEAR:      return "Num 5 (off)";
    case VK_MULTIPLY:   return "Num *";
    case VK_ADD:        return "Num +";
    case VK_SUBTRACT:   return "Num -";
    case VK_DECIMAL:    return "Num .";
    case VK_DIVIDE:     return "Num /";
    case VK_NUMLOCK:    return "Num Lock";
    case VK_SCROLL:     return "Scroll Lock";
    }
    // what is printed on this player's own keyboard
    const UINT ch = ::MapVirtualKey(vk, 2 /* MAPVK_VK_TO_CHAR */) & 0x7fff;
    if (ch > ' ' && ch < 256)
        return std::string(1, (char)ch);
    return "Key " + std::to_string(vk);
}

std::string GetControlName(const ControlKey& key)
{
    if (key.device == c_deviceKeyboard)
        return std::string(key.modifiers & c_controlCtrl ? "Ctrl+" : "") + (key.modifiers & c_controlShift ? "Shift+" : "")
            + (key.modifiers & c_controlAlt ? "Alt+" : "") + GetKeyName(key.code);
    if (key.device == c_deviceMouse) {
        switch (key.code) {
        case 0: return "Left mouse";
        case 1: return "Right mouse";
        case 2: return "Middle mouse";
        case 3: return "Thumb 1 mouse";
        case 4: return "Thumb 2 mouse";
        case 8: return "Wheel down";
        case 9: return "Wheel up";
        }
        return "Mouse " + std::to_string(key.code + 1);
    }
    static const char* const c_szHat[] = { "hat up", "hat right", "hat down", "hat left" };
    return (key.device == 0 ? std::string("Stick ") : "Stick " + std::to_string(key.device + 1) + " ")
        + (key.code < 0 ? std::string(c_szHat[-key.code - 1]) : std::to_string(key.code + 1));
}

//////////////////////////////////////////////////////////////////////////////
//
// The files
//
//////////////////////////////////////////////////////////////////////////////

// Beside the one that the game reads: what the player had before choosing another set of keys, and what came from the older game
static const char* const c_szOwnFile = "inputmap1-own.mdl";
static const char* const c_szOldFile = "inputmap1-old.mdl";

static std::string GetControlPath(const std::string& strFile)
{
    return std::string((PCC)GetModeler()->GetArtPath()) + "\\" + strFile;
}

static bool ReadWholeFile(const std::string& strPath, std::string& strText)
{
    strText.clear();
    FILE* pfile = fopen(strPath.c_str(), "rb");
    if (!pfile)
        return false;
    char buffer[4096];
    for (size_t c; strText.size() < 1024 * 1024 && (c = fread(buffer, 1, sizeof(buffer), pfile)) > 0;)
        strText.append(buffer, c);
    fclose(pfile);
    return true;
}

static bool ReadControls(const std::string& strPath, ControlMap& map)
{
    std::string strText;
    return ReadWholeFile(strPath, strText) && ReadControlFile(strText, TK_Max, map);
}

static bool s_bMoveKeyRead = false;

// The new file takes the place of the old one in one step, so there is always a whole one
static bool SaveControls(const std::string& strFile, const ControlMap& map)
{
    const std::string strPath = GetControlPath(strFile), strNew = strPath + ".new";
    const std::string strText = WriteControlFile(map);
    FILE* pfile = fopen(strNew.c_str(), "wb");
    bool bOK = pfile != NULL;
    if (pfile) {
        bOK = fwrite(strText.data(), 1, strText.size(), pfile) == strText.size();
        bOK = fclose(pfile) == 0 && bOK;
    }
    bOK = bOK && ::MoveFileExA(strNew.c_str(), strPath.c_str(), MOVEFILE_REPLACE_EXISTING);
    if (!bOK)
        debugf("Controls: %s could not be written\n", strPath.c_str());
    s_bMoveKeyRead = false;
    return bOK;
}

static const std::string c_strGameFile = std::string(INPUTMAP_FILE) + ".mdl";

static ControlMap GetUsualControls()
{
    ControlMap map;
    ReadGameControls(DEFAULTINPUTMAP_FILE, map);
    return map;
}

ControlMap GetPlayerControls()
{
    ControlMap map;
    return ReadGameControls(INPUTMAP_FILE, map) ? map : GetUsualControls();
}

std::string GetPlayerKeyName(int command)
{
    const ControlMap map = GetPlayerControls();
    const std::vector<ControlKey>& keys = map.KeysOf(command);
    return keys.empty() ? std::string() : GetControlName(keys.front());
}

const std::string& GetMoveKeyName()
{
    static std::string strKey;
    if (!s_bMoveKeyRead) {
        s_bMoveKeyRead = true;
        strKey = GetPlayerKeyName(TK_ConModeTeleport);
        if (strKey.empty())
            strKey = GetPlayerKeyName(TK_ViewChase);
    }
    return strKey;
}

const std::vector<LessonKey>& GetLessonKeys()
{
    static const std::vector<LessonKey> keys = GetLessonKeyList();
    return keys;
}

std::string GetLessonText(const std::string& strText)
{
    if (strText.find('{') == std::string::npos)
        return strText;
    const ControlMap map = GetLessonControls(GetPlayerControls(), GetLessonKeys(), GetWindow()->GetInputEngine()->GetJoystickCount());
    return FillLessonText(strText, GetLessonKeys(), [&map](int command) {
        // two of them are enough, and a joystick that is there comes first
        std::vector<ControlKey> own = map.KeysOf(command);
        std::stable_partition(own.begin(), own.end(), [](const ControlKey& key) { return key.device >= 0; });
        return own.empty() ? std::string() : GetControlName(own[0]) + (own.size() > 1 ? " or " + GetControlName(own[1]) : "");
    });
}

static void UseControls(TrekInput* ptrekInput)
{
    if (!ptrekInput->LoadMap(INPUTMAP_FILE))
        ptrekInput->LoadMap(DEFAULTINPUTMAP_FILE);
}

static const std::vector<ControlCommand>& GetCommands()
{
    static const std::vector<ControlCommand> commands = GetControlCommands();
    return commands;
}

static std::vector<int> GetCommandNumbers()
{
    std::vector<int> numbers;
    for (const ControlCommand& each : GetCommands())
        if (IsListedCommand(each.command))
            numbers.push_back(each.command);
    return numbers;
}

static std::string GetCommandName(int command)
{
    for (const ControlCommand& each : GetCommands())
        if (each.command == command)
            return each.strName;
    return "another command";
}

// What the older game didn't have, with keys to offer if its usual one is taken
static std::vector<NewCommand> GetNewCommands()
{
    return {
        { TK_FreeLook, { MakeMouseButton(3), MakeMouseButton(4), MakeKey('L'), MakeKey(VK_HOME), MakeKey(VK_CAPITAL), MakeKey('F'), MakeKey(VK_OEM_1) } },
        { TK_ViewNext, { MakeKey('F'), MakeKey(VK_HOME), MakeKey(VK_OEM_PERIOD), MakeKey('L'), MakeKey('M'), MakeKey(VK_F11), MakeKey(VK_OEM_1) } },
        { TK_LookHandOver, { MakeKey('M'), MakeKey(VK_HOME), MakeKey(VK_CAPITAL), MakeKey(VK_OEM_1) } },
        { TK_NextShipView, { MakeKey(VK_F9), MakeKey(VK_F11), MakeKey(VK_OEM_PERIOD), MakeKey(VK_OEM_1) } },
        { TK_LookHere, { MakeKey(VK_OEM_1), MakeKey(VK_OEM_7), MakeKey(VK_HOME), MakeKey(VK_F11), MakeKey(VK_OEM_PERIOD) } },
        { TK_NextSector, { MakeKey(VK_RIGHT), MakeKey(VK_OEM_PERIOD), MakeKey(VK_F11) } },
        { TK_PreviousSector, { MakeKey(VK_LEFT), MakeKey(VK_OEM_COMMA), MakeKey(VK_F12) } },
    };
}

//////////////////////////////////////////////////////////////////////////////
//
// An older Allegiance on this PC. It is only read, never changed.
//
//////////////////////////////////////////////////////////////////////////////

struct OldControls
{
    ControlMap  map;
    std::string strFound;       // "Found in your Steam copy of Allegiance, last changed January 26, 2025."
    int         effects = -1;   // decibels below the loudest, or -1
    int         voices = -1;
};

static std::string GetRegistryText(HKEY hkeyRoot, const char* szKey, const char* szValue)
{
    char buffer[MAX_PATH + 1] = "";
    DWORD cb = MAX_PATH;
    HKEY hkey;
    if (::RegOpenKeyExA(hkeyRoot, szKey, 0, KEY_READ, &hkey) != ERROR_SUCCESS)
        return "";
    DWORD type = 0;
    const bool bFound = ::RegQueryValueExA(hkey, szValue, NULL, &type, (BYTE*)buffer, &cb) == ERROR_SUCCESS && type == REG_SZ;
    ::RegCloseKey(hkey);
    buffer[bFound ? std::min(cb, (DWORD)MAX_PATH) : 0] = 0;
    return buffer;
}

static std::vector<std::string> GetOldFolders()
{
    std::vector<std::string> folders;
    for (HKEY hkeyRoot : { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE })
        for (const char* szVersion : { "1.4", "1.3", "1.2", "1.1", "1.0" }) {
            const std::string strKey = std::string("Software\\Microsoft\\Microsoft Games\\Allegiance\\") + szVersion;
            folders.push_back(GetRegistryText(hkeyRoot, strKey.c_str(), "ArtPath"));
        }
    const std::string strSteam = GetRegistryText(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath");
    if (!strSteam.empty()) {
        std::string strText;
        ReadWholeFile(strSteam + "\\steamapps\\libraryfolders.vdf", strText);
        std::vector<std::string> libraries = ReadSteamFolders(strText);
        libraries.push_back(strSteam);
        for (const std::string& strLibrary : libraries)
            folders.push_back(strLibrary + "\\steamapps\\common\\Allegiance\\Artwork");
    }
    folders.push_back("C:\\Program Files (x86)\\Microsoft Games\\Allegiance\\Artwork");
    folders.push_back("C:\\Program Files\\Microsoft Games\\Allegiance\\Artwork");
    return folders;
}

static std::string GetWholePath(const std::string& strFolder)
{
    char buffer[MAX_PATH + 1];
    const DWORD c = ::GetFullPathNameA(strFolder.c_str(), MAX_PATH, buffer, NULL);
    std::string strPath = c > 0 && c <= MAX_PATH ? std::string(buffer, c) : strFolder;
    while (!strPath.empty() && strPath.back() == '\\')
        strPath.pop_back();
    return ToLowerText(strPath);
}

// The one that was changed last. strFolder: look only there, in the game's folder or its Artwork folder
static bool FindOldControls(OldControls& found, const std::string& strFolder = "")
{
    const std::string strOurs = GetWholePath((PCC)GetModeler()->GetArtPath());
    std::vector<std::string> folders = strFolder.empty() ? GetOldFolders() : std::vector<std::string>{ strFolder, strFolder + "\\Artwork" };
    std::set<std::string> seen;
    bool bFound = false;
    ULONGLONG timeFound = 0;
    for (const std::string& strEach : folders) {
        if (strEach.empty() || GetWholePath(strEach) == strOurs || !seen.insert(GetWholePath(strEach)).second)
            continue;
        const std::string strPath = strEach + "\\" + c_strGameFile;
        WIN32_FILE_ATTRIBUTE_DATA data;
        ControlMap map;
        if (!::GetFileAttributesExA(strPath.c_str(), GetFileExInfoStandard, &data) || !ReadControls(strPath, map))
            continue;
        const ULONGLONG time = ((ULONGLONG)data.ftLastWriteTime.dwHighDateTime << 32) | data.ftLastWriteTime.dwLowDateTime;
        if (bFound && time <= timeFound)
            continue;
        bFound = true;
        timeFound = time;
        found.map = map;

        std::string strWhere = GetWholePath(strEach).find("\\steamapps\\") != std::string::npos ? "Found in your Steam copy of Allegiance" : "Found in " + strEach;
        SYSTEMTIME utc, local;
        static const char* const c_szMonths[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
        if (::FileTimeToSystemTime(&data.ftLastWriteTime, &utc) && ::SystemTimeToTzSpecificLocalTime(NULL, &utc, &local) && local.wMonth >= 1 && local.wMonth <= 12)
            strWhere += std::string(", last changed ") + c_szMonths[local.wMonth - 1] + " " + std::to_string(local.wDay) + ", " + std::to_string(local.wYear);
        found.strFound = strWhere + ".";

        std::string strSettings;
        ReadWholeFile(strEach + "\\..\\config.json", strSettings);
        found.effects = ReadOldSetting(strSettings, "SFXGain", -1);
        found.voices = ReadOldSetting(strSettings, "VoiceOverGain", -1);
    }
    return bFound;
}

bool HasOldControlsToBring()
{
    OldControls old;
    return ::GetFileAttributesA(GetControlPath(c_strGameFile).c_str()) == INVALID_FILE_ATTRIBUTES && FindOldControls(old);
}

//////////////////////////////////////////////////////////////////////////////
//
// The controls screen
//
//////////////////////////////////////////////////////////////////////////////

class ControlsPopup : public NewPanelPopup
{
private:
    static const int c_cColumns = 2;
    static const int c_cRows = 7;
    static const int c_cChips = 5;
    static const int c_cSayButtons = 3;
    static const int c_cOptionRows = 6;
    enum ChipState { ChipHidden, ChipKey, ChipAdd, ChipWaits };
    enum DrawnState { DrawnFree, DrawnUsed, DrawnSelected };
    enum KeySet { SetOwn, SetOld, SetUsual };

    struct Slot
    {
        ScriptText   pname;
        ScriptText   pchips[c_cChips];
        ScriptNumber pstates[c_cChips];
    };

    struct SayButton
    {
        ScriptText            ptext;
        std::function<void()> fnPress;
    };

    // Catches the mouse while the window waits for a key. The left button stays with the script, so that the drawing and "Cancel" can
    // be clicked: the drawing has a left button too.
    class CatchImage : public WrapImage
    {
    private:
        ControlsPopup* m_ppopup;

    public:
        CatchImage(ControlsPopup* ppopup, Image* pimage) :
            WrapImage(pimage),
            m_ppopup(ppopup)
        {
        }

        void Forget() { m_ppopup = NULL; } // the window may still have this image when the popup is gone

        MouseResult HitTest(IInputProvider* pprovider, const Point& point, bool bCaptured) override
        {
            MouseResult result = WrapImage::HitTest(pprovider, point, bCaptured);
            if (m_ppopup && m_ppopup->IsWaiting())
                result.Set(MouseResultHit());
            return result;
        }

        MouseResult Button(IInputProvider* pprovider, const Point& point, int button, bool bCaptured, bool bInside, bool bDown) override
        {
            if (m_ppopup && m_ppopup->IsWaiting() && button != 0) {
                if (bDown)
                    m_ppopup->Press(MakeMouseButton(button));
                return MouseResult();
            }
            return WrapImage::Button(pprovider, point, button, bCaptured, bInside, bDown);
        }
    };

    ControlsContent             m_content;
    ControlMap                  m_map, m_usual, m_old, m_own;
    bool                        m_bHasOld = false, m_bHasOwn = false;
    bool                        m_bUnsaved = false;     // the older keys are only being looked at
    std::vector<ControlMap>     m_undo;
    std::vector<std::string>    m_tabs;
    int                         m_tab = 0;
    int                         m_layer = 0;            // Shift or Ctrl, for the drawn keyboard
    bool                        m_bOnlyChanged = false;
    std::string                 m_strSearch;
    std::vector<int>            m_shown;                // the commands of the list, as places in GetCommands()
    int                         m_first = 0;            // row
    int                         m_selected = -1;        // command
    int                         m_waitCommand = -1;     // waits for a key for this one
    int                         m_waitIndex = 0;        // of its keys
    int                         m_waitAxis = -1;
    std::vector<std::vector<bool>>  m_buttonsBefore;    // of the joysticks, when the wait began
    std::vector<std::vector<float>> m_valuesBefore;
    int                         m_hatBefore = 0;

    std::vector<Slot>           m_slots;
    OptionRows                  m_options;
    SayButton                   m_say[c_cSayButtons];
    std::map<int, ScriptNumber> m_drawnKeys, m_drawnButtons;
    ScriptText                  m_psearch, m_psayBold, m_psay, m_pempty;
    ScriptNumber                m_psayWarns, m_ptab, m_player, m_ponly, m_pundo, m_pset, m_phasOld, m_phasOwn, m_pposition, m_prows, m_plist, m_pspeed, m_pflipped;
    TRef<CatchImage>            m_pimageCatch;
    FrameLoop                   m_frames;

    static int GetTabOf(const std::string& strGroup, std::vector<std::string>& tabs)
    {
        static const std::map<std::string, std::string> c_tabs = {
            { "Turning", "Fly" }, { "Thrust", "Fly" }, { "Weapons", "Fight" }, { "Targeting", "Target" }, { "Camera", "Look around" },
            { "Chat", "Talk and command" }, { "Commands", "Talk and command" }, { "Inventory", "Parts and cargo" }, { "UI Toggles", "Screens" },
        };
        auto found = c_tabs.find(strGroup);
        const std::string strTab = found == c_tabs.end() ? "Other" : found->second;
        return (int)(std::find(tabs.begin(), tabs.end(), strTab) - tabs.begin());
    }

    bool IsOptionTab() const { return m_tab == (int)m_tabs.size() - 1 && m_strSearch.empty() && !m_bOnlyChanged; }

    //
    // What the script shows
    //

    void Say(const std::string& strBold, const std::string& strText, bool bWarns = false, std::vector<std::pair<std::string, std::function<void()>>> buttons = {})
    {
        SetText(m_psayBold, strBold);
        SetText(m_psay, strText);
        SetNumber(m_psayWarns, bWarns ? 1.0f : 0.0f);
        for (int i = 0; i < c_cSayButtons; ++i) {
            const bool bShows = i < (int)buttons.size();
            SetText(m_say[i].ptext, bShows ? buttons[i].first : "");
            m_say[i].fnPress = bShows ? buttons[i].second : nullptr;
        }
    }

    std::string GetNames(int command) const
    {
        std::string strNames;
        const std::vector<ControlKey>& keys = m_map.KeysOf(command);
        for (size_t i = 0; i < keys.size(); ++i)
            strNames += (i == 0 ? "" : i + 1 == keys.size() ? " and " : ", ") + GetControlName(keys[i]);
        return strNames;
    }

    // Which commands the list has. They keep their places while keys change
    void FillList()
    {
        m_shown.clear();
        const std::vector<ControlCommand>& commands = GetCommands();
        std::vector<int> later;     // those without a key, and those that only have a key with the text of the search
        for (int i = 0; i < (int)commands.size(); ++i) {
            const ControlCommand& each = commands[i];
            if (!IsListedCommand(each.command))
                continue;
            if (!m_strSearch.empty()) {
                const SearchHit hit = FindSearch(each.strName, GetNames(each.command), m_strSearch);
                if (hit != SearchHit::None)
                    (hit == SearchHit::Name ? m_shown : later).push_back(i);
            }
            else if (m_bOnlyChanged) {
                if (!m_map.HasSameKeys(each.command, m_usual))
                    m_shown.push_back(i);
            }
            else if (GetTabOf(each.strGroup, m_tabs) == m_tab)
                (m_map.KeysOf(each.command).empty() ? later : m_shown).push_back(i);
        }
        m_shown.insert(m_shown.end(), later.begin(), later.end());
        m_first = 0;
        m_pposition->SetValue(0.0f);
        Refresh();
    }

    int GetRowCount() const { return ((int)m_shown.size() + c_cColumns - 1) / c_cColumns; }

    void Refresh()
    {
        const bool bList = m_strSearch.empty() && !m_bOnlyChanged;
        SetText(m_psearch, m_strSearch);
        SetNumber(m_ptab, (float)(bList ? m_tab : -1));
        SetNumber(m_player, (float)m_layer);
        SetNumber(m_ponly, m_bOnlyChanged ? 1.0f : 0.0f);
        SetNumber(m_pundo, m_undo.empty() ? 0.0f : 1.0f);
        SetNumber(m_plist, IsOptionTab() ? 1.0f : 0.0f);
        SetNumber(m_prows, (float)GetRowCount());
        SetNumber(m_phasOld, m_bHasOld ? 1.0f : 0.0f);
        SetNumber(m_phasOwn, m_bHasOwn ? 1.0f : 0.0f);
        SetNumber(m_pset, (float)GetSet());
        SetText(m_pempty, !m_shown.empty() || IsOptionTab() ? "" : m_bOnlyChanged ? "All keys are Helium Run's." : "No command has that name.");
        SetNumber(m_pspeed, m_content.fnMouseSpeed());
        SetNumber(m_pflipped, m_content.fnFlipped() ? 1.0f : 0.0f);

        for (int i = 0; i < (int)m_slots.size(); ++i) {
            Slot& slot = m_slots[i];
            const int index = m_first * c_cColumns + i;
            const ControlCommand* pcommand = index < (int)m_shown.size() ? &GetCommands()[m_shown[index]] : nullptr;
            SetText(slot.pname, pcommand ? pcommand->strName : "");
            const std::vector<ControlKey> keys = pcommand ? m_map.KeysOf(pcommand->command) : std::vector<ControlKey>();
            for (int chip = 0; chip < c_cChips; ++chip) {
                const bool bWaits = pcommand && m_waitCommand == pcommand->command && m_waitIndex == chip;
                const bool bKey = chip < (int)keys.size();
                const bool bAdd = pcommand && chip == (int)keys.size();
                SetNumber(slot.pstates[chip], (float)(bWaits ? ChipWaits : bKey ? ChipKey : bAdd ? ChipAdd : ChipHidden));
                SetText(slot.pchips[chip], bWaits ? "Press a key" : bKey ? GetControlName(keys[chip]) : bAdd ? (chip == 0 ? "Add" : "+") : "");
            }
        }

        const std::vector<ControlKey>& selected = m_map.KeysOf(m_selected);
        auto fnState = [&](const ControlKey& key) {
            return (float)(std::find(selected.begin(), selected.end(), key) != selected.end() ? DrawnSelected : m_map.CommandOf(key) != -1 ? DrawnUsed : DrawnFree);
        };
        for (auto& each : m_drawnKeys)
            SetNumber(each.second, fnState(MakeKey(each.first, m_layer)));
        for (auto& each : m_drawnButtons)
            SetNumber(each.second, fnState(MakeMouseButton(each.first)));
        m_options.Refresh();
    }

    //
    // Changes
    //

    KeySet GetSet() const
    {
        return m_map == m_usual ? SetUsual : m_bHasOld && m_map == m_old ? SetOld : SetOwn;
    }

    void Save()
    {
        m_bUnsaved = false;
        const bool bOK = SaveControls(c_strGameFile, m_map);
        if (GetSet() == SetOwn) {
            m_own = m_map;
            m_bHasOwn = true;
            SaveControls(c_szOwnFile, m_own);
        }
        if (!bOK)
            Say("These keys could not be saved.", "The file inputmap1.mdl in the Artwork folder can't be written.", true);
    }

    void Remember()
    {
        m_undo.push_back(m_map);
        if (m_undo.size() > 100)
            m_undo.erase(m_undo.begin());
    }

    void StopWaiting()
    {
        m_waitCommand = -1;
        m_waitAxis = -1;
    }

    void Cancel()
    {
        StopWaiting();
        Say("", "Nothing changed.");
        Refresh();
    }

    void Undo()
    {
        if (m_undo.empty())
            return;
        StopWaiting();
        m_map = m_undo.back();
        m_undo.pop_back();
        Say("", "The last change is taken back.");
        Save();
        Refresh();
    }

    void ChooseSet(KeySet set)
    {
        if (set == GetSet() || (set == SetOld && !m_bHasOld) || (set == SetOwn && !m_bHasOwn))
            return;
        StopWaiting();
        Remember();
        const ControlMap map = set == SetUsual ? m_usual : set == SetOld ? m_old : m_own;
        m_map = map;
        Say(set == SetUsual ? "Helium Run's keys." : set == SetOld ? "Your old Allegiance keys." : "Your own keys.", "Saved. Undo brings back the ones before.");
        Save();
        if (m_bOnlyChanged)
            FillList();
        else
            Refresh();
    }

    void WaitFor(int command, int index)
    {
        StopWaiting();
        m_waitCommand = command;
        m_waitIndex = index;
        m_selected = command;
        RememberJoysticks();
        std::vector<std::pair<std::string, std::function<void()>>> buttons;
        if (index < (int)m_map.KeysOf(command).size())
            buttons.push_back({ "No key", [this]() { RemoveKey(); } });
        buttons.push_back({ "Cancel", [this]() { Cancel(); } });
        Say(GetCommandName(command), "Press a key or a mouse button, or click one on the drawing.", false, buttons);
        Refresh();
    }

    void RemoveKey()
    {
        const int command = m_waitCommand;
        const std::vector<ControlKey> keys = m_map.KeysOf(command);
        if (m_waitIndex >= (int)keys.size()) {
            Cancel();
            return;
        }
        Remember();
        m_map.Remove(command, keys[m_waitIndex]);
        StopWaiting();
        Say(GetCommandName(command), m_map.KeysOf(command).empty() ? "has no key now. Saved." : "has one key less. Saved.");
        Save();
        Refresh();
    }

    void Settle(int command, int index, const ControlKey& key, bool bSwap)
    {
        const int other = m_map.CommandOf(key);
        Remember();
        if (bSwap)
            m_map.Swap(command, index, key);
        else
            m_map.Take(command, index, key);
        m_selected = command;
        const std::string strOther = GetNames(other);
        Say(GetCommandName(command), "is now " + GetControlName(key) + ". " + GetCommandName(other) + (strOther.empty() ? " has no key now." : " has " + strOther + ".") + " Saved.");
        Save();
        Refresh();
    }

public:
    bool IsWaiting() const { return m_waitCommand != -1 || m_waitAxis != -1; }

    // A key or a button, pressed or clicked on the drawing
    void Press(const ControlKey& key)
    {
        const std::string strKey = GetControlName(key);
        const int other = m_map.CommandOf(key);
        if (m_waitAxis != -1)
            return;
        if (m_waitCommand == -1) {
            m_selected = other;
            if (other == -1)
                Say(strKey, "does nothing yet.");
            else {
                const std::vector<ControlKey>& keys = m_map.KeysOf(other);
                const int index = (int)(std::find(keys.begin(), keys.end(), key) - keys.begin());
                Say(strKey, GetCommandName(other), false, { { "Change it", [this, other, index]() { WaitFor(other, index); } } });
            }
            Refresh();
            return;
        }

        const int command = m_waitCommand, index = m_waitIndex;
        StopWaiting();
        if (other != -1 && other != command) {
            m_selected = other;
            std::vector<std::pair<std::string, std::function<void()>>> buttons = {
                { "Use it for " + GetCommandName(command), [=]() { Settle(command, index, key, false); } } };
            if (index < (int)m_map.KeysOf(command).size())
                buttons.push_back({ "Swap the two", [=]() { Settle(command, index, key, true); } });
            buttons.push_back({ "Leave it", [this]() { Cancel(); } });
            Say(strKey, "is " + GetCommandName(other) + ".", true, buttons);
        }
        else {
            Remember();
            m_map.Put(command, index, key);
            m_selected = command;
            Say(GetCommandName(command), "is now " + strKey + ". Saved.");
            Save();
        }
        Refresh();
    }

private:
    //
    // The joystick
    //

    int GetHat()
    {
        const ControlAxis& axis = m_map.axes[5];
        JoystickInputStream* pjoystick = axis.joystick >= 0 && axis.joystick < m_content.pinputEngine->GetJoystickCount() ? m_content.pinputEngine->GetJoystick(axis.joystick) : NULL;
        if (!pjoystick || axis.value >= pjoystick->GetValueCount())
            return 0;
        // as TrekInputImpl::GetButtonTrekKeys: 0 is up, 0.5 right, 1 down, -0.5 left, and it rests at -2
        const float value = pjoystick->GetValue(axis.value)->GetValue();
        return value > 0.75f ? -3 : value > 0.25f ? -2 : value > -0.25f ? -1 : value > -0.75f ? -4 : value > -1.25f ? -3 : 0;
    }

    void RememberJoysticks()
    {
        m_buttonsBefore.clear();
        m_valuesBefore.clear();
        for (int i = 0; i < m_content.pinputEngine->GetJoystickCount(); ++i) {
            JoystickInputStream* pjoystick = m_content.pinputEngine->GetJoystick(i);
            m_buttonsBefore.push_back({});
            m_valuesBefore.push_back({});
            for (int button = 0; button < pjoystick->GetButtonCount(); ++button)
                m_buttonsBefore[i].push_back(pjoystick->IsDown(button)->GetValue());
            for (int value = 0; value < pjoystick->GetValueCount(); ++value)
                m_valuesBefore[i].push_back(pjoystick->GetValue(value)->GetValue());
        }
        m_hatBefore = GetHat();
    }

    // Only what changed since the wait began counts, because a throttle or a switch can stand anywhere
    void WatchJoysticks()
    {
        for (int i = 0; i < std::min((int)m_buttonsBefore.size(), m_content.pinputEngine->GetJoystickCount()); ++i) {
            JoystickInputStream* pjoystick = m_content.pinputEngine->GetJoystick(i);
            if (m_waitAxis != -1) {
                for (int value = 0; value < (int)m_valuesBefore[i].size(); ++value) {
                    if (std::abs(pjoystick->GetValue(value)->GetValue() - m_valuesBefore[i][value]) > 0.7f) {
                        SetAxis(i, value);
                        return;
                    }
                }
                continue;
            }
            for (int button = 0; button < (int)m_buttonsBefore[i].size(); ++button) {
                const bool bDown = pjoystick->IsDown(button)->GetValue();
                if (bDown && !m_buttonsBefore[i][button]) {
                    Press({ i, button, 0 });
                    return;
                }
                m_buttonsBefore[i][button] = bDown;
            }
        }
        const int hat = m_waitAxis == -1 ? GetHat() : 0;
        if (hat != 0 && hat != m_hatBefore)
            Press({ m_map.axes[5].joystick, hat, 0 });
    }

    struct AxisText { const char* szName; const char* szAsk; };
    static const AxisText& GetAxisText(int axis)
    {
        static const AxisText c_axes[c_cControlAxes] = {
            { "Turn left and right", "Push the stick left." },
            { "Nose up and down", "Push the stick forward." },
            { "Roll", "Twist the stick, or push what you want to roll with." },
            { "Throttle", "Move the throttle from one end to the other." },
            { "Hat, to look around", "Push the hat to one side." },
            { "Hat, as four buttons", "Push the hat to one side." },
        };
        return c_axes[axis];
    }

    void WaitForAxis(int axis)
    {
        StopWaiting();
        if (m_content.pinputEngine->GetJoystickCount() == 0) {
            Say("No joystick is plugged in.", "Plug it in and open this screen again. What you set for it before is kept.");
            Refresh();
            return;
        }
        m_waitAxis = axis;
        RememberJoysticks();
        Say(GetAxisText(axis).szName, GetAxisText(axis).szAsk, false, { { "None", [this]() { SetAxis(-1, 0); } }, { "Cancel", [this]() { Cancel(); } } });
        Refresh();
    }

    void SetAxis(int joystick, int value)
    {
        const int axis = m_waitAxis;
        StopWaiting();
        if (axis == -1)
            return;
        Remember();
        // one movement does one thing. The hat may do both of its own
        for (int other = 0; other < c_cControlAxes && joystick >= 0; ++other)
            if (other != axis && !(axis >= 4 && other >= 4) && m_map.axes[other].joystick == joystick && m_map.axes[other].value == value)
                m_map.axes[other] = ControlAxis();
        m_map.axes[axis].joystick = joystick;
        m_map.axes[axis].value = value;
        Say(GetAxisText(axis).szName, joystick < 0 ? "is off now. Saved." : "is set. Saved.");
        Save();
        Refresh();
    }

    std::string GetAxisSetting(int axis) const
    {
        const ControlAxis& setting = m_map.axes[axis];
        if (setting.joystick < 0)
            return "Set";
        JoystickInputStream* pjoystick = setting.joystick < m_content.pinputEngine->GetJoystickCount() ? m_content.pinputEngine->GetJoystick(setting.joystick) : NULL;
        if (!pjoystick || setting.value >= pjoystick->GetValueCount())
            return "Not plugged in";
        return (PCC)pjoystick->GetValueDescription(setting.value);
    }

    std::vector<GameOption> GetAllOptions()
    {
        std::vector<GameOption> options = m_content.options;
        options.push_back(MakeButton("", "Bring over old controls", "From an older Allegiance on this PC, or from a folder", "Look for them", m_content.fnBringOver));
        for (int axis = 0; axis < c_cControlAxes; ++axis) {
            GameOption option = MakeButton("", std::string("Joystick: ") + GetAxisText(axis).szName, GetAxisText(axis).szAsk, "", [this, axis]() { WaitForAxis(axis); }, false);
            option.fnText = [this, axis]() { return GetAxisSetting(axis); };
            options.push_back(option);
        }
        return options;
    }

    void OnFrame()
    {
        if (IsWaiting())
            WatchJoysticks();
        if (m_options.OnFrame())
            SetNumber(m_pspeed, m_content.fnMouseSpeed());
        const int first = FirstRowAt(m_pposition->GetValue(), GetRowCount(), c_cRows);
        if (first != m_first) {
            m_first = first;
            Refresh();
        }
    }

    void Scroll(int cRows)
    {
        if (IsOptionTab())
            m_options.Scroll(cRows);
        else if (GetRowCount() > c_cRows)
            m_pposition->SetValue(std::max(0.0f, std::min(1.0f, (float)(m_first + cRows) / (GetRowCount() - c_cRows))));
    }

public:
    // False if the script failed
    bool Create(UiEngine& uiEngine, const ControlsContent& content)
    {
        m_content = content;
        m_usual = GetUsualControls();
        m_map = GetPlayerControls();
        m_bHasOld = ReadControls(GetControlPath(c_szOldFile), m_old);
        m_bHasOwn = ReadControls(GetControlPath(c_szOwnFile), m_own);
        GiveNewerKeys(m_old);
        GiveNewerKeys(m_own);
        if (!m_bHasOwn && GetSet() == SetOwn) {
            m_own = m_map;
            m_bHasOwn = true;
        }
        m_tabs = { "Fly", "Fight", "Target", "Look around", "Talk and command", "Parts and cargo", "Screens", "Other", "Mouse and joystick" };

        ScriptValues values;
        ScriptActions actions;
        auto fnAction = [&actions](const std::string& strName, std::function<void()> fn) { actions[strName] = [fn]() { fn(); return true; }; };

        m_psearch = MakeText(values, "Search");
        m_psayBold = MakeText(values, "Say bold");
        m_psay = MakeText(values, "Say");
        m_psayWarns = MakeNumber(values, "Say warns");
        m_pempty = MakeText(values, "Empty");
        m_ptab = MakeNumber(values, "Tab");
        m_player = MakeNumber(values, "Layer");
        m_ponly = MakeNumber(values, "Only changed");
        m_pundo = MakeNumber(values, "Can undo");
        m_pset = MakeNumber(values, "Key set");
        m_phasOld = MakeNumber(values, "Has old keys");
        m_phasOwn = MakeNumber(values, "Has own keys");
        m_plist = MakeNumber(values, "List shows");
        m_prows = MakeNumber(values, "Row count");
        m_pposition = MakeSharedNumber(values, "Position");
        m_pspeed = MakeNumber(values, "Mouse speed");
        m_pflipped = MakeNumber(values, "Mouse flipped");
        values["Rows"] = Plain(c_cRows);
        values["Tab count"] = Plain((int)m_tabs.size());
        for (int i = 0; i < (int)m_tabs.size(); ++i) {
            values["Tab " + std::to_string(i + 1)] = Plain(m_tabs[i]);
            fnAction("tab " + std::to_string(i + 1), [this, i]() {
                m_tab = i;
                m_strSearch.clear();
                m_bOnlyChanged = false;
                FillList();
            });
        }
        for (int i = 0; i < c_cSayButtons; ++i) {
            m_say[i].ptext = MakeText(values, "Say button " + std::to_string(i + 1));
            fnAction("say " + std::to_string(i + 1), [this, i]() {
                if (const std::function<void()> fnPress = m_say[i].fnPress)
                    fnPress();
            });
        }
        for (int i = 0; i < c_cRows * c_cColumns; ++i) {
            const std::string strSlot = "Command " + std::to_string(i + 1);
            Slot slot;
            slot.pname = MakeText(values, strSlot + " name");
            for (int chip = 0; chip < c_cChips; ++chip) {
                const std::string strChip = strSlot + " key " + std::to_string(chip + 1);
                slot.pchips[chip] = MakeText(values, strChip);
                slot.pstates[chip] = MakeNumber(values, strChip + " state");
                fnAction("change " + std::to_string(i + 1) + " " + std::to_string(chip + 1), [this, i, chip]() {
                    const int index = m_first * c_cColumns + i;
                    if (index < (int)m_shown.size())
                        WaitFor(GetCommands()[m_shown[index]].command, chip);
                });
            }
            m_slots.push_back(slot);
        }
        for (int vk = 1; vk < 256; ++vk) {
            m_drawnKeys[vk] = MakeNumber(values, "Key " + std::to_string(vk));
            values["Key name " + std::to_string(vk)] = Plain(GetKeyName(vk));
            fnAction("key " + std::to_string(vk), [this, vk]() {
                if (vk == VK_SHIFT || vk == VK_CONTROL)
                    SetLayer(vk == VK_SHIFT ? c_controlShift : c_controlCtrl);
                else if (vk != VK_MENU && vk != VK_ESCAPE)
                    Press(MakeKey(vk, m_layer));
            });
        }
        for (int button = 0; button < 10; ++button) {
            m_drawnButtons[button] = MakeNumber(values, "Mouse " + std::to_string(button));
            fnAction("mouse " + std::to_string(button), [this, button]() { Press(MakeMouseButton(button)); });
        }
        fnAction("layer alone", [this]() { SetLayer(0); });
        fnAction("layer shift", [this]() { if (m_layer != c_controlShift) SetLayer(c_controlShift); });
        fnAction("layer ctrl", [this]() { if (m_layer != c_controlCtrl) SetLayer(c_controlCtrl); });
        fnAction("undo", [this]() { Undo(); });
        fnAction("only", [this]() {
            m_bOnlyChanged = !m_bOnlyChanged;
            m_strSearch.clear();
            FillList();
        });
        fnAction("set own", [this]() { ChooseSet(SetOwn); });
        fnAction("set old", [this]() { ChooseSet(SetOld); });
        fnAction("set usual", [this]() { ChooseSet(SetUsual); });
        actions["close"] = m_nextFrame.For([this]() { Finish(); });

        const std::function<bool()> fnLeaves = m_nextFrame.For([this]() {
            TRef<ControlsPopup> pthis = this; // or it is gone after Finish
            Finish(false);
            m_content.fnBringOver();
        });
        m_options.Create(c_cOptionRows, GetAllOptions(), values, actions, [this, fnLeaves](const GameOption& option) {
            if (option.bCloses)
                return fnLeaves();
            option.fnPress();
            Refresh();
            return true;
        });

        if (!Draw(uiEngine, "global/controls.lua", actions, values))
            return false;
        m_pimageCatch = new CatchImage(this, m_pimage);

        std::vector<int> all;
        for (int i = 0; i < (int)m_options.GetOptions().size(); ++i)
            all.push_back(i);
        m_options.Show(all);

        OldControls old;
        if (content.bLookAtOld && FindOldControls(old, content.strOldFolder)) {
            // a free key for each new command, as the question would give it
            const std::vector<ControlClash> clashes = AddNewCommands(old.map, m_usual, GetNewCommands());
            const std::vector<int> picks = PickFreeKeys(clashes);
            for (size_t i = 0; i < clashes.size(); ++i)
                if (picks[i] != -1)
                    old.map.Put(clashes[i].command, -1, clashes[i].free[picks[i]]);
            Remember();
            m_map = m_old = old.map;
            m_bHasOld = true;
            m_bUnsaved = true;
            m_bOnlyChanged = true;
            Say("Your old Allegiance keys.", "Here is what differs from Helium Run's.", false, {
                { "Keep them", [this]() {
                    SaveControls(c_szOldFile, m_old);
                    Say("Your old keys are set.", "Click a command to change it.");
                    Save();
                    Refresh();
                } },
                { "Use Helium Run's", [this]() {
                    m_map = m_usual;
                    m_bOnlyChanged = false;
                    Say("Helium Run's keys.", "Your old ones stay where they were.");
                    Save();
                    FillList();
                } },
            });
        }
        else
            Say("", std::string(GetSet() == SetUsual ? "Helium Run's keys." : GetSet() == SetOld ? "Your old Allegiance keys." : "Your own keys.")
                + " Click a key to see what it does, or a command to change it.");
        FillList();
        m_frames.Start([this]() { OnFrame(); });
        return true;
    }

    void SetLayer(int layer)
    {
        m_layer = m_layer == layer ? 0 : layer;
        Refresh();
    }

    void Finish(bool bAfter = true)
    {
        TRef<ControlsPopup> pthis = this;
        Close();
        if (bAfter && m_content.fnAfter)
            m_content.fnAfter();
    }

    //
    // IPopup methods
    //

    TRef<Image> GetImage(Engine* pengine) override { return (Image*)(CatchImage*)m_pimageCatch; }

    void OnClose() override
    {
        m_frames.Stop();
        m_pimageCatch->Forget();
        NewPanelPopup::OnClose();
        UseControls(m_content.ptrekInput);
    }

    //
    // IKeyboardInput methods
    //

    bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate) override
    {
        if (!ks.bDown)
            return true;
        if (IsWaiting()) {
            if (ks.vk == VK_ESCAPE)
                Cancel();
            else if (ks.vk != VK_MENU && ks.vk != VK_CONTROL && ks.vk != VK_SHIFT && ks.vk > 0 && ks.vk < 256)
                Press(MakeKey(ks.vk, (ks.bShift ? c_controlShift : 0) | (ks.bControl ? c_controlCtrl : 0) | (ks.bAlt ? c_controlAlt : 0)));
            return true;
        }
        switch (ks.vk) {
        case VK_ESCAPE:
            if (m_strSearch.empty())
                Finish();
            else {
                m_strSearch.clear();
                FillList();
            }
            break;
        case VK_UP:     Scroll(-1);         break;
        case VK_DOWN:   Scroll(1);          break;
        case VK_PRIOR:  Scroll(1 - c_cRows); break;
        case VK_NEXT:   Scroll(c_cRows - 1); break;
        case 'Z':
            if (ks.bControl) {
                Undo();
                break;
            }
            // or else it is typed
        default:
            fForceTranslate = true; // so that OnChar gets it
        }
        return true;
    }

    bool OnChar(IInputProvider* pprovider, const KeyState& ks) override
    {
        if (!IsWaiting() && TypeInSearch(m_strSearch, ks.vk)) {
            m_bOnlyChanged = false;
            FillList();
        }
        return true;
    }
};

TRef<IPopup> CreateControlsPopup(UiEngine& uiEngine, const ControlsContent& content)
{
    TRef<ControlsPopup> ppopup = new ControlsPopup();
    return ppopup->Create(uiEngine, content) ? (IPopup*)ppopup : NULL;
}

//////////////////////////////////////////////////////////////////////////////
//
// "Fly with your old Allegiance controls?"
//
//////////////////////////////////////////////////////////////////////////////

class OldControlsPopup : public NewPanelPopup
{
private:
    enum Step { StepAsk, StepClash, StepReady, StepUsual, StepFolder };
    static const int c_cClashes = 2;
    static const int c_cFree = 3;

    OldControlsContent          m_content;
    OldControls                 m_found;
    ControlMap                  m_usual;
    std::vector<ControlClash>   m_clashes;
    std::vector<int>            m_picks;
    std::string                 m_strFolder;    // being typed
    std::string                 m_strFoundIn;   // the folder that was typed for what was found, or empty
    Step                        m_step = StepAsk;

    ScriptNumber                m_pstep, m_pcountClashes, m_ppicks[c_cClashes];
    ScriptText                  m_pfound, m_pcountKeys, m_pcountChanged, m_pready, m_pfolder, m_pfolderSays;
    ScriptText                  m_pclashNames[c_cClashes], m_pclashTexts[c_cClashes], m_pfree[c_cClashes][c_cFree];

    void ShowStep(Step step)
    {
        m_step = step;
        SetNumber(m_pstep, (float)step);
    }

    void UseFound()
    {
        SetText(m_pfound, m_found.strFound);
        const std::vector<int> commands = GetCommandNumbers();
        SetText(m_pcountKeys, std::to_string(CountWithKeys(m_found.map, commands)));
        SetText(m_pcountChanged, std::to_string(CountChanged(m_found.map, m_usual, commands)));
        m_clashes = AddNewCommands(m_found.map, m_usual, GetNewCommands());
        m_clashes.erase(std::remove_if(m_clashes.begin(), m_clashes.end(), [](const ControlClash& clash) { return clash.free.empty(); }), m_clashes.end());
        m_clashes.resize(std::min((int)m_clashes.size(), c_cClashes));
        m_picks = PickFreeKeys(m_clashes);
        SetNumber(m_pcountClashes, (float)m_clashes.size());
        for (int i = 0; i < (int)m_clashes.size(); ++i) {
            const ControlClash& clash = m_clashes[i];
            SetText(m_pclashNames[i], clash.command == TK_FreeLook ? "Look around while you fly (hold)" : GetCommandName(clash.command));
            SetText(m_pclashTexts[i], "Helium Run uses " + GetControlName(clash.usual) + ". Yours: " + GetCommandName(clash.other) + ".");
            for (int free = 0; free < c_cFree; ++free)
                SetText(m_pfree[i][free], free < (int)clash.free.size() ? GetControlName(clash.free[free]) : "");
        }
        ShowPicks();
        ShowStep(StepAsk);
    }

    void ShowPicks()
    {
        for (int i = 0; i < (int)m_picks.size(); ++i)
            SetNumber(m_ppicks[i], (float)m_picks[i]);
    }

    void Pick(int clash, int free)
    {
        if (clash >= (int)m_clashes.size() || free >= (int)m_clashes[clash].free.size())
            return;
        const ControlKey key = m_clashes[clash].free[free];
        m_picks[clash] = free;
        // the other one can't have it too
        for (int i = 0; i < (int)m_clashes.size(); ++i) {
            if (i == clash || m_picks[i] == -1 || !(m_clashes[i].free[m_picks[i]] == key))
                continue;
            m_picks[i] = -1;
            for (int each = 0; each < (int)m_clashes[i].free.size() && m_picks[i] == -1; ++each)
                if (!(m_clashes[i].free[each] == key))
                    m_picks[i] = each;
        }
        ShowPicks();
    }

    void BringOver()
    {
        ControlMap map = m_found.map;
        std::string strReady = "Your old keys are set.";
        for (int i = 0; i < (int)m_clashes.size(); ++i) {
            if (m_picks[i] == -1)
                continue;
            const ControlKey key = m_clashes[i].free[m_picks[i]];
            map.Put(m_clashes[i].command, -1, key);
            strReady += m_clashes[i].command == TK_FreeLook ? " Hold " + GetControlName(key) + " to look around." : " " + GetControlName(key) + " is " + GetCommandName(m_clashes[i].command) + ".";
        }

        // what the player had here stays one click away in Controls
        ControlMap own;
        if (ReadGameControls(INPUTMAP_FILE, own) && !(own == m_usual) && !(own == map))
            SaveControls(c_szOwnFile, own);
        const bool bSaved = SaveControls(c_strGameFile, map) && SaveControls(c_szOldFile, map);
        if (!bSaved)
            strReady = "The keys could not be saved: the file inputmap1.mdl in the Artwork folder can't be written.";
        else if (m_found.effects >= 0 && m_found.voices >= 0) {
            m_content.fnSetVolume(m_found.effects, m_found.voices);
            strReady += " Your sound levels came over too.";
        }
        UseControls(m_content.ptrekInput);
        if (bSaved)
            m_content.fnAnswered();
        SetText(m_pready, strReady);
        ShowStep(StepReady);
    }

    void LookIn()
    {
        OldControls found;
        // a path that was copied from Explorer has quotation marks around it
        std::string strFolder = m_strFolder;
        strFolder.erase(std::remove(strFolder.begin(), strFolder.end(), '"'), strFolder.end());
        if (!strFolder.empty() && FindOldControls(found, strFolder)) {
            m_found = found;
            m_strFoundIn = strFolder;
            UseFound();
        }
        else
            SetText(m_pfolderSays, "There are no controls of Allegiance in that folder.");
    }

    void SetFolder(const std::string& strFolder)
    {
        m_strFolder = strFolder;
        SetText(m_pfolder, strFolder);
        SetText(m_pfolderSays, "");
    }

    void Paste()
    {
        if (!::OpenClipboard(NULL))
            return;
        if (HANDLE hdata = ::GetClipboardData(CF_TEXT)) {
            if (const char* szText = (const char*)::GlobalLock(hdata)) {
                std::string strText(szText, strnlen(szText, MAX_PATH));
                strText = strText.substr(0, strText.find_first_of("\r\n"));
                SetFolder(strText);
                ::GlobalUnlock(hdata);
            }
        }
        ::CloseClipboard();
    }

    void Finish()
    {
        TRef<OldControlsPopup> pthis = this;
        Close();
        if (m_content.fnAfter)
            m_content.fnAfter();
    }

public:
    bool Create(UiEngine& uiEngine, const OldControlsContent& content)
    {
        m_content = content;
        const bool bFound = FindOldControls(m_found);
        if (!bFound && content.bFirstStart)
            return false;
        m_usual = GetUsualControls();

        ScriptValues values;
        ScriptActions actions;
        auto fnAction = [&actions](const std::string& strName, std::function<void()> fn) { actions[strName] = [fn]() { fn(); return true; }; };
        m_pstep = MakeNumber(values, "Step");
        m_pfound = MakeText(values, "Found");
        m_pcountKeys = MakeText(values, "Commands with a key");
        m_pcountChanged = MakeText(values, "Commands that differ");
        m_pcountClashes = MakeNumber(values, "Clash count");
        m_pready = MakeText(values, "Ready");
        m_pfolder = MakeText(values, "Folder");
        m_pfolderSays = MakeText(values, "Folder says");
        for (int i = 0; i < c_cClashes; ++i) {
            const std::string strClash = "Clash " + std::to_string(i + 1);
            m_pclashNames[i] = MakeText(values, strClash + " name");
            m_pclashTexts[i] = MakeText(values, strClash + " text");
            m_ppicks[i] = MakeNumber(values, strClash + " pick");
            for (int free = 0; free < c_cFree; ++free) {
                m_pfree[i][free] = MakeText(values, strClash + " key " + std::to_string(free + 1));
                fnAction("pick " + std::to_string(i + 1) + " " + std::to_string(free + 1), [this, i, free]() { Pick(i, free); });
            }
        }
        values["First start"] = Plain(content.bFirstStart);
        fnAction("use old", [this]() {
            if (m_clashes.empty())
                BringOver();
            else
                ShowStep(StepClash);
        });
        fnAction("bring over", [this]() { BringOver(); });
        fnAction("back", [this]() { ShowStep(StepAsk); });
        fnAction("folder", [this]() { ShowStep(StepFolder); });
        fnAction("look in", [this]() { LookIn(); });
        fnAction("paste", [this]() { Paste(); });
        actions["look"] = m_nextFrame.For([this]() {
            TRef<OldControlsPopup> pthis = this;
            m_content.fnAnswered();
            Close();
            m_content.fnLook(m_strFoundIn);
        });
        fnAction("use usual", [this]() {
            m_content.fnAnswered();
            ShowStep(StepUsual);
        });
        actions["close"] = m_nextFrame.For([this]() { Finish(); });

        if (!Draw(uiEngine, "global/oldcontrols.lua", actions, values))
            return false;
        if (bFound)
            UseFound();
        else {
            SetText(m_pfolderSays, "No older Allegiance with its own controls was found.");
            ShowStep(StepFolder);
        }
        return true;
    }

    //
    // IKeyboardInput methods
    //

    bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate) override
    {
        if (!ks.bDown)
            return true;
        if (ks.vk == VK_ESCAPE)
            Finish(); // at the first start, it is asked again next time
        else if (m_step == StepFolder && ks.vk == 'V' && ks.bControl)
            Paste();
        else if (m_step == StepFolder && ks.vk == VK_RETURN)
            LookIn();
        else if (m_step == StepFolder)
            fForceTranslate = true;
        else if (ks.vk == VK_RETURN && (m_step == StepReady || m_step == StepUsual))
            Finish();
        return true;
    }

    bool OnChar(IInputProvider* pprovider, const KeyState& ks) override
    {
        if (m_step != StepFolder)
            return true;
        if (ks.vk == VK_BACK) {
            if (!m_strFolder.empty())
                SetFolder(m_strFolder.substr(0, m_strFolder.size() - 1));
        }
        else if (ks.vk >= ' ' && ks.vk != 127 && ks.vk < 256 && m_strFolder.size() < MAX_PATH)
            SetFolder(m_strFolder + (char)ks.vk);
        return true;
    }
};

TRef<IPopup> CreateOldControlsPopup(UiEngine& uiEngine, const OldControlsContent& content)
{
    TRef<OldControlsPopup> ppopup = new OldControlsPopup();
    return ppopup->Create(uiEngine, content) ? (IPopup*)ppopup : NULL;
}
