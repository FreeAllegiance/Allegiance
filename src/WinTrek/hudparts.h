#ifndef _hudparts_h_
#define _hudparts_h_

#include <chrono>
#include <cardfade.h>
#include <gameoption.h>
#include <hudcard.h>
#include <hudonoff.h>
#include <hudgroups.h>
#include <hudkeep.h>
#include <hudplaces.h>
#include <markernames.h>
#include "scriptvalue.h"

//////////////////////////////////////////////////////////////////////////////
//
// A part of the HUD that the player can move, size and pin, such as the chat.
//
// The same piece for every part and every screen. A screen makes one HudPart
// for each and gives its values to two scripts: AddTo to the one that draws
// the part, which asks Artwork/global/handles.lua where it goes (place) and
// tells it where the part is (tell), and AddHandlesTo to the one that draws
// the bar, the corner and the pin (create, in the same file). The rules are
// in hudplaces.h. The places are kept in config.json, one text for each part
// and screen, and written when the mouse lets go.
//
//////////////////////////////////////////////////////////////////////////////

class HudPart;

class HudCardHost
{
public:
    std::function<void(HudPart*)> fnOpen;

    HudCardHost(std::function<void(HudPart*)> fn);
    ~HudCardHost();
};

class HudPart : public IObject
{
public:
    enum class Corner
    {
        Lines,      // the corner makes it wider, and changes how many lines of chat there are
        All,        // it makes all of it larger
        Both        // width and height change on their own
    };

    // Where a script draws the part. The map has three scripts, and one of them shows at a time, so each has its own
    struct Box
    {
        TRef<Number> px, py, pwidth, pheight;
        TRef<Number> pshown;        // 0 while the part has nothing to show
        TRef<Number> pline;         // how high a line is, for Corner::Lines
        TRef<Number> pend;          // where the messages at the top have to start because of it, or 0
        unsigned id = 0;           // changes when the script gives a new box
    };
    typedef std::shared_ptr<Box> BoxRef;

private:
    template <typename T>
    using Changeable = TRef<SimpleModifiableValue<T>>;

    enum class Drag { None, Bar, Corner };

    const std::string   m_strName;
    const std::string   m_strKey;        // the name in the settings, with _ for a space
    const std::string   m_strTitle;
    const Corner        m_corner;
    HudScreen           m_screen;
    HudPlace            m_place;
    WantedSize          m_wanted;
    int                 m_version = -1;     // of the kept places, which PutAllBack changes
    bool                m_bOldSize = false;
    bool                m_bOlder = false;

    // for the script of the part
    Changeable<float>   m_pfMode;           // 0 where the game puts it, 1 at the kept place, and 2 held by the mouse
    Changeable<float>   m_pfX, m_pfY;       // the kept place
    Changeable<float>   m_pfHeldX, m_pfHeldY;
    Changeable<float>   m_pfSize, m_pfHigh, m_pfOldSize;
    Changeable<float>   m_pfSolid;          // 1 while it lies over another panel, so its background hides that one
    Changeable<bool>    m_pbLoose;          // not pinned
    Changeable<bool>    m_pbPointer;        // the bar and the rest show
    BoxRef              m_pbox;             // of the script that shows now. Null if none does

    // for the script with the bar
    std::function<void()> m_fnGear;
    unsigned            m_pendingCard = 0;  // the box whose gear was clicked
    Changeable<bool>    m_pbShown;
    Changeable<float>   m_pfFade;
    Changeable<bool>    m_pbOff;
    bool                m_bFade = false;
    std::chrono::steady_clock::time_point m_awaySince;
    Changeable<float>   m_pfBoxX, m_pfBoxY, m_pfBoxWidth, m_pfBoxHeight;

    // the mouse
    Drag                m_drag = Drag::None;
    bool                m_bMoved = false;   // since the press
    bool                m_bLetGo = false;   // the next Update keeps the place
    Point               m_room = Point(0, 0);       // the window at the last Update
    Point               m_pointDrag = Point(0, 0);  // how far, since the press
    Rect                m_rectPress = Rect(0, 0, 0, 0);
    float               m_sizePress = 1.0f, m_highPress = 1.0f;
    int                 m_cLinesPress = 0;

    static float Read(Number* pnumber);
    Rect ReadBox() const;
    static Point GetRoom();
    void Load();
    void Show();
    bool IsThere() const;
    bool InView() const;
    void EndDrag();
    void Press(Drag drag);
    void Move(const Point& point);
    void BringToTop();
    void Keep();
    void ClearWanted();

public:
    HudPart(const char* szName, const char* szTitle, HudScreen screen, Corner corner);

    ~HudPart();

    void OpenCard();
    HudScreen GetCardScreen() const { return m_screen; }
    const std::string& GetCardTitle() const { return m_strTitle; }
    static std::vector<TRef<HudPart>> CardParts(bool includeEmpty = false);
    unsigned CardBoxId() const { return m_pbox ? m_pbox->id : 0; }
    static std::vector<TRef<HudPart>> ScreenParts(HudScreen screen);
    static std::vector<TRef<HudPart>> ViewParts();
    void KeepPlace(bool swap);
    bool IsOlder() const { return m_bOlder; }
    bool HasHeight() const { return m_corner == Corner::Both; }
    WantedSize KeptSize() const;
    void WantSize(int wide, int high);
    bool CanAdjust() const;
    CardBox PartBox() const;
    bool IsOff() const { return m_pbOff->GetValue(); }
    void SetOff(bool off);
    static bool IsPartOff(const std::string& key, HudScreen screen);
    static void SetPartOff(const std::string& key, HudScreen screen, bool off);
    int CardPercent() const;
    void SetCardPercent(int percent);
    void FlipPin();
    bool Fades() const { return m_bFade; }
    void SetFade(bool bFade);
    void PutBack();

    const std::string& GetName() const { return m_strName; }

    float GetWidthFactor() const { return m_pfSize->GetValue(); }
    float GetHeightFactor() const { return m_pfHigh->GetValue(); }

    // Returns the box of this script, for Update
    BoxRef AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map);
    void SetGear(const std::function<void()>& fnPressed) { m_fnGear = fnPressed; }
    void AddHandlesTo(std::map<std::string, std::shared_ptr<Exposer>>& map);
    // Only where the part is, for a script that keeps out of its way. "chat bar x" and so on. No width while it doesn't show
    void AddBoxTo(std::map<std::string, std::shared_ptr<Exposer>>& map);
    // Only whether the player put it somewhere: "chat bar mode", which is 0 if not
    void AddModeTo(std::map<std::string, std::shared_ptr<Exposer>>& map);

    // For a part that two screens have
    void SetScreen(HudScreen screen);

    // While the player has an older look of it (HudStylePart in hudstyles.h): that one stands in its own place and has no bar. The kept place waits.
    void SetOlder(bool bOlder);

    // Every frame, before the part's script runs: whether the bar and the rest can show on this screen, if the mouse pointer is there
    void SetPointer(bool bCanShow);
    bool ShowsPointer() const { return m_pbPointer->GetValue(); }

    // Without its pin. The parts that are empty show too while the player moves one
    bool IsLoose() const { return !m_place.bPinned && !m_bOlder; }

    // The player put it somewhere on this screen, or gave it another size
    bool IsMoved() const { return m_place.bMoved && !m_bOlder; }

    // How far up it lies among the parts that the player moved: the one moved last has the largest number. 0 if the game puts it
    int GetOrder() const;

    // Whether its box covers something of these places, in pixels of the window. False while it doesn't show
    bool Covers(const std::vector<NameArea>& areas) const;
    void SetSolid(bool bSolid) { SetIfChanged<float>(m_pfSolid, bSolid ? 1.0f : 0.0f); }

    // Whether it is solid there, so nobody sees what a click would reach under it. Not beside a short message, where nothing of its box is
    // drawn. The point is the mouse's, up from the bottom of the window. False while the mouse flies the ship
    bool HidesFromMouse(const Point& point, const std::vector<NameArea>& drawn) const;

    // Every frame, after the scripts ran: the box of the one that shows, or null
    void Update(const BoxRef& pbox);
    float GetTop() const { return m_pfBoxY->GetValue(); }

    // Where the messages at the top have to start because of this part. 0 if it isn't in their way
    float GetEnd() const;

    // Everything of every part goes back to where it started, and so do the lines of chat and the two sizes below
    static void PutAllBack();
};

//////////////////////////////////////////////////////////////////////////////
//
// What stays in the middle of the flying screen, so the player only gives it
// a size, in the menu. 1 is the size it starts with. Kept in config.json.
//
//////////////////////////////////////////////////////////////////////////////

enum class HudMiddle
{
    RoundBars,
    AimingMark
};

float GetHudMiddleSize(HudMiddle part);
SimpleModifiableValue<float>* GetHudMiddleSizeValue(HudMiddle part);
void SetHudMiddleSize(HudMiddle part, float size);

// Its line in the menu
GameOption MakeHudSizeOption(HudMiddle part, const char* szSection, const char* szName, const char* szDescription);

#endif
