#ifndef _setupscreen_h_
#define _setupscreen_h_

#include <setuprules.h>
#include <setupmapgroups.h>
#include "screen.h"

//////////////////////////////////////////////////////////////////////////////
//
// The team screen and game setup in the new look: one panel with the tabs
// Match, Map, Advanced and Teams. Its layout is Artwork/menubase/setup.lua.
// In the new hangar it is a panel over the right side, like Teleport and Teams
// (setuppanel.lua). Everywhere else it fills the window (setupscreen.lua).
//
// It keeps the classic screen of the open tab behind it, unseen, and works
// through that. So what a player may do, the messages to the server and the
// boxes that open stay those of teamscreen.cpp and newgamescreen.cpp.
//
//////////////////////////////////////////////////////////////////////////////

// What a player can do on the classic team screen without choosing a team or a player first
enum class TeamsAct { Away, TeamReady, AutoAccept, LockLobby, LockTeams, Balance, ToLobby, Start, Leave, Results, Discord, TeamSettings, Settings, Count };

class ClassicTeams : public Screen {
public:
    // The buttons are about the team that is chosen. This makes it ours, or while we wait for an answer the one we asked to join.
    virtual void KeepOurTeam() = 0;
    virtual SetupButton GetAct(TeamsAct act) = 0;
    virtual void Press(TeamsAct act) = 0;           // switches it if it is on or off
    virtual SetupButton GetTeamSwitch(SideID side) = 0;
    virtual void SwitchTeam(SideID side) = 0;
    virtual SideID GetSideToJoin() = 0;             // that we asked for, or NA
    virtual SetupButton GetJoin(SideID side) = 0;
    virtual void Join(SideID side) = 0;             // SIDE_TEAMLOBBY leaves ours
    virtual void CancelJoin() = 0;
    virtual void SelectPlayer(ShipID ship) = 0;     // NA for nobody. What we type goes to them, once the team is chosen
    virtual void AcceptPlayer() = 0;                // and these are about them
    virtual void RejectPlayer() = 0;                // or takes them off our team
    virtual void MakeLeader() = 0;
    virtual bool CanChooseAllies() = 0;
    virtual void ChooseAlly(SideID side, SideID ally) = 0; // NA for none
    virtual SideID GetMySide() = 0;                 // in game setup the team of the match that we command, or NA
    virtual CivID GetFaction(SideID side) = 0;
    virtual void SetWing(int wing) = 0;
    virtual int GetChatChannel() = 0;               // 0 everyone, 1 our team, 2 the leaders
    virtual bool HasUnread(int channel) = 0;
    virtual void SetChatChannel(int channel) = 0;
    virtual ZString GetTyped() = 0;
};

// A line of the classic settings screen
struct SetupSetting {
    enum Group { Match, Winning, Money, Rules, Technology }; // the first are on the Match tab

    Group                       group = Match;
    std::string                 strLabel;
    std::vector<std::string>    options;        // empty for a switch, and for what can only be read
    int                         now = -1;       // into the options, -1 for none of them
    std::string                 strValue;       // what to show if none of them is the one
    bool                        bSwitch = false;
    bool                        bOn = false;
    bool                        bEnabled = false;
};

class ClassicSettings : public Screen {
public:
    virtual bool CanChange() = 0;                   // the settings, as the owner before the game starts
    virtual std::vector<SetupSetting> GetSettings() = 0; // always the same ones in the same order
    virtual void ChooseSetting(int index, int option) = 0; // switches a switch
    virtual int GetGameType() = 0;                  // into GameType::GetGameTypes, or how many there are if it is none of them
    virtual void ChooseGameType(int type) = 0;
    virtual void PickFeatures(bool card, int index) = 0;
    virtual std::vector<SetupMapRow> GetSetupMaps() = 0;
    virtual void PickSetupMap(int option, int version) = 0;
    virtual void StepMap(bool bNext) = 0;
    virtual void GetParams(MissionParams& params) = 0; // as chosen so far
    virtual bool CanChangeName() = 0;               // and the password
    virtual void TypeName() = 0;                    // the keys go there
    virtual void TypePassword() = 0;
    virtual bool IsTypingName() = 0;
    virtual bool IsTypingPassword() = 0;
    virtual ZString GetName() = 0;
    virtual int GetPasswordLength() = 0;            // nothing here gives the password itself
    virtual bool HasChanges() = 0;
    virtual void Undo() = 0;
    virtual void Save(bool bThenTeams) = 0;         // the team screen may show once the server has them. A box shows if they can't be
    virtual void ShowTeams() = 0;
};

// These two are null if the script failed, and then lua.log says why and the classic screen shows. pmissionSetup is that of
// CreateTeamScreen.
TRef<Screen> CreateNewTeamsScreen(UiEngine& uiEngine, ClassicTeams* pteams, MissionInfo* pmissionSetup);
TRef<Screen> CreateNewSettingsScreen(UiEngine& uiEngine, ClassicSettings* psettings, MissionInfo* pmissionSetup);

#endif
