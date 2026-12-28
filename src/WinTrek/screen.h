#ifndef _screens_h_
#define _screens_h_

//////////////////////////////////////////////////////////////////////////////
//
// Screen
//
//////////////////////////////////////////////////////////////////////////////

class Screen : public IObject {
public:
    virtual Image*   GetImage() { return NULL; }
    virtual Pane*    GetPane()  { return NULL; }
    virtual WinPoint GetSize()  { return WinPoint(800, 600); }
    virtual void     OnClose()  { } // the window is closing; stop using the network, which is shut down next
    virtual void     OnChatPage(bool bUp) { } // the keys that scroll the chat, for screens that show it themselves
    virtual void     OnSetupChanged() { } // a game setup screen's mission has just been brought up to date, see TrekWindow::OpenGameSetup
    virtual bool     OnEscape() { return false; } // Escape, before it closes a game setup screen: true if the screen used the key itself
    virtual bool     IsHangarPanel() { return false; } // a game setup screen that leaves room for the hangar beside it, see TrekWindow::WantsSetupInHangar
    virtual bool     SavesBeforeStart() { return false; } // changes in a game setup screen go to the server first: true if it starts the match after that
    virtual bool     HasUnsavedSetup() { return false; } // changes in a game setup screen that the server doesn't have. A match waits for them
    virtual void     SaveSetup() { } // the server waits for them now
    virtual bool     HasOpenList() { return false; } // a list on a screen in base that Escape closes, with OnEscape, before it opens the menu
    virtual bool     ShowsJoining() { return false; } // it says itself that a game is being created or joined, see TrekWindow::OpenJoiningBox
    virtual bool     CancelJoining() { return false; } // the player pressed Cancel meanwhile: true if the screen ended the join itself
    virtual bool     CanBeMadeAgain() { return false; } // the home screen, while it isn't connecting or joining: Ui.ClassicHome can change it now
    virtual void     OnFrame()  { } //ADDED Sleep to preserve CPU cycles when not in-game 12/23/07 -- Orion 
										//Imago removed the Sleep(1), it added 1 ms/f, all the time! 7/13/09
											//See the new, more agressive sleepers at the ends of DoTrekUpdate and and DoIdle
};

//////////////////////////////////////////////////////////////////////////////
//
// Screen Constructors
//
//////////////////////////////////////////////////////////////////////////////

class MissionInfo;
// With a mission, this and CreateNewGameScreen work on the settings of the match after a waiting room, see TrekWindow::OpenGameSetup.
TRef<Screen> CreateTeamScreen(Modeler* pmodeler, MissionInfo* pmissionSetup = NULL);
TRef<Screen> CreateGameScreen(Modeler* pmodeler);
TRef<Screen> CreateIntroScreen(Modeler* pmodeler, UiEngine& uiEngine, bool bUseOldUi);
void AddHomePreview(const ZString& strName); // shown in the order added; an unknown name is logged and ignored
TRef<Screen> CreateNewGameScreen(Modeler* pmodeler, MissionInfo* pmissionSetup = NULL);
TRef<Screen> CreateGameOverScreen(Modeler* pmodeler, UiEngine* puiEngine); // null for the classic look, which also shows if the script fails
TRef<Screen> CreateLeaderBoardScreen(Modeler* pmodeler, ZString strCharacter);
TRef<Screen> CreateZoneEventsScreen(Modeler* pmodeler);
TRef<Screen> CreateZoneClubScreen(Modeler* pmodeler, Number * ptime);
TRef<Screen> CreateSquadsScreen(Modeler* pmodeler, const char * szNameDudeX, int idZoneDudeX, const char * szSquad);
TRef<Screen> CreateCharInfoScreen(Modeler* pmodeler, int idZone); // if id is NA, current player is used
TRef<Screen> CreateHangarScreen(Modeler* pmodeler, const ZString& strNamespace);
// null if its script failed. The live base is the same with the sector outside behind it (livebase.h), and the hangar can have a button to it
TRef<Screen> CreateNewHangarScreen(UiEngine& uiEngine, bool bLiveBase = false, bool bCanOpenLiveBase = false, class LiveWindow* pliveWindow = NULL);
TRef<Screen> CreateNewLoadoutScreen(UiEngine& uiEngine); // the same
// null for the classic look, which also shows if the script fails
TRef<Screen> CreateTrainingScreen(Modeler* pmodeler, UiEngine* puiEngine);
TRef<Screen> CreateTrainingSlideshow (Modeler* pmodeler, const ZString& strNamespace, int iMissionIndex, UiEngine* puiEngine);
TRef<Screen> CreatePostTrainingSlideshow (Modeler* pmodeler, const ZString& strNamespace, int iMissionIndex, UiEngine* puiEngine);
const char* GetTrainingName(int iMission); // as in the list of the new screens

// "Match starting". While it has a briefing, that takes the middle and the text moves above it. The hangar's "Briefing" button shows the
// same page with other words (bInHangar), and then it has nothing to do with a start.
class GameStartingScreen : public Screen {
public:
    virtual void ShowBriefing(IPopup* pbriefing, bool bInHangar = false) = 0; // from CreateMissionBriefing. NULL takes it away
};
TRef<GameStartingScreen> CreateGameStartingScreen(UiEngine* puiEngine); // null for the classic look, which also shows if the script fails

// The last seconds in a waiting room before its match: 3, 2, 1 in the middle of the window, over everything and in nobody's way
class MatchCount : public IObject {
public:
    virtual Image* GetImage() = 0;
    virtual void Show(int count, UiEngine* puiEngine) = 0; // each frame, 0 for nothing. Null for the classic look, which also shows if the script fails
};
TRef<MatchCount> CreateMatchCount(RectValue* prectWindow);

// The classic mission briefing for our side: faction, objectives and map (teamscreen.cpp). The server has to have sent its text.
TRef<IPopup> CreateMissionBriefing();
void SetMissionBriefingCountdown(IPopup* pbriefing, int nSeconds);

// What the classic briefing says, for the new look
struct MissionBriefingText {
    ZString strFaction, strHeading, strBody, strMap, strTip;
    TRef<Number> pcountdown;
};
MissionBriefingText GetMissionBriefingText(IPopup* pbriefing);

// BUILD_DX9
// Taken out of D3D9 build for now, movies not supported at the moment.  //Imago use DDVideo
// TRef<Screen> CreateVideoScreen(Modeler* pmodeler, bool bIntroOnly);
// BUILD_DX9

TRef<IPopup> CreateMissionParametersPopup(Modeler* pmodeler);

extern bool g_bQuickstart;
extern bool g_bAutomaticallySkipMotdScreen;
extern bool g_bReloaded;   // as in after AutoUpdate
extern int  g_civStart;
extern bool bStartTraining;

extern char g_szCharName[c_cbName];
extern char g_szCharPW[c_cbName];

void LaunchFromHangar();

#endif
