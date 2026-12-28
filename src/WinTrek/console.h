#ifndef _Console_h_
#define _Console_h_

//////////////////////////////////////////////////////////////////////////////
//
// 
//
//////////////////////////////////////////////////////////////////////////////

void AddChildren(Pane* ppaneParent, ObjectStack& stack);

// What our ship's accepted or queued order says, such as "Attack Enemy Scout 3". Empty without one.
ZString GetOrderText(Command cmd);

//////////////////////////////////////////////////////////////////////////////
//
// ConsoleData
//
//////////////////////////////////////////////////////////////////////////////

// The messages at the bottom of the old screens, the newest first
struct ConsoleTips {
    std::vector<ZString> warnings;          // only those that haven't run out
    std::vector<ZString> tips;              // the last three
    size_t               cRecentTips = 0;   // how many of them are as new as the warnings
};

// What the order buttons of the command view show, there and in the live base
struct OrderValues {
    int     recipient = -1;     // who gets the next order: a number for OnRecipientButton, or -1 for anyone else
    ZString strRecipient;
    int     verb = -1;          // the order that waits for a target: a number for OnVerbButton, or -1
    bool    bBuildsAnywhere = false;
    bool    rgbVerbOn[c_cidMax - c_cidAttack] = {};     // which of them the recipient can get
};

class ConsoleData : public IObject
{
public:
    virtual void        SetTarget(ImodelIGC* pmodel) = 0;
    virtual void        SetTipText(const ZString& strHelp) = 0;
    virtual void        SetCriticalTipText(const ZString& strHelp) = 0;
    virtual void        DropCriticalTipText(const ZString& strHelp) = 0; // before it runs out
    virtual ConsoleTips GetCurrentTips() = 0;
    // What is being typed, and to whom ("To Alpha Squad:"). False if nothing is.
    virtual bool        GetComposedChat(ZString& strTo, ZString& strText) = 0;
    virtual void        PickCluster(IclusterIGC* pcluster, int button) = 0;
    virtual void        PickShip(IshipIGC* pship) = 0;
    virtual bool        IsComposingCommand() = 0;
	virtual bool        IsTakingKeystrokes() = 0;
    virtual IbaseIGC*   GetPickedObject (void) = 0;
    virtual bool        HasOrderNoWay(IclusterIGC* pcluster) = 0;   // none of the ships that a right click orders now gets there: HasNoWay
    // What the order buttons of the command view do: who gets the order (0 to 3 for self, sector, team and all, then the wings), and the
    // order, counted from c_cidAttack. Always true.
    virtual bool        OnRecipientButton(int nColumn) = 0;
    virtual bool        OnVerbButton(int nColumn) = 0;
    virtual void        ReadOrders(OrderValues& values) = 0;
    // Back from the command view to the hangar or the cockpit
    virtual bool        OnBackButton() = 0;
    // The place in the sector that shows which is under the mouse: a ship or anything else there, or the point on the grid. False if there is none
    virtual bool        GetPointedSpot(Vector& position) = 0;
    //virtual void PickModel(ImodelIGC* pmodel, int button) = 0;
};


//////////////////////////////////////////////////////////////////////////////
//
// ConsoleImage
//
//////////////////////////////////////////////////////////////////////////////

enum OverlayFlag
{
    ofInHangar          = 0x000001,
    ofInFlightCommand   = 0x000002,
    ofInStationCommand  = 0x000004,
    ofInFlight          = 0x000008,
    ofInCockpit         = 0x000010,
    ofInChase           = 0x000020,
    ofInLoadout         = 0x000040,
    ofTeleportPane      = 0x000100,
    ofInvestment        = 0x000200,
    ofGameState         = 0x000400,
    ofTeam              = 0x000800,
    ofExpandedTeam      = 0x001000,
    ofInventory         = 0x002000,
    ofCommandPane       = 0x004000,
    ofSectorPane        = 0x008000,
    ofGloatCam          = 0x010000,
    ofLargeMap          = 0x020000,     // see largemap.h
    ofMapInNewBase      = 0x040000,     // only the console gets this, for the old map in the new hangar
    ofGameSetup         = 0x080000      // the game setup as a panel, only in the new hangar: TrekWindow::WantsSetupInHangar
};

typedef unsigned int OverlayMask;

const OverlayMask c_omBanishablePanes = (ofTeleportPane | ofInvestment | ofGameState | ofTeam | ofExpandedTeam | ofLargeMap | ofGameSetup);

// the panels that the new hangar draws itself, over its right side
const OverlayMask c_omNewBasePanels = (ofTeleportPane | ofInvestment | ofTeam | ofExpandedTeam | ofGameSetup);

class ConsoleImage : public WrapImage 
{
protected:
    ConsoleImage(Engine* pengine, Viewport* pviewport) : 
        WrapImage(Image::GetEmpty(), pviewport)
    {
    }

    Viewport*  GetViewport() { return Viewport::Cast(GetChild(1));  }
    Camera*    GetCamera()   { return GetViewport()->GetCamera();   }
    RectValue* GetViewRect() { return GetViewport()->GetViewRect(); }

public:
    static TRef<ConsoleImage> Create(Engine* pengine, Viewport* pviewport, UiEngine& uiEngine);

    virtual void Update(Time now) = 0;

    virtual void SetOverlayFlags(OverlayMask om) = 0;
    virtual void OnSwitchViewMode() = 0;

    virtual ConsoleData* GetConsoleData() = 0;

    // Takes the mouse for the sector behind the panels of the live base, which lie over it. The console's own image for that is in front of
    // every screen, so it takes no clicks in base.
    virtual TRef<Image> CreateSpacePick() = 0;

    virtual void RenderDropLine(Context* pcontext) = 0;
    virtual bool DrawSelectionBox(void) const = 0;

    virtual bool IsComposing() = 0;
    virtual bool OnChar(const KeyState& ks) = 0;

    virtual TRef<GameStateContainer> GetGameStateContainer() = 0;
    virtual void SetDisplayMDL(const char* pszFileName) = 0;

    virtual void StartQuickChat(ChatTarget  ctRecipient,
                                ObjectID    oidRecipient,
                                IbaseIGC*   pbaseRecipient) = 0;
    virtual void SendQuickChat(int idSonicChat, int ttMask, CommandID cid, AbilityBitMask aabm) = 0;
    virtual void QuitComposing(void) = 0;

    virtual const ShipListIGC*  GetSubjects(void) const = 0;
    virtual void  CycleChatTarget(void) = 0;

    virtual void  SetInRange(bool bInRange) = 0;

    virtual void StartChat() = 0;

    // Scrolls the chat of the Modern flying screen. False if that doesn't show, so the key is for the old chat.
    virtual bool PageFlyingChat(bool bUp) = 0;

    // The list of wings in the command view of the Modern style, for Escape
    virtual bool HasOpenList() = 0;
    virtual void CloseList() = 0;

    // Where a training mission points at a part of the Modern flying screen (FlyingPanels). False if it doesn't show.
    virtual bool GetPointerPlace(const char* szPart, struct PointerPlace& place) = 0;

    // the names of the HUD and its version, for screens that draw them in their own way
    virtual ZString GetHudText() = 0;
};

//////////////////////////////////////////////////////////////////////////////
//
// Some HUD Panes
//
//////////////////////////////////////////////////////////////////////////////

TRef<IObject> CreateTeamPane(Modeler* pmodeler);
TRef<IObject> CreateExpandedTeamPane(Modeler* pmodeler, IObject* pNormalTeamPane);
TRef<IObject> CreateTeleportPane(Modeler* pmodeler);

#endif
