#ifndef _flyingpanels_h_
#define _flyingpanels_h_

//////////////////////////////////////////////////////////////////////////////
//
// The panels of the Modern flying screen (hudModern in hudstyles.h). Each one
// is a script in Artwork/flying and takes the place of an old panel of
// dialog.mdl, or of the old waiting-room text (indicator.h), in the cockpit,
// in third person and in the command view (F3). PanelView in hudstyles.h
// names the views. The other styles never load a script.
//
// The console has one of these for as long as it lasts, which is one game.
//
//////////////////////////////////////////////////////////////////////////////

class ModelData;
struct PointerPlace;

// What the console knows for the old panels, handed over as it is.
struct FlyingValues
{
    ModelData*  pdataMe;
    ModelData*  pdataMyStation;     // MyStation in dialog.mdl
    int         boardState;         // BoardState: 0 for a pilot, 1 for a passenger who watches, 2 for a gunner
    ModelData*  pdataTarget;
    float       fTargetExperience;  // TargetExperience in dialog.mdl
    bool        bTargetInRange;     // TargetInRangeFlag in dialog.mdl
    ConsoleTips tips;               // the TipText and CriticalTipText names in dialog.mdl, without the empty ones
    bool        bHasVote;           // HasVote in dialog.mdl
    ZString     strVote;            // CurrentVote in dialog.mdl
    bool        bTyping;            // ChatCompositionImage in dialog.mdl shows
    bool        bShowLastOrders;    // ShowLastOrders in dialog.mdl, a setting for players who edit that file
    ZString     strSector;          // SectorName in dialog.mdl, where the ship is
    ZString     strQueuedOrder;     // QueuedOrder in dialog.mdl, and so on
    ZString     strAcceptedOrder;
    bool        bLives;             // LivesOn
    float       fLives;
    bool        bKills;             // KillsOn
    float       fKills;
    float       fSignature;         // Signature in dialog.mdl, in percent
    float       fExperience;        // Experience
    bool        bAutopilot;         // AutopilotOn
    bool        bArtifact;          // GotArtifact
    bool        bFlag;              // GotFlag
    bool        bSeen;              // an enemy sees the player: Detected in dialog.mdl is 0 then, and 1 when none does
    // the rest is only filled in with the Modern style
    int         recipient = -1;     // who gets the next order: a number for ConsoleData::OnRecipientButton, or -1 for anyone else
    ZString     strRecipient;
    int         verb = -1;          // the order that is being given: a number for ConsoleData::OnVerbButton, or -1
    bool        rgbVerbOn[c_cidMax - c_cidAttack] = {};     // which of them the recipient can get
    bool        bBuildsAnywhere = false;    // the order to build can go to a point in space, and not only to a rock
    ZString     strVersion;         // the two lines at the bottom right of the command view (cortHudInformation and cortVersionInformation)
};

class FlyingPanels : public IObject
{
public:
    static TRef<FlyingPanels> Create(UiEngine& uiEngine);

    // As large as the window, and the mouse goes through it. Empty while no panel shows.
    virtual Image* GetImage() = 0;

    // What lies over the other panels: big news and votes, the large map while it is open, the parts that the player moved, and the bars, corners
    // and pins of all of those that can be moved (hudparts.h) while the mouse pointer is on the screen.
    virtual Image* GetTopImage() = 0;

    // The same image once more, for the place over everything of dialog.mdl. It only shows there while a part that the player moved lies over a part of
    // an older look, and then not at the place of GetTopImage.
    virtual Image* GetFrontImage() = 0;

    // The panels that the mouse works on. It only finds what their scripts leave detectable.
    virtual Image* GetMouseImage() = 0;

    // Brings the old panels back at once where the new ones don't show.
    virtual void SetOverlayFlags(OverlayMask om) = 0;

    // Once per frame: reads the game, and picks the new or the old one of each panel.
    virtual void Update(Time now, OverlayMask om, const FlyingValues& values) = 0;

    // Scrolls the new chat by a page. False if it doesn't show.
    virtual bool PageChat(bool bUp) = 0;

    // The list of wings in the command view, for Escape
    virtual bool HasOpenList() = 0;
    virtual void CloseList() = 0;

    // Where a training mission points at this part of a panel (places.point_at in Artwork/flying/places.lua). False if it doesn't show.
    virtual bool GetPointerPlace(const char* szPart, PointerPlace& place) = 0;
};

#endif
