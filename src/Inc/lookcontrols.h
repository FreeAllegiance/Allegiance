#ifndef _LOOKCONTROLS_H_
#define _LOOKCONTROLS_H_

#include "maparrows.h"
#include "viewhold.h"

// Who has the mouse and the keys while you look at a sector and your ship flies on (job 11b): the ship or the map. There are three ways to share
// them until a judge has picked one: "LookControls" in config.json, and a line in Controls. src/WinTrek/WinTrek.cpp asks here. It takes plain
// values and needs no other header, so tests can call it.
enum LookSharing
{
    lookAsToday     = 0,    // as F3 always was: the mouse and the turn keys move the map
    lookKeysFly     = 1,    // the keys always fly, and the mouse has the map. One key hands the mouse to the ship and back
    lookHoldForMap  = 2,    // everything flies the ship. While one key is held, the mouse has the map
    lookHandOver    = 3,    // one key hands the mouse and the keys from the ship to the map and back, and a bright edge shows who has them
};

inline LookSharing CleanLookSharing(int sharing)
{
    return sharing >= lookAsToday && sharing <= lookHandOver ? (LookSharing)sharing : lookAsToday;
}

// The three ways after each other, for the line in the menu
inline LookSharing NextLookSharing(LookSharing sharing)
{
    return sharing == lookHandOver ? lookKeysFly : LookSharing(sharing + 1);
}

enum class LookOwner
{
    Ship,
    Map,
};

// What a key is for. The same key can do one thing for the ship and another one for the map.
enum class LookKey
{
    Turn,       // turn and roll the ship, or slide and roll the map
    Slide,      // thrust to the sides, up and down, or slide the map
    Zoom,       // the pilot's view, or the map
    Fly,        // all that only a ship has: thrust ahead and back, throttle, booster, weapons, mines, chaff
};

class LookControls
{
private:
    LookSharing m_sharing = lookAsToday;
    bool        m_bLooking = false;
    bool        m_bShipLarge = false;
    bool        m_bHalves = false;          // both pictures are equally large, side by side
    bool        m_bMouseIsStick = false;    // the player flies with the mouse in the cockpit too ("Fly with the mouse" in the menu)
    bool        m_bHanded = false;          // the key was pressed, an odd number of times
    bool        m_bHeld = false;            // the key is down

    bool        m_bPictureClicks = false;
    bool        m_bChoosingView = false;
    bool        m_bForceSteer = false;
    bool        m_bBorrowedPointer = false;

    // Who has them before the key is pressed. The window comes from the map, so the map has them there. On the full screen you fly as in the cockpit,
    // and side by side too, for a player who flies with the mouse.
    LookOwner GetFirst() const
    {
        return m_bShipLarge || (m_bHalves && m_bMouseIsStick) ? LookOwner::Ship : LookOwner::Map;
    }

    static LookOwner Other(LookOwner owner)
    {
        return owner == LookOwner::Ship ? LookOwner::Map : LookOwner::Ship;
    }

public:
    // The look begins, or the pictures changed places. bShipLarge: your own ship fills the screen. bHalves: it has one half of it.
    void Start(LookSharing sharing, bool bShipLarge, bool bMouseIsStick, bool bHalves = false)
    {
        m_sharing = sharing;
        m_bLooking = true;
        m_bChoosingView = false;
        EnablePictureClicks(false);
        m_bShipLarge = bShipLarge;
        m_bMouseIsStick = bMouseIsStick;
        m_bHalves = bHalves;
        m_bHanded = false;
        m_bHeld = false;
    }

    void Stop()
    {
        m_bLooking = false;
        m_bChoosingView = false;
        EnablePictureClicks(false);
        m_bHanded = false;
        m_bHeld = false;
    }

    void EnablePictureClicks(bool enabled)
    {
        if (enabled && !m_bPictureClicks && m_bLooking && m_sharing == lookHoldForMap)
            m_bHanded = GetFirst() != LookOwner::Ship;    // this way starts with the ship
        m_bPictureClicks = enabled && m_bLooking;
        if (!m_bPictureClicks) {
            m_bForceSteer = false;
            BorrowPointer(false);
        }
    }

    bool PictureClicks() const { return m_bPictureClicks; }
    void SetChoosingView(bool choosing) { m_bChoosingView = choosing; }
    bool IsChoosingView() const { return m_bChoosingView; }
    inline void BorrowPointer(bool borrowed) { m_bBorrowedPointer = c_bViewHold && PictureClicks() && borrowed; }
    inline bool HasBorrowedPointer() const { return m_bBorrowedPointer; }

    void TakePicture(LookOwner owner)
    {
        if (!PictureClicks())
            return;
        m_bHanded = owner != GetFirst();
        m_bForceSteer = owner == LookOwner::Ship;
    }

    bool IsLooking() const              { return m_bLooking; }
    bool IsShipLarge() const            { return m_bShipLarge; }
    bool IsHalves() const               { return m_bHalves; }
    LookSharing GetSharing() const      { return m_sharing; }
    bool IsSharing() const              { return m_bLooking && m_sharing != lookAsToday; }  // false: everything is as F3 always was
    void SetMouseIsStick(bool bIsStick)
    {
        if (bIsStick != m_bMouseIsStick)
            BorrowPointer(false);
        if (bIsStick != m_bMouseIsStick && m_bForceSteer) {
            m_bForceSteer = false;
            m_bHanded = false;
        }
        if (m_bHalves && bIsStick != m_bMouseIsStick)
            m_bHanded = false;      // it says who is first there, so this is a new start
        m_bMouseIsStick = bIsStick;
    }

    // The key that hands them over. Call it every frame with whether it is down. True if somebody else has something now.
    bool SetKey(bool bDown)
    {
        if (!m_bLooking || bDown == m_bHeld)
            return false;
        const LookOwner mouse = GetMouse(), keys = GetKeys();
        m_bHeld = bDown;
        if (bDown && m_sharing != lookHoldForMap) {
            m_bHanded = !m_bHanded;
            m_bForceSteer = false;
        }
        return GetMouse() != mouse || GetKeys() != keys;
    }

    // The same for a key that is pressed and not held, such as the one that gives you the pointer in the cockpit. False if this way has no hand over.
    // With the ship large and a mouse that doesn't steer, it changes nothing that a player sees, so that key switches the steering on there.
    bool HandOver()
    {
        if (!m_bLooking || (!PictureClicks() && (m_sharing == lookAsToday || m_sharing == lookHoldForMap)))
            return false;
        m_bHanded = !m_bHanded;
        m_bForceSteer = false;
        return true;
    }

    // The map gets the mouse, because there is something to pick on it. True if the ship had it until now. With clicks on the pictures that
    // counts for a free pointer too: a right click on the small map gives an order only while the map has the mouse.
    bool GiveMapTheMouse()
    {
        if (!m_bLooking)
            return false;
        if (PictureClicks()) {
            const bool bShipHadIt = GetMouse() == LookOwner::Ship || HasBorrowedPointer();
            BorrowPointer(false);
            TakePicture(LookOwner::Map);
            return bShipHadIt;
        }
        return !DoesMouseMoveMap() && HandOver() && DoesMouseMoveMap();
    }

    LookOwner GetMouse() const
    {
        if (!m_bLooking)
            return LookOwner::Ship;
        if (PictureClicks()) {
            if (m_sharing == lookHoldForMap && m_bHeld)
                return LookOwner::Map;
            return m_bHanded ? Other(GetFirst()) : GetFirst();
        }
        switch (m_sharing)
        {
            case lookKeysFly:
            case lookHandOver:
                return m_bHanded ? Other(GetFirst()) : GetFirst();
            case lookHoldForMap:
                return m_bHeld ? LookOwner::Map : LookOwner::Ship;
            default:
                return GetFirst();
        }
    }

    // The keys that both can use: Turn and Slide
    LookOwner GetKeys() const
    {
        if (!m_bLooking)
            return LookOwner::Ship;
        switch (m_sharing)
        {
            case lookKeysFly:
            case lookHoldForMap:
                return LookOwner::Ship;
            case lookHandOver:
                return GetMouse();
            default:
                return GetFirst();
        }
    }

    LookOwner GetOwner(LookKey key) const
    {
        switch (key)
        {
            case LookKey::Turn:
            case LookKey::Slide:
                return GetKeys();
            case LookKey::Zoom:     // in the small picture a pilot has nothing to zoom, so the map gets it with every way
                return m_bLooking && !(m_bShipLarge && GetMouse() == LookOwner::Ship) ? LookOwner::Map : LookOwner::Ship;
            default:
                return LookOwner::Ship;
        }
    }

    // A joystick always flies: its axes, and every button on it. As F3 always was, a button with one of the shared keys moved the map.
    LookOwner GetJoystickOwner(LookKey key) const
    {
        return m_bLooking && m_sharing == lookAsToday ? GetOwner(key) : LookOwner::Ship;
    }

    // Whether the mouse works as a stick now, so that it has no pointer. In the cockpit the player's own choice counts. A player who hands the mouse
    // to the ship wants to steer with it, whatever they chose there.
    bool DoesMouseSteer() const
    {
        if (HasBorrowedPointer())
            return false;
        if (PictureClicks())
            return GetMouse() == LookOwner::Ship && (m_bForceSteer || m_bMouseIsStick || (m_bHanded && m_sharing != lookHoldForMap));
        if (!m_bLooking || (m_sharing == lookAsToday && m_bShipLarge))
            return m_bMouseIsStick;
        if (m_sharing == lookAsToday || GetMouse() == LookOwner::Map)
            return false;
        return m_bMouseIsStick || (m_bHanded && m_sharing != lookHoldForMap);
    }

    // Whether the mouse moves the map: turning it with the middle button, sliding it at the edge of the screen, and picking things on it.
    // A mouse that doesn't steer has nothing to do for the ship, so it keeps its pointer.
    bool DoesMouseMoveMap() const
    {
        return m_bLooking && !DoesMouseSteer() && (PictureClicks() || !(m_sharing == lookAsToday && m_bShipLarge));
    }

    // With that one way, and always side by side: the bright edge goes around the picture that GetMouse() names
    bool HasEdge() const
    {
        return m_bLooking && (m_sharing == lookHandOver || (m_bHalves && m_sharing != lookAsToday));
    }

    // One line that tells how, with %s where the name of the key goes. Empty if there is nothing to tell.
    const char* GetHint() const
    {
        if (!m_bLooking)
            return "";
        const bool bMouseFlies = GetMouse() == LookOwner::Ship;
        switch (m_sharing)
        {
            case lookKeysFly:
                return bMouseFlies ? "Mouse and keys fly your ship. %s: mouse to the map" : "Keys fly your ship. %s: mouse to your ship";
            case lookHoldForMap:
                return bMouseFlies ? "You fly your ship. Hold %s to move the map" : "The mouse moves the map";
            case lookHandOver:
                return bMouseFlies ? "You fly your ship. %s: move the map" : "You move the map. %s: fly your ship";
            default:
                return "";
        }
    }
};

// Who has the mouse now
enum class MouseOwner
{
    Ship,       // it steers, and has no pointer
    Map,        // it moves the map and picks things on it
    Window,     // it is a pointer for what is open, or for the panels in the cockpit
};

// What the game knows besides the look
struct MouseFacts
{
    bool bActive = true;            // our window is in front
    bool bMenu = false;             // a menu or a popup is open
    bool bGameSetup = false;        // Game setup is open
    bool bFlying = false;           // our ship is in space, or we are a gunner in one
    bool bFlightView = false;       // the cockpit, or the view from outside that has the controls (vmCombat, vmOverride)
    bool bPanel = false;            // a panel that takes the mouse is open
    bool bMapView = false;          // the map fills the screen: F3, in space or in a base
};

// Whether the map gets the mouse if nothing is open: not while the mouse flies the ship during a look
inline bool CanMapHaveMouse(const LookControls& look)
{
    return !look.IsChoosingView() && look.DoesMouseMoveMap() == look.IsLooking();
}

inline MouseOwner GetMouseOwner(const LookControls& look, const MouseFacts& facts)
{
    if (!facts.bActive || facts.bMenu || facts.bGameSetup || facts.bPanel)
        return MouseOwner::Window;
    if (look.DoesMouseSteer() && facts.bFlying && (facts.bFlightView || look.IsSharing()))
        return MouseOwner::Ship;
    if (CanMapHaveMouse(look) && (facts.bMapView || look.DoesMouseMoveMap()))
        return MouseOwner::Map;
    return MouseOwner::Window;
}

#endif
