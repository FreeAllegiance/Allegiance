#ifndef _LIVEBASERULES_H_
#define _LIVEBASERULES_H_

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>

// The rules of the live base (src/WinTrek/livebase.h): the new hangar with the sector outside behind it. They take plain values and
// need only the standard library, so tests can call them. Sectors are their ids, and c_noLiveSector is none.

const int c_noLiveSector = -1;

// Whether a docked player gets the live base, or else the new hangar
struct LiveBaseFacts
{
    bool    bSetting = false;       // Ui.LiveBase
    bool    bNewHangar = false;     // Ui.UseOldBaseUi is false. The classic hangar has no live view
    bool    bConnected = false;     // to a server, which shows us the sector
    bool    bLesson = false;        // it has no server, and shows every sector itself
    bool    bHangarChosen = false;  // the player pressed "Hangar" since they docked
    bool    bFailed = false;        // its script failed since they docked
};

inline bool ShowsLiveBase(const LiveBaseFacts& facts)
{
    return facts.bSetting && facts.bNewHangar && (facts.bConnected || facts.bLesson) && !facts.bHangarChosen && !facts.bFailed;
}

// Whether the small map in flight, and the map of the command view, have the look of the live base's map. What the new hangar shows (HangarView
// in hangarview.h) and whether its script failed is not in here: nothing that happens in base may change the screen that a player flies with.
struct NewFlightMapFacts
{
    bool    bModernHUD = false;     // the other HUD styles have their own map
    bool    bNewHangar = false;     // Ui.UseOldBaseUi is false. Who has the classic hangar keeps the map that goes with it
    bool    bLesson = false;        // its texts tell about the older map
};

inline bool HasNewFlightMap(const NewFlightMapFacts& facts)
{
    return facts.bModernHUD && facts.bNewHangar && !facts.bLesson;
}

// The server shows a docked player the sector they ask for, and answers with it. This says when to ask, so that what shows in the end is
// what the player wants, however fast they click: an answer to an older click can still be on its way, and then the next one waits for it.
class LiveViewRequest
{
private:
    int     m_idAsked = c_noLiveSector;
    float   m_seconds = 0.0f;   // since then

public:
    static constexpr float c_secondsPatience = 4.0f;    // the server gives no answer to a ship that isn't in a base at that moment

    // Call it every frame. Returns the sector to ask for now, or c_noLiveSector.
    int Update(int idShown, int idWanted, float dt)
    {
        m_seconds += dt;
        if (m_idAsked != c_noLiveSector && (idShown == m_idAsked || m_seconds >= c_secondsPatience))
            m_idAsked = c_noLiveSector;
        if (m_idAsked != c_noLiveSector || idWanted == c_noLiveSector || idWanted == idShown)
            return c_noLiveSector;
        m_idAsked = idWanted;
        m_seconds = 0.0f;
        return idWanted;
    }
};

// How long the wanted sector hasn't been there. Until it is, the window shows the last one or nothing, so a line says what goes on.
class LiveViewWait
{
private:
    int     m_idWanted = c_noLiveSector;
    float   m_seconds = 0.0f;

public:
    static constexpr float c_secondsSilent = 0.5f;  // most answers come before that, and then no line flashes up
    static constexpr float c_secondsLong = 10.0f;   // LiveViewRequest has asked three times by then

    // Call it every frame
    void Update(int idShown, int idWanted, float dt)
    {
        m_seconds = idShown == idWanted || idWanted != m_idWanted ? 0.0f : m_seconds + dt;
        m_idWanted = idWanted;
    }

    bool IsLong() const { return m_seconds >= c_secondsLong; }

    // In the middle of the window. Empty when there is nothing to say.
    std::string GetText(const std::string& strSector) const
    {
        return m_seconds < c_secondsSilent ? ""
            : !IsLong() ? "Waiting for the view of " + strSector + "..."
            : "There is no view of " + strSector + " yet. You can launch, and everything else works too.";
    }
};

////////////////////////////////////////////////////////////////////////////////////////////////////
//
// Moving to another base with one click on the map
//
////////////////////////////////////////////////////////////////////////////////////////////////////

enum class LiveMapClick {
    None,   // we are on our way to another base
    Home,   // look at our own base again
    Move,   // to the base there
    Look,   // at the sector there, from where we are
};

// What a click on a sector does. A base there is one that we can move to. Someone aboard another ship only looks, because moving would
// take them out of it: the teleport panel does that. bOnlyLooks is for a map that doesn't move anybody now: F3 brought the whole sector, or
// the player picks a rock.
inline LiveMapClick GetLiveMapClick(bool bMoving, bool bHome, bool bBaseThere, bool bAboard, bool bOnlyLooks = false)
{
    return bMoving ? LiveMapClick::None
        : bHome ? LiveMapClick::Home
        : bBaseThere && !bAboard && !bOnlyLooks ? LiveMapClick::Move
        : LiveMapClick::Look;
}

enum class LiveMove {
    None,       // nothing goes on
    Going,
    Slow,       // the server takes long. Only once in a move, and then it goes on
    Arrived,    // the rest are only once too, and they end it
    LostShip,   // there, but that base can't keep our ship and gave us another one, or none
    Failed,     // the server didn't move us
};

// Follows a move from the request to the end. Stations and hulls are their ids, and no hull is -1.
class LiveMoveTracker
{
private:
    bool    m_bGoing = false;
    bool    m_bSlow = false;
    int     m_idStation = -1;
    int     m_idHull = -1;
    float   m_seconds = 0.0f;

public:
    static constexpr float c_secondsQuiet = 2.0f;   // until then nothing covers the screen

    bool IsGoing() const { return m_bGoing; }

    void Start(int idStation, int idHull)
    {
        m_bGoing = true;
        m_bSlow = false;
        m_idStation = idStation;
        m_idHull = idHull;
        m_seconds = 0.0f;
    }

    // Call it every frame. The game is locked until the server has answered, and until a new ship is loaded out if there is one.
    LiveMove Update(int idStationNow, int idHullNow, bool bLocked, float dt)
    {
        if (!m_bGoing)
            return LiveMove::None;
        if (bLocked)
        {
            m_seconds += dt;
            if (m_seconds < c_secondsQuiet || m_bSlow)
                return LiveMove::Going;
            m_bSlow = true;
            return LiveMove::Slow;
        }
        m_bGoing = false;
        return idStationNow != m_idStation ? LiveMove::Failed
            : idHullNow != m_idHull ? LiveMove::LostShip
            : LiveMove::Arrived;
    }
};

// The line about it. Bases are like "Outpost in Altair", and a ship can be empty.
inline std::string GetLiveMoveText(LiveMove move, const std::string& strTo, const std::string& strFrom,
    const std::string& strShipBefore, const std::string& strShipNow)
{
    switch (move)
    {
    case LiveMove::Going:
    case LiveMove::Slow:
        return "Moving to " + strTo + "...";
    case LiveMove::Arrived:
        return "You moved to " + strTo + (strShipNow.empty() ? "." : " with your " + strShipNow + ".");
    case LiveMove::LostShip:
        return "You moved to " + strTo + (strShipBefore.empty() ? "." : ", which can't keep your " + strShipBefore + ".")
            + (strShipNow.empty() ? " You have no ship now." : " Your ship now: " + strShipNow + ".");
    case LiveMove::Failed:
        return "You couldn't move. You are still at " + strFrom + ".";
    default:
        return "";
    }
}

// The line at the top of the map, before each click ("Other sectors in F3" is on). There is room for two lines of about 42 letters. The
// sectors are their names, or empty.
struct LiveMapLine
{
    std::string strHome;            // our own one
    std::string strLooking;         // the other one that shows, or empty at our own
    std::string strPointed;         // the one under the mouse
    LiveMapClick click = LiveMapClick::None;    // what a click there does
    std::string strLosesShip;       // the ship that the base there can't keep
    std::string strWhyNoMove;       // why a click doesn't move us to the base of ours there
    bool bAtLook = false;           // F3 brought the whole sector, so clicks only look until one on our own sector
    bool bCanMove = false;          // another sector has a base that we can move to, and we aren't aboard someone's ship
};

inline std::string GetLiveMapLine(const LiveMapLine& line)
{
    const bool bPointed = !line.strPointed.empty();
    const bool bAtHome = bPointed && line.strPointed == line.strHome;
    if (bPointed && !bAtHome && line.click == LiveMapClick::Move)
        return line.strLosesShip.empty() ? "Click to move to this base" : "This base can't keep your " + line.strLosesShip;
    if (bPointed && line.strPointed == line.strLooking)
        return "Looking at " + line.strLooking;
    if (bPointed && !bAtHome && !line.strWhyNoMove.empty())
        return line.strWhyNoMove;
    if (bPointed && !bAtHome)
        return "Click to look at " + line.strPointed;
    if (line.bAtLook && line.bCanMove)
        return bPointed ? "Click your own sector to move again" : "A click only looks. Click your own sector to move again.";
    if (!line.strLooking.empty())
        return bPointed ? "Click to go back to your base" : "Click " + line.strHome + " to go back to your base";
    if (bPointed)
        return "You're here";
    return line.bCanMove ? "Click your base to move, any other to look" : "Click a sector to look at it";
}

// The line without all that, as it was. Looking and pointing are at sectors, or empty, and the ship is one that the base there can't keep,
// or empty. bCanMove says whether any other sector has a base of ours.
inline std::string GetLiveMapHint(const std::string& strLooking, const std::string& strHome, bool bPointingAtBase,
    const std::string& strLosesShip, bool bAboard, bool bCanMove)
{
    if (bPointingAtBase && !bAboard)
        return strLosesShip.empty() ? "Click to move to this base" : "This base can't keep your " + strLosesShip;
    if (!strLooking.empty())
        return "Click " + strHome + " to go back to your base";
    return bAboard || !bCanMove ? "Click a sector to look at it" : "Click your base to move, any other to look";
}

////////////////////////////////////////////////////////////////////////////////////////////////////
//
// The red line about something of ours in danger
//
////////////////////////////////////////////////////////////////////////////////////////////////////

struct LiveWarning
{
    int idSector = c_noLiveSector;
    int threat = 0;     // a larger one is worse. 0 is none
};

// Which one shows. It stays with a sector as long as no other one is worse, and for some time after it is over, so that the line doesn't
// change while someone reads it or is about to click it.
class LiveWarningChooser
{
private:
    LiveWarning m_shown;
    float       m_secondsOver = 0.0f;

public:
    static constexpr float c_secondsStays = 5.0f;

    // Call it every frame with all there are now. Returns the one to show, with no sector for none.
    const LiveWarning& Update(const std::vector<LiveWarning>& warnings, float dt)
    {
        LiveWarning worst;
        int threatShown = 0;
        for (const LiveWarning& warning : warnings)
        {
            if (warning.threat > worst.threat)
                worst = warning;
            if (warning.idSector == m_shown.idSector)
                threatShown = warning.threat;
        }

        m_secondsOver = threatShown > 0 ? 0.0f : m_secondsOver + dt;
        if (threatShown > 0)
            m_shown.threat = threatShown;
        if (m_shown.idSector == c_noLiveSector || m_secondsOver >= c_secondsStays || (worst.threat > m_shown.threat))
        {
            m_shown = worst;
            m_secondsOver = 0.0f;
        }
        return m_shown;
    }
};

// The text is the game's own for that warning, such as "Station at risk of capture" or "Miner at risk". The base is the only one of ours in
// that sector, or empty if there are more, because the warning doesn't say which one it is.
inline std::string GetLiveWarningText(const std::string& strText, const std::string& strBase, const std::string& strSector)
{
    const std::string strStation = "Station";
    if (!strBase.empty() && strText.compare(0, strStation.size() + 1, strStation + " ") == 0)
        return strBase + " in " + strSector + " is" + strText.substr(strStation.size());
    return strText + " in " + strSector;
}

// The button does the same as a click on that sector in the map. Empty for our own base while we see it.
inline std::string GetLiveWarningButton(LiveMapClick click, bool bLooking)
{
    return click == LiveMapClick::Move ? "Go there"
        : click == LiveMapClick::Look ? "Look"
        : click == LiveMapClick::Home && bLooking ? "Back to base"
        : "";
}

////////////////////////////////////////////////////////////////////////////////////////////////////
//
// The "Launch from" buttons: a move to another base and a launch from there with one click
//
////////////////////////////////////////////////////////////////////////////////////////////////////

// How many warps away each sector is. The links are pairs of sectors. A sector without a known way isn't in it.
inline std::map<int, int> GetLiveJumps(int idFrom, const std::vector<std::pair<int, int>>& links)
{
    std::map<int, int> jumps = { { idFrom, 0 } };
    std::vector<int> open = { idFrom };
    for (size_t i = 0; i < open.size(); ++i)
    {
        for (const std::pair<int, int>& link : links)
        {
            const int idNext = link.first == open[i] ? link.second : link.second == open[i] ? link.first : open[i];
            if (jumps.count(idNext) == 0)
            {
                jumps[idNext] = jumps[open[i]] + 1;
                open.push_back(idNext);
            }
        }
    }
    return jumps;
}

struct LiveOtherBase
{
    int     idStation;
    int     threat;         // of LiveWarning, or 0
    int     jumps;          // from our base
    bool    bKeepsShip;
};

const size_t c_cLiveLaunchBases = 2;

// The bases on the buttons. First come those in danger, then the closest. A button keeps its base until we move, or until that base is gone
// or can't keep our ship, so that it never changes under the mouse just because something happened elsewhere.
class LiveLaunchBases
{
private:
    std::vector<int> m_ids;

    static bool IsBetter(const LiveOtherBase& a, const LiveOtherBase& b)
    {
        return a.threat != b.threat ? a.threat > b.threat
            : a.jumps != b.jumps ? a.jumps < b.jumps
            : a.idStation < b.idStation;
    }

public:
    void Clear() { m_ids.clear(); }

    // Returns the stations, the first button's first
    const std::vector<int>& Update(std::vector<LiveOtherBase> bases)
    {
        bases.erase(std::remove_if(bases.begin(), bases.end(), [](const LiveOtherBase& base) { return !base.bKeepsShip; }), bases.end());
        std::stable_sort(bases.begin(), bases.end(), IsBetter);

        auto fnIsShown = [this](const LiveOtherBase& base) {
            return std::find(m_ids.begin(), m_ids.end(), base.idStation) != m_ids.end();
        };
        std::vector<int> others;
        for (const LiveOtherBase& base : bases)
        {
            if (!fnIsShown(base))
                others.push_back(base.idStation);
        }

        std::vector<int> ids;
        size_t iOther = 0;
        for (size_t i = 0; i < c_cLiveLaunchBases; ++i)
        {
            const bool bStays = i < m_ids.size() && std::any_of(bases.begin(), bases.end(),
                [this, i](const LiveOtherBase& base) { return base.idStation == m_ids[i]; });
            if (bStays)
                ids.push_back(m_ids[i]);
            else if (iOther < others.size())
                ids.push_back(others[iOther++]);
        }
        m_ids = ids;
        return m_ids;
    }
};

// What a button says about its base. The text is the game's own for the warning there, or empty without one.
inline std::string GetLiveBaseStateText(const std::string& strText)
{
    const std::string strStation = "Station at ";
    if (strText.empty())
        return "Quiet";
    return strText.compare(0, strStation.size(), strStation) == 0 ? "At " + strText.substr(strStation.size()) : strText;
}

// A click can be on its way while a button gets another base, or while the row of them changes and Launch gets wider or narrower. It would
// launch from another base than the player read. So a button only works when it has been what it is for a moment.
class LiveLaunchGuard
{
private:
    std::vector<int>    m_ids;
    std::vector<float>  m_seconds;      // that each button has had its base
    float               m_secondsRow = c_secondsSettles;    // that there have been this many
    float               m_secondsLaunch = c_secondsSettles; // since the large one took the place of another
    bool                m_bShown = false;

public:
    static constexpr float c_secondsSettles = 0.5f;
    static constexpr float c_secondsFrame = 0.1f;   // a long frame counts for less, because the player saw only one picture in that time

    // Call it every frame with the bases on the buttons
    void Update(const std::vector<int>& ids, float dt)
    {
        if (dt > c_secondsFrame)
            dt = c_secondsFrame;
        m_secondsRow = m_bShown && ids.size() != m_ids.size() ? 0.0f : m_secondsRow + dt;
        m_secondsLaunch = m_bShown && ids.size() < m_ids.size() ? 0.0f : m_secondsLaunch + dt;
        std::vector<float> seconds;
        for (size_t i = 0; i < ids.size(); ++i)
            seconds.push_back(i < m_ids.size() && ids[i] == m_ids[i] ? m_seconds[i] + dt : 0.0f);
        m_ids = ids;
        m_seconds = seconds;
        m_bShown = true;
    }

    // The base that a click on this button is for, or -1 if that isn't sure
    int GetStation(size_t iButton) const
    {
        return iButton < m_ids.size() && m_seconds[iButton] >= c_secondsSettles && m_secondsRow >= c_secondsSettles ? m_ids[iButton] : -1;
    }

    // Whether a click on the large button is meant for it. When it gets narrower, what is left of it was its own before, so the click is.
    bool IsLaunchSure() const { return m_secondsLaunch >= c_secondsSettles; }
};

// The same for the button in a warning, which can take us to another base. It can come up where a click was meant for something else, and it moves
// when a text over it comes or goes.
class LiveWarningGuard
{
private:
    std::string m_strShown;
    float       m_seconds = 0.0f;   // that it has been the same

public:
    // Which warning it is, and everything that decides where it is
    void Show(const std::string& strShown)
    {
        if (strShown == m_strShown)
            return;
        m_strShown = strShown;
        m_seconds = 0.0f;
    }

    // Call it every frame
    void Update(float dt) { m_seconds += std::min(dt, LiveLaunchGuard::c_secondsFrame); }

    bool IsSure() const { return m_seconds >= LiveLaunchGuard::c_secondsSettles; }
};

// After a move that was meant to end with a launch: only from the base that was asked for, and only with the same ship, with the same
// parts and ammo in the same places.
inline bool MayLaunchAfterMove(LiveMove move, bool bSameLoadout)
{
    return move == LiveMove::Arrived && bSameLoadout;
}

// Added to the line about such a move when it ends without a launch
inline std::string GetLiveNoLaunchText(LiveMove move, bool bSameLoadout)
{
    if (move == LiveMove::LostShip || move == LiveMove::Failed)
        return " You haven't launched.";
    return move == LiveMove::Arrived && !bSameLoadout ? " Your parts changed, so you haven't launched." : "";
}

////////////////////////////////////////////////////////////////////////////////////////////////////
//
// What the ship carries, beside the buttons
//
////////////////////////////////////////////////////////////////////////////////////////////////////

struct LiveShipRow
{
    std::string strKey;     // "1", or empty
    std::string strName;
    std::string strText;    // on the right, such as how many missiles

    bool operator==(const LiveShipRow& other) const
    {
        return strKey == other.strKey && strName == other.strName && strText == other.strText;
    }
};

const size_t c_cLiveShipRows = 10; // more don't fit under the map

// A large ship can have more. Then the last row says how many aren't there.
inline std::vector<LiveShipRow> FitLiveShipRows(std::vector<LiveShipRow> rows, size_t cMax)
{
    if (cMax == 0 || rows.size() <= cMax)
        return rows;
    const size_t cLeft = rows.size() - (cMax - 1);
    rows.resize(cMax - 1);
    rows.push_back({ "", "And " + std::to_string(cLeft) + " more", "" });
    return rows;
}

inline std::string GetLiveCargoText(int cUsed, int cSlots)
{
    return cUsed == 0 ? "Empty" : cUsed >= cSlots ? "Full" : std::to_string(cUsed) + " used, " + std::to_string(cSlots - cUsed) + " free";
}

////////////////////////////////////////////////////////////////////////////////////////////////////
//
// The short list of ships to change to, beside our ship. A click on one takes it, as "Buy ship" in the loadout does
//
////////////////////////////////////////////////////////////////////////////////////////////////////

struct LiveShipOffer
{
    int         id = -1;        // of the hull
    std::string strName;
    std::string strPrice;       // "$250" or "Free". Empty for the ship that we have
    std::string strNote;        // "Flying now", or why we can't take it
    bool        bNow = false;   // we have it
    bool        bGray = false;  // we can't take it
};

// Whether that list is open. The second click of a double click does nothing: it would close the list again, or go to what was under the row.
class LiveShipList
{
private:
    bool    m_bOpen = false;
    bool    m_bTaken = false;
    float   m_seconds = 0.0f;   // since the click that opened it or took a ship

public:
    static constexpr float c_secondsDoubleClick = 0.5f;

    bool IsOpen() const { return m_bOpen; }

    // The place where it was still takes the clicks
    bool IsJustTaken() const { return m_bTaken && m_seconds < c_secondsDoubleClick; }

    // On the ship, or beside the open list. True if that opened it.
    bool OnClick()
    {
        if (m_bOpen && m_seconds < c_secondsDoubleClick)
            return false;
        m_bOpen = !m_bOpen;
        m_bTaken = false;
        m_seconds = 0.0f;
        return m_bOpen;
    }

    // A click on a ship in it
    void OnTaken()
    {
        m_bOpen = false;
        m_bTaken = true;
        m_seconds = 0.0f;
    }

    void Close() { m_bOpen = false; }

    // Call it every frame. A long one counts for less, because the player saw only one picture in that time.
    void Update(float dt) { m_seconds += std::min(dt, LiveLaunchGuard::c_secondsFrame); }
};

enum class LiveShipChange {
    None,       // nothing goes on
    Going,
    Slow,       // the server takes long. Only once in a change, and then it goes on
    Done,       // the rest are only once too, and they end it
    Incomplete, // the base didn't have all of it any more
    Failed,     // it ended without an answer
};

// Follows the change of a ship from the request to the end
class LiveShipTracker
{
private:
    bool    m_bGoing = false;
    bool    m_bSlow = false;
    bool    m_bAnswered = false;
    bool    m_bEverything = false;
    float   m_seconds = 0.0f;

public:
    bool IsGoing() const { return m_bGoing; }

    void Start()
    {
        *this = LiveShipTracker();
        m_bGoing = true;
    }

    // The server has given us what it could
    void OnAnswer(bool bEverything)
    {
        m_bAnswered = true;
        m_bEverything = bEverything;
    }

    // Call it every frame. The game is locked until the server has answered. Training has no server, so there the answer comes at once.
    LiveShipChange Update(bool bLocked, float dt)
    {
        if (!m_bGoing)
            return LiveShipChange::None;
        if (!m_bAnswered && bLocked)
        {
            m_seconds += dt;
            if (m_seconds < LiveMoveTracker::c_secondsQuiet || m_bSlow)
                return LiveShipChange::Going;
            m_bSlow = true;
            return LiveShipChange::Slow;
        }
        m_bGoing = false;
        return !m_bAnswered ? LiveShipChange::Failed : m_bEverything ? LiveShipChange::Done : LiveShipChange::Incomplete;
    }
};

// The line about it. bLaunches is for a click on Launch before the ship was there. The ship that we have now can be empty.
inline std::string GetLiveShipChangeText(LiveShipChange change, const std::string& strWanted, const std::string& strShipNow, bool bLaunches)
{
    const std::string strNoLaunch = bLaunches ? " You haven't launched." : "";
    switch (change)
    {
    case LiveShipChange::Going:
    case LiveShipChange::Slow:
        return bLaunches ? "Launching with the " + strWanted + "..." : "Getting the " + strWanted + "...";
    case LiveShipChange::Done:
        return "Your ship now: " + strShipNow + ".";
    case LiveShipChange::Incomplete:
        return "This base didn't have all of the " + strWanted + ". Look at Ship and parts." + strNoLaunch;
    case LiveShipChange::Failed:
        return "You couldn't change your ship." + (strShipNow.empty() ? "" : " You still have the " + strShipNow + ".") + strNoLaunch;
    default:
        return "";
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////
//
// The view of the whole sector. The camera is that of the command view (F3), but the sector lies between the hangar's panels, so that none
// of them covers it, and zooming in goes to our base. Places in the window are in pixels, down from its top left corner. The places of the
// panels are those of livebase.lua, which has the same numbers.
//
////////////////////////////////////////////////////////////////////////////////////////////////////

struct LiveViewSpace
{
    float left, top, right, bottom;
};

// The investments or the teams at the top right, in the units of the two designs: small_width and small_height in livebase.lua
const float c_livePanelWidth = 580.0f, c_livePanelHeight = 368.0f;
const float c_livePanelSeconds = 0.25f;     // so long the sector takes to make room for them, and to come back

// How far that is after dt seconds more: 0 with all of the room for the sector, and 1 with the panel open
inline float MoveLivePanelShare(float share, bool bOpen, float dt)
{
    const float step = std::max(dt, 0.0f) / c_livePanelSeconds;
    return bOpen ? std::min(share + step, 1.0f) : std::max(share - step, 0.0f);
}

// panel is that share. With the panel open the sector is beside it, and in a narrow window, which has no room there, under it and between the
// chat and the order buttons. Beside it the space is high and not wide, so the sector is at the top of it: there a chat with many lines, which
// ends where the sector without the panel needs it to, touches none of it.
inline LiveViewSpace GetLiveViewSpace(float width, float height, float panel = 0.0f, float doors = 0.0f)
{
    const bool bNarrow = width < height * 1.5f; // narrow_below
    const float scale = std::min(width / (bNarrow ? 1024.0f : 1366.0f), height / 768.0f);
    const float margin = bNarrow ? 14.0f : 16.0f, gap = 12.0f;
    const float orders = bNarrow ? 256.0f : 287.0f, map = bNarrow ? 318.0f : 344.0f;
    const float below = 98.0f + 8.0f + (bNarrow ? 56.0f : 42.0f) + 6.0f + doors; // Launch and the loot
    LiveViewSpace space = { (margin + orders + gap) * scale, 116.0f * scale, width - (margin + map + gap) * scale, height - (margin + below) * scale };
    const float top = bNarrow ? (margin + c_livePanelHeight + gap) * scale : space.top;
    const float right = width - (margin + (bNarrow ? 250.0f : c_livePanelWidth) + gap) * scale;
    const float left = bNarrow ? (margin + 316.0f + gap) * scale : space.left;    // chat_width
    const float bottom = std::min(space.bottom, top + right - left);
    const float share = panel * panel * (3.0f - 2.0f * panel);  // it starts and stops gently
    space.left += (left - space.left) * share;
    space.top += (top - space.top) * share;
    space.right += (right - space.right) * share;
    space.bottom += (bottom - space.bottom) * share;
    return space;
}

// Where the camera has to be for that. x and y are where the middle of the picture goes, from the middle of the window to the right and up, in
// halves of the window's width. The near half of the sector looks larger than the far one, so its middle has to be higher by the lift for
// all of it to be in the middle.
struct LiveViewFit
{
    float distance = 1.0f;
    float x = 0.0f, y = 0.0f, lift = 0.0f;
};

// down is how steep the camera looks at the plane of the sector: 1 is straight down (or up) and 0 along it. The focus is the engine's: how
// far away something is that is as large as half of the window's width.
inline LiveViewFit FitLiveView(const LiveViewSpace& space, float width, float height, float radius, float down, float focus)
{
    const float half = std::max(width, 1.0f) / 2.0f;
    const float wide = std::max((space.right - space.left) / half, 0.1f), high = std::max((space.bottom - space.top) / half, 0.1f);
    const float flat = std::min(std::fabs(down), 1.0f);             // how high the circle looks, for its width
    const float deep = radius * std::sqrt(1.0f - flat * flat);      // how much nearer its near edge is than its middle
    const float across = focus * radius / (wide / 2.0f), up = focus * radius * flat;
    LiveViewFit fit;
    fit.distance = std::max(std::sqrt(across * across + deep * deep), (up + std::sqrt(up * up + high * high * deep * deep)) / high);
    fit.x = ((space.left + space.right) / 2.0f - half) / half;
    fit.y = (height / 2.0f - (space.top + space.bottom) / 2.0f) / half;
    fit.lift = up * deep / std::max(fit.distance * fit.distance - deep * deep, 1.0f);
    return fit;
}

// How much of the way it is out to the whole sector: 1 shows all of it, and from 0 on the base is in the middle
inline float GetLiveViewShare(float distance, float distanceWhole)
{
    const float close = 0.25f * distanceWhole;
    return std::min(std::max((distance - close) / (distanceWhole - close), 0.0f), 1.0f);
}

////////////////////////////////////////////////////////////////////////////////////////////////////
//
// The camera. It hangs outside the base, a little above it, and looks past it at the rest of the sector. It never needs steering: it
// swings slowly from side to side. Angles are in radians, and the angle around the base is that of the camera seen from the base.
//
////////////////////////////////////////////////////////////////////////////////////////////////////

struct LiveSphere
{
    float x, y, z, radius;
};

const float c_liveCameraHeight = 0.38f;         // how far above the base, seen from it
const float c_liveCameraHeightNoBase = 0.62f;   // over a sector without a base to look at
const float c_liveCameraLift = 0.07f;           // the base is this much above the middle of the window, because the buttons are below
const float c_liveCameraSwing = 0.2f;           // to each side
const float c_liveCameraSwingSeconds = 90.0f;   // there and back
const float c_liveCameraArriveSeconds = 3.0f;
const float c_liveCameraDistanceNoBase = 5000.0f;

// So that a base takes a bit more than half of the height of a wide window, whatever its size
inline float GetLiveCameraDistance(float radius)
{
    return std::min(std::max(radius * 6.5f, 300.0f), 4000.0f);
}

inline float GetLiveCameraSwing(float seconds)
{
    return c_liveCameraSwing * std::sin(seconds * 2.0f * 3.14159265f / c_liveCameraSwingSeconds);
}

// The camera starts somewhat farther out and comes in, slower and slower. This is how many times its distance it is away.
inline float GetLiveCameraArrival(float seconds)
{
    const float left = 1.0f - std::min(std::max(seconds / c_liveCameraArriveSeconds, 0.0f), 1.0f);
    return 1.0f + 0.35f * left * left * left;
}

// Something is between the camera and what it looks at, or the camera is inside it. The target gets narrower toward the camera, as it
// looks from there, so a rock in front of its edges counts too.
inline bool IsLiveCameraBlocked(const LiveSphere& target, float angle, float height, float distance, const std::vector<LiveSphere>& others)
{
    const float x = std::cos(angle) * std::cos(height), y = std::sin(angle) * std::cos(height), z = std::sin(height);
    for (const LiveSphere& other : others)
    {
        const float dx = other.x - target.x, dy = other.y - target.y, dz = other.z - target.z;
        // the point of the line from the target to the camera that is closest to it
        const float along = std::min(std::max(dx * x + dy * y + dz * z, 0.0f), distance);
        const float ex = dx - along * x, ey = dy - along * y, ez = dz - along * z;
        const float edge = target.radius * 0.7f * (1.0f - along / distance);
        const float reach = other.radius * 1.1f + 10.0f + edge;
        // it can touch the target, as a rock beside a base does, if it isn't in front of it
        if (along > target.radius && ex * ex + ey * ey + ez * ez < reach * reach)
            return true;
    }
    return false;
}

struct LiveSun
{
    float x, y; // toward it, as far as that is level
};

// The sector has the direction of its light. The engine turns x and z of it around, but not y, and gives that to the card as the way the
// light goes (m_matLight in device3d.cpp). So the sun is on the other side of that.
inline LiveSun GetLiveSun(float lightX, float lightY)
{
    return { lightX, -lightY };
}

// Around the target at the side where nothing is in the way, not even while the camera swings. Of those it prefers the side that the sun
// shines on, so that it doesn't look at the dark side of the base, and then the side away from the middle of the sector, so that the rest
// of the sector is behind the base. The score is higher for a better side, and far below zero if something is in the way everywhere.
inline float ChooseLiveCameraAngle(const LiveSphere& target, float height, float distance, const std::vector<LiveSphere>& others,
    float sunX, float sunY, float* pscore = nullptr)
{
    const int c_cAngles = 24;
    const float fromMiddle = std::sqrt(target.x * target.x + target.y * target.y);
    const float outX = fromMiddle > 1.0f ? target.x / fromMiddle : 0.0f, outY = fromMiddle > 1.0f ? target.y / fromMiddle : 0.0f;

    float angleBest = 0.0f, scoreBest = -1000.0f;
    for (int i = 0; i < c_cAngles; ++i)
    {
        const float angle = i * 2.0f * 3.14159265f / c_cAngles;
        float score = std::cos(angle) * (0.3f * outX + sunX) + std::sin(angle) * (0.3f * outY + sunY);
        for (float swing : { -c_liveCameraSwing, 0.0f, c_liveCameraSwing })
        {
            if (IsLiveCameraBlocked(target, angle + swing, height, distance, others))
                score -= 10.0f;
        }
        if (score > scoreBest)
        {
            scoreBest = score;
            angleBest = angle;
        }
    }
    if (pscore)
        *pscore = scoreBest;
    return angleBest;
}

struct LiveCameraPlace
{
    float angle, height, distance;
};

// Goes higher or farther out when a rock is in front of the side that the sun shines on, but not for a side that is almost as good
inline LiveCameraPlace ChooseLiveCamera(const LiveSphere& target, float height, float distance, const std::vector<LiveSphere>& others,
    const LiveSun& sun)
{
    static const struct { float higher, farther, cost; } c_places[] = {
        { 0.0f, 1.0f, 0.0f }, { 0.25f, 1.0f, 0.25f }, { 0.0f, 1.4f, 0.3f }, { 0.25f, 1.4f, 0.4f }, { 0.5f, 1.4f, 0.6f },
    };
    LiveCameraPlace best = { 0.0f, height, distance };
    float scoreBest = -1000.0f;
    for (const auto& place : c_places)
    {
        LiveCameraPlace here = { 0.0f, height + place.higher, distance * place.farther };
        float score = 0.0f;
        here.angle = ChooseLiveCameraAngle(target, here.height, here.distance, others, sun.x, sun.y, &score);
        if (score - place.cost > scoreBest)
        {
            scoreBest = score - place.cost;
            best = here;
        }
    }
    return best;
}

#endif
