#ifndef _largemap_h_
#define _largemap_h_

#include "sectormappanel.h"
#include "windowframe.h"

//////////////////////////////////////////////////////////////////////////////
//
// The large map: every sector that the team has seen, to look at only. The
// small button in the corner of the new maps opens it, in the hangar, in
// flight and in the command view (F3), and the one in its own corner closes
// it. Its layout is Artwork/flying/large_map.lua, and flyingpanels.cpp shows it.
//
// It is one of the panes that put each other away (ofLargeMap in
// c_omBanishablePanes). So Escape, the mouse key and going to another screen
// close it too, and the mouse has its pointer in flight while it is open.
//
// It reads the game with the SectorMapReader of the small maps, so it shows
// nothing that they hide.
//
//////////////////////////////////////////////////////////////////////////////

class LargeMap : public IObject {
private:
    SectorMapReader         m_reader;
    SectorMapInfo           m_info;
    TRef<SectorMapPanel>    m_ppanel;
    TRef<SimpleModifiableValue<bool>> m_pbCanOpen;  // the button that opens the F3 map of the sector that was clicked
    TRef<WindowFrame>       m_pframe;
    TRef<SimpleModifiableValue<ZString>> m_pstrCounts;
    bool                    m_bOpenAsked = false;

public:
    LargeMap();

    // Adds what large_map.lua needs to the values of its panel
    void AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map);

    // Once per frame: opens or closes it if its button was clicked, and reads the game while it is open.
    void Read();

    // After the panels of the frame are drawn, because it can change the screen: opens that sector if its button was clicked
    void Finish();

    // The sector that was clicked, which stays marked, or -1
    int GetPicked() const { return m_reader.GetPicked(); }
};

// There is a screen that can show it now
bool CanOpenLargeMap();
bool IsLargeMapOpen();

// Its button was clicked. It waits for the next frame, because the panels change with it.
void AskToggleLargeMap();

// Its script doesn't work, so its buttons go away for this game.
void SetLargeMapFailed();

#endif
