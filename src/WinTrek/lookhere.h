#ifndef _lookhere_h_
#define _lookhere_h_

//////////////////////////////////////////////////////////////////////////////
//
// "Look here" (job 11c): the marks that our team put into the sector on the
// screen, in flight, in F3 and in the live base. How they look is in
// src/Inc/lookheremark.h. The maps have them too, on the sector
// (sectormappanel.h).
//
//////////////////////////////////////////////////////////////////////////////

// Without fnCluster it is the sector of the large picture (GetSceneCluster). The small one (secondview.h) can show another
TRef<Image> CreateLookHereImage(Viewport* pviewport, const std::function<IclusterIGC*()>& fnCluster = nullptr);

// For the maps of the sectors, in the order of Artwork/menubase/look_here.lua
enum class LookHereKind {
    None,
    Player,
    Commander,  // also when there are others in that sector
};
LookHereKind GetLookHereKind(IclusterIGC* pcluster);

// The key: shows our team the spot under the mouse. bOnMap: the command view is open, or the live base, and the mouse is there to point.
// If it can't, a line says why.
void AskLookHere(bool bOnMap);

// A line about a new mark, with a sound. It names the sector if that isn't the one on the screen.
void TellLookHere(const LookHereMark& mark);

#endif
