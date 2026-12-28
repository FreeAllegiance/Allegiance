#ifndef _wintrek_sectorpick_h_
#define _wintrek_sectorpick_h_

//////////////////////////////////////////////////////////////////////////////
//
// The three ways to look at a sector without its map, and the button of the
// large map. The rules are in src/Inc/sectorpick.h.
//
//////////////////////////////////////////////////////////////////////////////

// Whether a pick shows something now. In the cockpit it doesn't
bool CanPickSector();

// Shows the sector, wherever the player is, and does nothing else
void PickSector(IclusterIGC* pcluster);
void PickSector(int idSector);

// The same for a button that opens the F3 map of a sector: in the cockpit it opens F3 first, and in the live hangar the map only looks from then on
bool CanOpenSector();
void OpenSector(int idSector);

// The keys: from the one that shows to the next or the previous one, in the order of the map's list
void StepSector(bool bNext);

// A left click into space. The second one on a wormhole shows where it leads
void ClickWormhole(IclusterIGC* pcluster, const Point& pointPick);

// Finds the sectors that lines of the chat name. It takes their names when it's made, so make one for many lines
class NamedSectors
{
private:
    std::vector<std::pair<int, std::string>> m_sectors;

public:
    NamedSectors();
    int Find(const ZString& strText) const; // or -1
};

#endif
