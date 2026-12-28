#include "pch.h"
#include "scriptpopup.h"
#include "gamecontrols.h"
#include "helpkeys.h"

//////////////////////////////////////////////////////////////////////////////
//
// The help of the new screens (F1): what each key does, from the player's own
// keys. Its layout is Artwork/global/help.lua: a keyboard in a large window,
// and lists in a small one, where the text on the keys would be too small.
//
//////////////////////////////////////////////////////////////////////////////

namespace {
    // What stands on the keys. Commands that aren't here have the name that the controls screen gives them.
    const HelpCommand c_texts[] = {
        { TK_PitchUp,            "Nose up",           c_helpFlying },
        { TK_PitchDown,          "Nose down",         c_helpFlying },
        { TK_YawLeft,            "Turn left",         c_helpFlying },
        { TK_YawRight,           "Turn right",        c_helpFlying },
        { TK_RollLeft,           "Roll left",         c_helpFlying },
        { TK_RollRight,          "Roll right",        c_helpFlying },
        { TK_RollModifier,       "Roll by mouse",     c_helpFlying },
        { TK_ToggleMouse,        "Mouse mode",        c_helpFlying },
        { TK_ThrustForward,      "Thrust forward",    c_helpFlying },
        { TK_ThrustBackward,     "Thrust back",       c_helpFlying },
        { TK_ThrustLeft,         "Thrust left",       c_helpFlying },
        { TK_ThrustRight,        "Thrust right",      c_helpFlying },
        { TK_ThrustUp,           "Thrust up",         c_helpFlying },
        { TK_ThrustDown,         "Thrust down",       c_helpFlying },
        { TK_FireBooster,        "Boost",             c_helpFlying },
        { TK_ThrottleUp,         "Higher speed",      c_helpFlying },
        { TK_ThrottleDown,       "Lower speed",       c_helpFlying },
        { TK_ThrottleZero,       "Set speed to zero", c_helpFlying },
        { TK_Throttle33,         "Speed 33%",         c_helpFlying },
        { TK_Throttle66,         "Speed 66%",         c_helpFlying },
        { TK_ThrottleFull,       "Full speed",        c_helpFlying },
        { TK_LockVector,         "Vector lock",       c_helpFlying },
        { TK_ToggleAutoPilot,    "Autopilot",         c_helpFlying },
        { TK_MatchSpeed,         "Match speed",       c_helpFlying },

        { TK_FireWeapon,         "Fire guns",         c_helpGear },
        { TK_FireMissile,        "Fire missile",      c_helpGear },
        { TK_PrevWeapon,         "Previous weapon",   c_helpGear },
        { TK_NextWeapon,         "Next weapon",       c_helpGear },
        { TK_ToggleGroupFire,    "Group fire",        c_helpGear },
        { TK_Reload,             "Reload",            c_helpGear },
        { TK_DropMine,           "Deploy mine",       c_helpGear },
        { TK_DropChaff,          "Chaff",             c_helpGear },
        { TK_ToggleCloak,        "Cloak",             c_helpGear },
        { TK_NextCargo,          "Cycle cargo",       c_helpGear },
        { TK_DropCargo,          "Drop cargo",        c_helpGear },
        { TK_ToggleWeapon1,      "Toggle weapon",     c_helpGear },
        { TK_ToggleWeapon2,      "Toggle weapon",     c_helpGear },
        { TK_ToggleWeapon3,      "Toggle weapon",     c_helpGear },
        { TK_ToggleWeapon4,      "Toggle weapon",     c_helpGear },
        { TK_Ripcord,            "Ripcord",           c_helpGear },
        { TK_Suicide,            "Eject",             c_helpGear },

        { TK_QuickChatMenu,      "Voice chat",        c_helpTargets },
        { TK_StartChat,          "Open chat",         c_helpTargets },
        { TK_ChatPageUp,         "Scroll chat",       c_helpTargets },
        { TK_ChatPageDown,       "Scroll chat",       c_helpTargets },
        { TK_AcceptCommand,      "Accept order",      c_helpTargets },
        { TK_ClearCommand,       "Clear order",       c_helpTargets },
        { TK_RejectCommand,      "Reject order",      c_helpTargets },
        { TK_ExecuteCommand,     "Carry out order",   c_helpTargets },
        { TK_VoteYes,            "Vote yes",          c_helpTargets },
        { TK_VoteNo,             "Vote no",           c_helpTargets },
        { TK_Target,             "Next target",       c_helpTargets },
        { TK_TargetNearest,      "Closest target",    c_helpTargets },
        { TK_TargetPrev,         "Previous target",   c_helpTargets },
        { TK_TargetNothing,      "No target",         c_helpTargets },
        { TK_TargetSelf,         "Target yourself",   c_helpTargets },
        { TK_TargetCommand,      "Order's target",    c_helpTargets },
        { TK_TargetCenter,       "Target center",     c_helpTargets },
        { TK_TargetHostile,      "Who hit you",       c_helpTargets },
        { TK_TargetEnemy,        "Target enemy",      c_helpTargets },
        { TK_TargetEnemyBase,    "Enemy base",        c_helpTargets },
        { TK_TargetEnemyMiner,   "Enemy miner",       c_helpTargets },
        { TK_TargetEnemyBomber,  "Enemy bomber",      c_helpTargets },
        { TK_TargetEnemyFighter, "Enemy fighter",     c_helpTargets },
        { TK_TargetEnemyConstructor,    "Enemy builder",    c_helpTargets },
        { TK_TargetFriendly,            "Target friendly",  c_helpTargets },
        { TK_TargetFriendlyBase,        "Friendly base",    c_helpTargets },
        { TK_TargetFriendlyMiner,       "Friendly miner",   c_helpTargets },
        { TK_TargetFriendlyBomber,      "Friendly bomber",  c_helpTargets },
        { TK_TargetFriendlyFighter,     "Friendly fighter", c_helpTargets },
        { TK_TargetFriendlyLifepod,     "Friendly pod",     c_helpTargets },
        { TK_TargetFriendlyConstructor, "Friendly builder", c_helpTargets },

        { TK_MainMenu,           "Game menu",         c_helpScreens },
        { TK_Help,               "Help",              c_helpScreens },
        { TK_ConModeCombat,      "Flight view",       c_helpScreens },
        { TK_ConModeCommand,     "Command view",      c_helpScreens },
        { TK_ConModeInventory,   "Loadout",           c_helpScreens },
        { TK_ConModeInvest,      "Tech menu",         c_helpScreens },
        { TK_ConModeTeam,        "Team",              c_helpScreens },
        { TK_ConModeMiniTeam,    "Small team list",   c_helpScreens },
        { TK_ConModeNav,         "Minimap",           c_helpScreens },
        { TK_ConModeTeleport,    "Teleport menu",     c_helpScreens },
        { TK_ConModeGameState,   "Game state",        c_helpScreens },
        { TK_CycleRadar,         "Radar mode",        c_helpScreens },
        { TK_ToggleGrid,         "Grid",              c_helpScreens },
        { TK_ZoomOut,            "Zoom out",          c_helpScreens },
        { TK_ZoomIn,             "Zoom in",           c_helpScreens },
        { TK_ViewNext,           "Next view",         c_helpScreens },
        { TK_FreeLook,           "Free look",         c_helpScreens },
        { TK_LookHandOver,       "Fly or move map",   c_helpScreens },
        { TK_NextShipView,       "Ship window",       c_helpScreens },
        { TK_LookHere,           "Look here",         c_helpScreens },
        { TK_NextSector,         "Next sector",       c_helpScreens },
        { TK_PreviousSector,     "Previous sector",   c_helpScreens },
        { TK_ScrnShot,           "Screen shot",       c_helpScreens },
        { TK_CommandFinishTM,    "Finish goal",       c_helpScreens },
        { TK_PauseTM,            "Pause",             c_helpScreens },
    };

    std::vector<HelpCommand> GetHelpCommands()
    {
        std::vector<HelpCommand> commands(std::begin(c_texts), std::end(c_texts));
        for (const ControlCommand& each : GetControlCommands()) {
            if (FindHelpCommand(commands, each.command))
                continue;
            const std::string& group = each.strGroup;
            commands.push_back({ each.command, each.strName,
                group == "Turning" || group == "Thrust" ? c_helpFlying
                : group == "Weapons" || group == "Inventory" ? c_helpGear
                : group == "Chat" || group == "Commands" || group == "Targeting" ? c_helpTargets
                : c_helpScreens });
        }
        commands.erase(std::remove_if(commands.begin(), commands.end(), [](const HelpCommand& each) { return !IsListedCommand(each.command); }), commands.end());
        return commands;
    }

    // The sections of the lists. The last one is only beside the keyboard.
    enum { c_sectionFlying, c_sectionGear, c_sectionTargets, c_sectionChat, c_sectionScreens, c_sectionMouse, c_sectionTogether, c_cSections };

    std::vector<HelpLine> GetHelpLines()
    {
        const std::vector<int> closest = {
            TK_TargetFriendlyNearest, TK_TargetEnemyNearest, TK_TargetEnemyBaseNearest, TK_TargetEnemyMinerNearest, TK_TargetEnemyBomberNearest,
            TK_TargetFriendlyBaseNearest, TK_TargetFriendlyMinerNearest, TK_TargetFriendlyLifepodNearest, TK_TargetFriendlyBomberNearest,
        };
        const std::vector<int> previous = {
            TK_TargetFriendlyPrev, TK_TargetEnemyPrev, TK_TargetEnemyBasePrev, TK_TargetEnemyMinerPrev, TK_TargetEnemyBomberPrev,
            TK_TargetFriendlyBasePrev, TK_TargetFriendlyMinerPrev, TK_TargetFriendlyLifepodPrev, TK_TargetFriendlyBomberPrev,
        };
        const std::vector<int> swaps = {
            TK_SwapWeapon1, TK_SwapWeapon2, TK_SwapWeapon3, TK_SwapWeapon4, TK_SwapMissile, TK_SwapChaff, TK_SwapShield, TK_SwapCloak,
            TK_SwapAfterburner, TK_SwapMine,
        };
        return {
            { c_sectionFlying, { TK_ThrustForward, TK_ThrustBackward, TK_ThrustLeft, TK_ThrustRight }, "Thrust" },
            { c_sectionFlying, { TK_ThrustUp, TK_ThrustDown }, "Thrust up, down" },
            { c_sectionFlying, { TK_RollLeft, TK_RollRight }, "Roll" },
            { c_sectionFlying, { TK_FireBooster }, "Boost" },
            { c_sectionFlying, { TK_ThrottleDown, TK_ThrottleUp }, "Speed down, up" },
            { c_sectionFlying, { TK_ThrottleZero }, "Set speed to zero" },
            { c_sectionFlying, { TK_ThrottleFull }, "Full speed" },
            { c_sectionFlying, { TK_LockVector }, "Vector lock" },
            { c_sectionFlying, { TK_ToggleAutoPilot }, "Autopilot" },
            { c_sectionFlying, { TK_ToggleMouse }, "Mouse mode" },

            { c_sectionGear, { TK_ToggleWeapon1, TK_ToggleWeapon2, TK_ToggleWeapon3, TK_ToggleWeapon4 }, "Toggle weapon" },
            { c_sectionGear, { TK_FireMissile }, "Fire missile" },
            { c_sectionGear, { TK_Reload }, "Reload" },
            { c_sectionGear, { TK_DropChaff }, "Chaff" },
            { c_sectionGear, { TK_DropMine }, "Deploy mine" },
            { c_sectionGear, { TK_ToggleCloak }, "Cloak" },
            { c_sectionGear, { TK_NextCargo }, "Cycle cargo" },
            { c_sectionGear, { TK_DropCargo }, "Drop cargo" },
            { c_sectionGear, swaps, "Switch slot" },
            { c_sectionGear, { TK_Ripcord }, "Ripcord to target" },

            { c_sectionTargets, { TK_TargetEnemy, TK_TargetFriendly }, "Enemy, friendly" },
            { c_sectionTargets, { TK_TargetEnemyBase, TK_TargetEnemyMiner, TK_TargetEnemyBomber }, "Enemy base, miner, bomber" },
            { c_sectionTargets, { TK_TargetFriendlyBase, TK_TargetFriendlyMiner }, "Friendly base, miner" },
            { c_sectionTargets, { TK_TargetFriendlyLifepod, TK_TargetFriendlyBomber }, "Friendly pod, bomber" },
            { c_sectionTargets, closest, "Closest" },
            { c_sectionTargets, previous, "Previous" },
            { c_sectionTargets, { TK_TargetCenter }, "Target center" },

            { c_sectionChat, { TK_StartChat }, "Open chat" },
            { c_sectionChat, { TK_QuickChatMenu }, "Voice chat" },
            { c_sectionChat, { TK_ChatPageUp, TK_ChatPageDown }, "Scroll chat" },
            { c_sectionChat, { TK_AcceptCommand }, "Accept order" },
            { c_sectionChat, { TK_RejectCommand }, "Reject order" },
            { c_sectionChat, { TK_VoteYes, TK_VoteNo }, "Vote yes, no" },

            { c_sectionScreens, { TK_Help, TK_MainMenu }, "Help, game menu" },
            { c_sectionScreens, { TK_ConModeCombat, TK_ConModeCommand }, "Flight, command view" },
            { c_sectionScreens, { TK_ConModeInventory, TK_ConModeInvest }, "Loadout, tech menu" },
            { c_sectionScreens, { TK_ConModeTeam, TK_ConModeNav }, "Team, minimap" },
            { c_sectionScreens, { TK_ConModeTeleport }, "Teleport menu" },
            { c_sectionScreens, { TK_ConModeGameState }, "Game state" },
            { c_sectionScreens, { TK_CycleRadar, TK_ToggleGrid }, "Radar mode, grid" },
            { c_sectionScreens, { TK_ZoomOut, TK_ZoomIn }, "Zoom out, in" },
            { c_sectionScreens, { TK_CommandFinishTM, TK_ScrnShot }, "Finish goal, screenshot" },

            { c_sectionTogether, { TK_ToggleGrid }, "grid on or off" },
            { c_sectionTogether, { TK_DropCargo }, "drop cargo" },
            { c_sectionTogether, swaps, "switch slot" },
            { c_sectionTogether, closest, "closest" },
            { c_sectionTogether, previous, "previous" },
            { c_sectionTogether, { TK_Ripcord }, "ripcord to target" },
        };
    }

    const struct { int button; const char* szName; } c_mouse[] = {
        { 0, "Left" }, { 1, "Right" }, { 2, "Middle" }, { 3, "Thumb 1" }, { 4, "Thumb 2" }, { 9, "Wheel up" }, { 8, "Wheel down" },
    };

    // The keys in the picture, as help.lua has them
    std::vector<int> GetShownKeys()
    {
        std::vector<int> keys = {
            VK_ESCAPE, VK_SNAPSHOT, VK_BACK, VK_TAB, VK_CAPITAL, VK_RETURN, VK_SPACE, VK_INSERT, VK_DELETE, VK_HOME, VK_END, VK_PRIOR, VK_NEXT,
            VK_UP, VK_LEFT, VK_DOWN, VK_RIGHT, VK_SUBTRACT, VK_ADD, VK_OEM_1, VK_OEM_2, VK_OEM_3, VK_OEM_4, VK_OEM_5, VK_OEM_6, VK_OEM_7,
            VK_OEM_PLUS, VK_OEM_MINUS, VK_OEM_COMMA, VK_OEM_PERIOD,
        };
        for (int vk = VK_F1; vk <= VK_F12; ++vk)
            keys.push_back(vk);
        for (int vk = '0'; vk <= '9'; ++vk)
            keys.push_back(vk);
        for (int vk = 'A'; vk <= 'Z'; ++vk)
            keys.push_back(vk);
        return keys;
    }

    std::string GetCapName(int vk)
    {
        return vk == VK_PRIOR ? "Pg Up" : vk == VK_NEXT ? "Pg Dn" : vk == VK_SNAPSHOT ? "PrtSc" : GetKeyName(vk);
    }
}

class HelpPopup : public NewPanelPopup
{
private:
    std::function<bool(const KeyState&)> m_fnIsHelpKey;

public:
    HelpPopup(const HelpContent& content) :
        m_fnIsHelpKey(content.fnIsHelpKey)
    {
    }

    bool Open(UiEngine& uiEngine, const HelpContent& content)
    {
        const ControlMap map = GetPlayerControls();
        const std::vector<HelpCommand> commands = GetHelpCommands();
        const std::vector<int> shown = GetShownKeys();
        const WinPoint size = GetEngine()->GetResolutionSizeModifiable()->GetValue();
        ScriptValues values;
        // the text on the keys is as large as other text from here on
        values["Keyboard"] = Plain(std::min(size.X() / 1280.0f, size.Y() / 720.0f) >= 1.25f);

        for (int vk : shown) {
            const HelpKey key = GetHelpKey(map, commands, vk);
            const std::string strKey = std::to_string(vk);
            values["Key name " + strKey] = Plain(GetCapName(vk));
            values["Key text " + strKey] = Plain(key.strText);
            values["Key group " + strKey] = Plain((int)key.group);
        }
        values["Other keys"] = Plain(GetHelpOtherKeys(map, commands, shown, GetControlName));

        int counts[c_cSections] = {};
        auto fnAddLine = [&](int section, const std::string& strKeys, const std::string& strText) {
            const std::string strLine = std::to_string(section) + "." + std::to_string(counts[section]++);
            values["Keys " + strLine] = Plain(strKeys);
            values["Text " + strLine] = Plain(strText);
        };
        for (const HelpLine& line : GetHelpLines()) {
            const std::string strKeys = GetHelpLineKeys(map, line, GetControlName);
            if (!strKeys.empty())
                fnAddLine(line.section, strKeys, line.strText);
        }
        for (const auto& each : c_mouse) {
            const HelpKey key = GetHelpMouseButton(map, commands, each.button);
            if (!key.strText.empty())
                fnAddLine(c_sectionMouse, each.szName, key.strText);
        }
        fnAddLine(c_sectionMouse, "Move", "Turn your ship");
        for (int section = 0; section < c_cSections; ++section)
            values["Count " + std::to_string(section)] = Plain(counts[section]);

        auto fnKeyOf = [&](int command) { return GetHelpLineKeys(map, { 0, { command }, "" }, GetControlName); };
        const std::string strMouse = fnKeyOf(TK_ToggleMouse), strSwap = fnKeyOf(TK_SwapWeapon1);
        values["Map text"] = Plain((strMouse.empty() ? "" : "Press " + strMouse + " to switch mouse mode. ")
            + std::string("Hover over a sector to look at it. Left click to set autopilot. In-base and in-flight menus work differently."));
        values["Scout text"] = Plain("Always load a Nanite gun in cargo."
            + (strSwap.empty() ? "" : " Press " + strSwap + " to switch it with the Gat gun."));
        values["Hint"] = Plain(content.bMatchGoesOn ? std::string("The match goes on while this is open.")
            : strMouse.empty() ? std::string("") : "If you don't see a mouse pointer in flight, press " + strMouse + ".");

        return Draw(uiEngine, "global/help.lua", {
            { "close", m_nextFrame.For([this]() { Close(); }) },
            { "wiki", []() { GetWindow()->ShowWebPage("http://www.freeallegiance.org/FAW/index.php/Quick_Crash_Course"); return true; } },
            { "discord", []() { GetWindow()->ShowWebPage("https://discord.gg/WcEJ9VH"); return true; } },
        }, values);
    }

    bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate) override
    {
        if (ks.bDown && m_fnIsHelpKey && m_fnIsHelpKey(ks)) {
            Close();
            return true;
        }
        return NewPanelPopup::OnKey(pprovider, ks, fForceTranslate);
    }
};

TRef<IPopup> CreateHelpPopup(UiEngine& uiEngine, const HelpContent& content)
{
    TRef<HelpPopup> ppopup = new HelpPopup(content);
    return ppopup->Open(uiEngine, content) ? (IPopup*)ppopup : NULL;
}
