#ifndef _TREKI_
#define _TREKI_

#include "cmdview.h"
#include "load.h"

#include "console.h"

enum class HudStylePart;    // hudstyles.h

//////////////////////////////////////////////////////////////////////////////
//
// Main Trek Window
//
//////////////////////////////////////////////////////////////////////////////

extern bool g_bEnableSound;

enum ScreenID {
    ScreenIDInvalid             =  -2,
    ScreenIDCombat              =  -1,
    ScreenIDSplashScreen        =   0,
    ScreenIDIntroScreen         =   1,
    ScreenIDCreateMission       =   2,
    ScreenIDTeamScreen          =   3,
    ScreenIDGameScreen          =   4,
    ScreenIDGameOverScreen      =   5,
    ScreenIDTrainScreen         =   6,
    ScreenIDZoneClubScreen      =   7,
    ScreenIDSquadsScreen        =   8,
    ScreenIDGameStarting        =   9,
    ScreenIDCharInfo            =   10,
    ScreenIDTrainSlideshow      =   11,
    ScreenIDPostTrainSlideshow  =   12,
    ScreenIDLeaderBoard         =   13,
    ScreenIDZoneEvents          =   14
};

//global
UpdatingConfiguration* GetConfiguration();

//////////////////////////////////////////////////////////////////////////////
//
// Main Trek Window
//
// A Trek Window object contains all of the information that is global to a
// a single connection to the server.  There could conceivably be more than
// one TrekWindow object in a process.
//
//////////////////////////////////////////////////////////////////////////////

class ChatListPane;

struct LookPanelInfo;
enum class ShipViewClick;

class TrekWindow : public EffectWindow {
protected:
    TrekWindow(
        EffectApp* papp,
        const ZString&     strCommandLine,
              bool         bStartFullscreen,
        const WinRect&     rect,
        const WinPoint&    sizeMin
    ) :
        EffectWindow(
            papp,
            GetConfiguration(),
            strCommandLine,
            GetWindowTitle(),
            bStartFullscreen,
            rect,
            sizeMin
        ) 
    {
    }

public:
    static TRef<TrekWindow> Create(
        EffectApp*     papp, 
        const ZString& strCommandLine, 
// BUILD_DX9
		const ZString& strArtPath,					// Added for DX9 build, due to reordered startup.
// BUILD_DX9
        bool           bMovies
    );

    static LPCTSTR          GetWindowTitle() { return TEXT("Helium Run - Allegiance"); };
    // of the copies from before that, so that this one doesn't start beside one of them
    static LPCTSTR          GetOldWindowTitle() { return TEXT("Allegiance"); };

    virtual TRef<AnimatedImage> LoadAnimatedImage(Number* ptime, const ZString& str) = 0;

    virtual void             UpdateGameStateContainer() = 0;

    virtual Camera*             GetCamera()             = 0;
    virtual Orientation         GetCameraOrientation()  = 0;
    virtual void                ResetCameraFOV()        = 0;
    virtual Camera*             GetCameraPosters()      = 0;
    virtual ConsoleImage*       GetConsoleImage()       = 0;
    virtual Viewport*           GetViewport()           = 0;
    virtual Viewport*           GetPosterViewport()     = 0;

    virtual void             SetTimeDamaged(Time now) = 0;

    virtual void             ToggleWeapon (Mount mount) = 0;
    virtual void             SwapPart(EquipmentType et, Mount mount) = 0;

    virtual float            GetDeltaTime (void) const = 0;

    virtual float            GetHUDStyle (void) const = 0;
    virtual void             SetHUDStyle (float newStyle) = 0;
    // whether the Modern flying screen is on screen now; small full-screen sizes show style 1 whatever the player chose
    virtual bool             IsModernHUD (void) const = 0;
    virtual bool             IsModernReticle (void) const = 0;  // the display in the middle and the crosshair are Modern too. See GetCenterStyle in hudstyles.h
    virtual int              GetPartStyle (HudStylePart part) const = 0;    // the look of any part of the flying screen, a HudStyle
    // whether the player wants the chat and the map of that screen at their modern places: bottom left and top right
    virtual bool             IsModernChatAndMap (void) const = 0;
    // how many lines of chat the player wants, 1 to 20
    virtual int              GetChatLines (void) const = 0;
    virtual void             ShowChatLines (int cLines, bool bSave) = 0;    // nothing if that is out of range
    virtual void             LimitOldChat (int cLines) = 0;    // the panel of the older styles shows no more than that, whatever the player wants


    enum CameraMode
    { 
        cmCockpit,                  // first person, with nothing of the ship in view
        cmCockpitFrame,             // the same with the cockpit around it, in ships that have one

        cmExternal,                 cmExternalMin=cmExternal, 
        cmExternalChase, 
        cmExternalTarget, 
        cmExternalBase, 
        cmExternalMissile,  
        cmExternalFlyBy,
        cmExternalFlyByTarget, 
        cmExternalOrbit,
        cmExternalStation,
        cmExternalOverride,
        cmExternalTurret,           cmExternalMax = cmExternalTurret,


        cmExternalCommandView34,    cmExternalCommandMin = cmExternalCommandView34,
        cmExternalCommandViewTD,
        cmExternalLiveBase,         cmExternalCommandMax = cmExternalLiveBase,  // the same behind the hangar's panels (livebase.h)
        cmExternalLiveWindow,       // at our base, for the small picture in the hangar (livewindow.h)
    };

    enum ViewMode
    {
        vmHangar,
        vmLoadout,
        vmCommand,
        vmCombat,
        vmOverride,
        vmUI, // in the UI screens
        c_cViewModes
    };

    static bool NoCameraControl(CameraMode cm)
    {
        return InternalCamera(cm) || (cm == cmExternalMissile) || (cm == cmExternalChase) || (cm == cmExternalLiveWindow);
    }

    static bool InternalCamera(CameraMode cm)
    {
        return (cm == cmCockpit) || (cm == cmCockpitFrame);
    }

    static bool ExternalCamera(CameraMode cm)
    {
        return ((cm >= cmExternalMin) && (cm <= cmExternalMax));
    }

    static bool CommandCamera(CameraMode cm)
    {
        return ((cm >= cmExternalCommandMin) && (cm <= cmExternalCommandMax));
    }

    virtual int         GetRadarMode(void) const = 0;
    virtual void        SetRadarMode(int radarMode) = 0;
    virtual void        SetCommandNames(int level) = 0;
    virtual bool        GetRoundRadarMode(void) const = 0;

    virtual bool        GetShowJoystickIndicator(void) const = 0;

    virtual CameraMode  GetCameraMode(void) const = 0;
    virtual void        SetCameraMode(CameraMode cm) = 0;

    virtual ViewMode    GetViewMode(void) const = 0;
    virtual void        SetViewMode(ViewMode vm, bool bForce = false) = 0;

    virtual void        EnableDisplacementCommandView (bool bEnable) = 0;

    virtual bool        HasCockpitFrame(const IhullTypeIGC* pht) = 0;   // there is art for the cockpit view in this ship

    virtual bool        IsFreeLooking() const = 0;  // TK_FreeLook is held and the mouse turns the view, not the ship
    // The right mouse button as a window message, which is how it arrives while the mouse doesn't steer. It only looks around
    // if it is mapped to that. Returns true on release if the mouse looked around, so that this wasn't a click.
    virtual bool        OnFreeLookButton(bool bDown) = 0;
    virtual bool        OnCommandTurnButton(bool bDown) = 0;    // the middle button turns the map of the command view. Returns whether it was for that
    virtual bool        IsMouseOnMap() const = 0;   // you fly on the full screen, and the mouse moves the map in the window: the wheel zooms it
    virtual bool        HasLooks() const = 0;       // F3 or a look at another sector can have the panels of lookpanel.h
    virtual bool        IsMapInWindow() const = 0;  // that map is in the small window, and our ship fills the screen (shipviews.h)
    virtual bool        IsLooking() const = 0;      // as IsLookOnScreen below, and in that window too, where the rest of the screen goes by our ship
    virtual void        GetLookPanelInfo(LookPanelInfo& info) = 0;      // for the panels around the two live pictures, lookpanel.h
    virtual void        OnShipViewClick(ShipViewClick click) = 0;       // on the window or the bars of the ship, shipviews.h
    virtual bool        OnSecondPictureClick(const Point& point) = 0;   // a click at this place of the screen. Whether it was for the second picture

    virtual OverlayMask GetOverlayFlags() const = 0;
    virtual void        SetOverlayFlags(OverlayMask om) = 0;
    virtual void        TurnOnOverlayFlags(OverlayMask om) = 0; // set & clear were ambiguous
    virtual void        TurnOffOverlayFlags(OverlayMask om) = 0;
    virtual void        ToggleOverlayFlags(OverlayMask om) = 0;

    virtual void        SetJiggle(float jiggle) = 0;

    virtual void            OverrideCamera(Time now, ImodelIGC* pmodelTarget, bool bOverridePosition) = 0;

    //virtual void        TurretChange(void) = 0;

    virtual void                StartTraining (int iMissionIndex) = 0;

    virtual void                screen(ScreenID s)        = 0;
    virtual ScreenID            screen(void) const        = 0;
    virtual void        CharInfoScreenForPlayer(int idZone) = 0;
    virtual void        SquadScreenForPlayer(const char * szName, int idZone, const char * szSquad) = 0;
    virtual void        LeaderBoardScreenForPlayer(const ZString & strCharacter) = 0;

    virtual void SetTarget(ImodelIGC*   pmodel, CommandID cid) = 0;
    virtual void SetAccepted(ImodelIGC* pmodel, CommandID cid) = 0;

    // call this to terminate this gaming session

    virtual void Terminate() = 0;

    virtual void ChangeChatMessage(void) = 0;
    virtual void AddMuzzleFlare(const Vector& vecDirection, float duration) = 0;

    virtual void SetCluster(IclusterIGC* pcluster) = 0;
    virtual void PositionCommandView(const Vector*  pposition = NULL, float dt = 2.0f) = 0;

    virtual HRESULT HandleMsg(FEDMESSAGE* pfm,
                              Time        lastUpdate,
                              Time        now) = 0;
    virtual VOID VTSetText(LPSTR szFormat, ...) = 0;

    virtual void SetCursor(const char* pszCursorImage) = 0;
    virtual void SetWaitCursor() = 0;
    virtual void RestoreCursor() = 0;
    virtual void SetLightDirection(const Vector& direction) = 0;
    virtual void SetTargetGeo(ImodelIGC* pmodel) = 0;

    virtual void OnHelp(bool bOn) = 0;
    virtual void OpenMainQuickChatMenu() = 0;
    virtual ZString GetSonicChatText(int id, int voice) = 0;
    virtual void PlaySonicChat(int id, int voice) = 0;

    virtual void                  SoundEngineUpdate (void) = 0;
    virtual TRef<ISoundInstance>  StartSound(ISoundTemplate* ptemplate, ISoundPositionSource* psource = NULL) = 0;
    virtual TRef<ISoundInstance>  StartSound(SoundID soundId, ISoundPositionSource* psource = NULL) = 0;

    virtual void PlayFFEffect(ForceEffectID effectID, LONG lDirection = 0) = 0;
    virtual void SetChatListPane(ChatListPane* pchatListPane) = 0;
    virtual void SetLobbyChatTarget(ChatTarget ct, ObjectID recip = NA) = 0;
    virtual ChatTarget GetLobbyChatTarget() = 0;
	virtual ObjectID GetLobbyChatRecip() = 0;

    virtual void StartLockDown(const ZString& strReason) = 0;
    virtual void EndLockDown() = 0;

    virtual void ShowWebPage(const char* szURL = "") = 0;

    virtual void DoInputConfigure() = 0;

	virtual void ShowOptionsMenu() = 0;

	virtual void ShowPlayerContextMenu(PlayerInfo * playerInfo) = 0;
	virtual void ShowPlayerPaneContextMenu(PlayerInfo * playerInfo) = 0;  //Xynth #48 8/2010

    virtual void RejectQueuedCommand(bool    bClear = true,
                                     bool    bNegative = false) = 0;
    virtual void AcceptQueuedCommand(bool    bExecute) = 0;
    virtual void SetQueuedCommand(IshipIGC* pshipSender, CommandID cid, ImodelIGC* pmodelTarget) = 0;
    virtual void SetQueuedCommand(IshipIGC*  pshipSender, Money      money, HullID     hid) = 0;
    virtual void StartQuitMission() = 0;
    virtual void ReturnToHangar() = 0; // what the main menu's "Pick another ship" does, in a waiting room
    virtual bool IsSteamGroupLoading() = 0; // the officers of the Steam group whose tag the player uses, see SteamClans
    virtual void WaitForSteamGroup() = 0; // before making the player's name for the lobby
    virtual bool CanStartMatch() = 0; // we are the creator in a waiting room, so the main menu has "Start the match"
    virtual void StartMatch() = 0; // what that does
    // After a match that had a waiting room, for a player who came from the newer home screen: a new waiting room comes after
    // the results. Asking goes there, and returns false if we can't now. OnEnterMission opens the flying screen when the server
    // has let us in.
    virtual bool ReturnsToWaitingRoom() = 0;
    virtual bool AskForWaitingRoom() = 0;
    // In a waiting room, what the main menu's "I'll command" and "I won't command" do, and the player menus' "Make Leader"
    virtual bool CanVolunteer() = 0; // we command no team yet, or not because we asked to
    virtual void SetCommandWish(bool bCommand) = 0;
    virtual bool CanHandOverCommand(PlayerInfo* pplayer) = 0;
    virtual void MakeLeader(PlayerInfo* pplayer) = 0;
    // "I'm ready" in the main menu, while a waiting room asks for it or after we missed that
    virtual bool CanConfirmReady() = 0;
    virtual void ConfirmReady() = 0;
    virtual bool CanShowBriefing() = 0; // the hangar has its "Briefing" button, in the match after a waiting room
    virtual bool ShowBriefing() = 0; // what that does. Any key or click closes it. False while something covers the hangar already
    virtual bool IsBriefingOpen() = 0;
    virtual bool IsStartCovered() = 0; // "Match starting" is still over the hangar, with or without the briefing
    virtual bool IsHangarJustShown() = 0; // too new for a click on Launch
    // In a waiting room, what the main menu's "Your team", "Join a friend's team" and "Who plays on ..." do. NA for any team
    virtual void PickTeam(SideID sideID) = 0;
    virtual void JoinFriend(PlayerInfo* pplayer) = 0;
    virtual bool CanAcceptPick(PlayerInfo* pplayer) = 0; // for the commander of a team
    virtual bool CanRejectPick(PlayerInfo* pplayer) = 0;
    virtual void AnswerPick(PlayerInfo* pplayer, bool bAccept) = 0;
    virtual void SetPickAutoAccept(bool bAccept) = 0;
    // "Make Owner" in the player menus, in a waiting room and in the match after it
    virtual bool CanMakeOwner(PlayerInfo* pplayer) = 0;
    virtual void MakeOwner(PlayerInfo* pplayer) = 0;
    // Game setup: in a waiting room, the classic team screen and settings screen open over the game, which keeps running behind
    // them. They show and change what is chosen for the match, not the waiting room. Opening, switching and closing happen at
    // the next frame, so a screen may ask for them itself.
    virtual bool CanOpenGameSetup() = 0; // the main menu has "Game setup"
    virtual void OpenGameSetup() = 0;
    virtual void ShowGameSetup(ScreenID s) = 0; // ScreenIDTeamScreen or ScreenIDCreateMission, while it is open
    virtual void CloseGameSetup() = 0; // back to the waiting room: Escape, Back on either screen, and the main menu's line
    virtual ScreenID GetGameSetupScreen() const = 0; // which of the two is up, or ScreenIDCombat if it isn't open
    virtual void RefreshGameSetup() = 0; // brings its copy of the mission up to date now instead of at the next frame
    // In the new hangar it is a panel beside the rest of it, and the keys and the chat stay the hangar's. Only the name and the password
    // take the keys, until this is called or the player presses Enter
    virtual bool WantsSetupInHangar() const = 0;
    virtual void StopTypingInSetup() = 0;
    virtual int GetChatTextSize() const = 0; // 1 small, 2 large, 3 huge
    virtual bool IsShowingNewHangar() const = 0; // see Ui.UseOldBaseUi and basescreen.h. True for the live base too
    virtual bool IsShowingLiveBase() const = 0; // see Ui.LiveBase and livebase.h
    virtual void ShowWholeSector() = 0; // all of it between the panels of the live base again, or in the command view, if one of them shows
    // The player's moves on the map of those two. Nothing with "Other sectors in F3" off, which has the mouse of before
    virtual void StartPull(const Point& point) = 0;     // the right button goes down there
    virtual void Pull(const Point& point) = 0;
    virtual bool EndPull() = 0;                         // whether the map was pulled, so that this wasn't a click
    virtual bool IsPullReady() const = 0;               // the button is held for that
    // The next target that the player picks on the map is for this ship. Opens the map if none shows. bCloseTeams: the large list lies over it
    virtual void StartOrder(IshipIGC* pship, bool bCloseTeams) = 0;
    virtual void ToggleFollow() = 0;                    // the view goes with the ship that is picked, or our target, or our own
    virtual bool IsFollowing() const = 0;
    virtual bool CanFollow() = 0;                       // there is one, or it follows one
    virtual void ToggleFreeCamera() = 0;                // the wheel flies, and turning goes around the camera
    virtual bool IsFreeCamera() const = 0;
    // Shows that sector behind the hangar's panels, and the ship in it if we see it. False if the player gets the command view for that
    virtual bool LookFromBase(IclusterIGC* pcluster, ImodelIGC* pmodel = NULL) = 0;
    virtual void ShowHangarInLiveBase(bool b) = 0; // the hangar instead of it from the next frame until we launch, or back again
    // "Other sectors in F3": in the command view of a ship in space, a click on the map shows that sector. False in training, which has no
    // server to ask
    virtual bool ShowsOtherSectors() const = 0;
    virtual bool ShowsRadarIn3D() const = 0;    // the space that our radar covers in the command view. Off: light on the ground, as it was
    virtual IclusterIGC* GetSceneCluster() const = 0; // the one on the screen. In that view it can be another one than our ship's. May be null
    virtual bool IsLookOnScreen() const = 0; // that view shows the sector that we asked for, and it stays whatever happens to our ship. Not in our bases
    virtual bool IsLostInCommand() const = 0; // our ship was destroyed in that view, and we aren't in a base yet. Clicks and keys do nothing then
    // The live hangar's map only looks: F3 or "Whole sector" in base start that, and a click on our own sector ends it. In the window,
    // because every hangar gets its own LiveBaseReader
    virtual bool IsMapAtLook() const = 0;
    virtual void SetMapAtLook(bool b) = 0;
    virtual void TakeLookIntoBase(IclusterIGC* pclusterBase) = 0; // just before the hangar opens: we docked, or woke up in a base
    virtual void OpenMainMenu() = 0; // what the Esc key does
    virtual void StartTyping() = 0; // what the key for chat does: the keys go into the line being typed. Nothing if they do already
    virtual MessageBoxDrawer GetMessageBoxDrawer() { return nullptr; } // the look of the new screens, or null while the player uses the old ones here
    virtual UiEngine* GetNewLook() { return nullptr; } // what draws the new screens, or null in the same case
    // A menu at the mouse in that look, with the choice that holds now marked. The function gets the index of what is chosen.
    virtual void ShowChoices(const std::vector<std::string>& labels, int now, const std::function<void(int)>& fnChoose) = 0;
    virtual void OpenJoiningBox(const char* szText) = 0; // a step on the way into a game. The box has a Cancel button. Without a text if the screen says it
    virtual void ChooseHangar(bool bNew) = 0; // sets and saves Ui.UseOldBaseUi, and shows that hangar at once if we are in it
    virtual void ShowNewerHomeForTest() = 0; // -localtesttour only: Ui.ClassicHome false from now on, and the home screen made again
    virtual void SetNewBaseUiForTest(bool bNew) = 0; // -localtesttour only: what "Hangar" in the menu does, if it isn't so already
    virtual bool IsLootToCommander() const = 0; // what the game menu's "Loot To Commander" says
    virtual void SetLootToCommander(bool b) = 0; // the same as choosing it there, if it isn't so already
    virtual bool IsLootSettingInHangar() const = 0; // or only in the game menu
    virtual bool IsModernShipList() const = 0; // the new loadout's list also has the ships that are still locked
    virtual bool IsModernBuyButton() const = 0; // its Buy button says what it costs or what we ask the team for
    virtual bool IsModernPartPictures() const = 0; // the new loadout shows the cyan ones instead of the old ones
    virtual bool IsModernTeamButtons() const = 0; // the team screen has a button for each thing that Balance / Flush does
    virtual void SetModernTeamButtons(bool b) = 0; // the same as choosing it in the menu, if it isn't so already
    virtual bool IsModernMapInHangar() const = 0; // the new hangar shows, with its own sector map instead of the old one
    virtual bool IsLiveBaseMapInCommand() const = 0; // the command view has the map of the live base, instead of the small one
    virtual bool IsLiveBaseMapInFlight() const = 0; // and the small one has the look of that map
    virtual bool IsModernMarkerColors() const = 0; // the radar's markers are cyan for friends and pink for enemies, instead of in team colors
    virtual void DoQuitMission() = 0; // what OK does in StartQuitMission's "Quit the Current Game?"
    virtual TrekInput*  GetInput (void) = 0;

    virtual AsteroidAbilityBitMask  GetCommandAsteroid(void) const = 0;
    virtual void                    SetCommandAsteroid(AsteroidAbilityBitMask aabm) = 0;
    virtual AsteroidAbilityBitMask  GetInvestAsteroid(void) const = 0;
    virtual void                    SetInvestAsteroid(AsteroidAbilityBitMask aabm) = 0;
};

//////////////////////////////////////////////////////////////////////////////
//
//  , These Hack Functions are here to support all of the old
//     static functions.  Eventually it would be nice for all the code
//     to get these pointers elsewhere.
//
//////////////////////////////////////////////////////////////////////////////

TrekWindow* GetWindow();
Engine*     GetEngine();
Modeler*    GetModeler();

#endif
