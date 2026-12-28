#ifndef _RIPCORDANSWER_H_
#define _RIPCORDANSWER_H_

// What the game says when a ripcord doesn't start, or ends before it arrives. The server decides both. These texts only say why, from what
// the player's own copy knows. Plain values only, so src/UnitTests can try them.

struct RipcordFacts
{
    bool bAboard = false;       // riding in another ship
    bool bGhost = false;        // no lives left
    bool bDocked = false;
    bool bFlag = false;
    bool bArtifact = false;
    bool bLifepod = false;
    bool bShipCant = false;     // the hull isn't made for it
};

// While the game shows a launch or a wreck, or waits for the server to hand over a ship. No other key works then either.
constexpr const char* c_szRipcordNotNow = "You can't ripcord just now. Try again in a moment.";

// Null if the server has to be asked.
inline const char* GetRipcordRefusal(const RipcordFacts& facts)
{
    if (facts.bGhost)
        return "You have no ship to ripcord with.";
    if (facts.bAboard)
        return "You can't ripcord while you ride in another ship.";
    if (facts.bDocked)
        return "You can't ripcord from inside a base. Launch first.";
    if (facts.bFlag)
        return "You can't ripcord while you carry a flag.";
    if (facts.bArtifact)
        return "You can't ripcord while you carry an artifact.";
    if (facts.bShipCant)
        return facts.bLifepod ? "An escape pod can't ripcord." : "This ship can't ripcord.";
    return nullptr;
}

// The server found nothing to go to. bShipThere: one of our ships in the sector the player asked for takes others in. The server looks there
// first, so only that ship's energy can be the reason.
inline const char* GetRipcordDeniedText(bool bShipThere)
{
    return bShipThere
        ? "Can't ripcord: the ship there has too little energy to take you."
        : "Can't ripcord: no base, probe or ship in reach can take you.";
}

struct RipcordEndFacts
{
    bool bAboard = false;           // it was the ripcord of the ship that the player rides in, and only the pilot's copy knows why it ended
    bool bCalledOff = false;        // the player, or the autopilot of the player's ship, asked for it
    bool bLeftSector = false;       // the ship flew into another sector first
    bool bCarries = false;          // a flag or an artifact
    bool bTargetKnown = false;      // the rest only means something with this
    bool bTargetChangedSides = false;
    bool bTargetGone = false;
    bool bTargetIsShip = false;
};

inline const char* GetRipcordEndText(const RipcordEndFacts& facts)
{
    const char* szLeftSector = "Ripcord broken off: you flew into another sector.";
    if (facts.bAboard)
        return facts.bLeftSector ? szLeftSector : "Your pilot's ripcord ended early.";
    if (facts.bCalledOff)
        return "Ripcord called off.";
    if (facts.bLeftSector)
        return szLeftSector;
    if (facts.bCarries)
        return "Ripcord broken off: you picked up a flag or an artifact.";
    if (facts.bTargetKnown) {
        if (facts.bTargetChangedSides)
            return "Ripcord broken off: the target changed sides.";
        if (facts.bTargetGone)
            return "Ripcord broken off: the target is gone.";
        if (facts.bTargetIsShip)
            return "Ripcord broken off: that ship has too little energy.";
    }
    return "Ripcord broken off: the target can't take you any more.";
}

#endif
