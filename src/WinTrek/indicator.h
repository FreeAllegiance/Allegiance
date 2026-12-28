#ifndef _IndicatorImage_h_
#define _IndicatorImage_h_

#include "waitingroomtext.h"

//////////////////////////////////////////////////////////////////////////////
//
// Indicator Images
//
//////////////////////////////////////////////////////////////////////////////

TRef<Image> CreateIndicatorImage(Modeler* pmodeler, Viewport* pviewport, Number* ptime);

// Where the third person aim mark goes: where a shot fired now will be, as seen from the ship, once it has gone as far as
// the target's middle, or as far as it can without a target or with one out of range. Also how long the shot takes to get
// there. False if we have no gun. The target has to be in our sector.
bool GetAimMark(ImodelIGC* pmodelTarget, Vector* pposition, float* pseconds);

// Whether the ship, or a base or a ship that relays it, tells where to aim at the target. The target has to be in the ship's sector.
bool HasLeadIndicator(IshipIGC* pship, ImodelIGC* ptarget);

// "Waiting room: 3 players", and "The match starts in 20 seconds" or whether we and the others are ready. Empty unless we are in a
// waiting room, or it counts down or asks who is ready.
ZString GetWaitingRoomText();
ZString GetMatchCountdownText();
ZString GetTeamPickText(bool* pbWaiting);   // which team of the match we get, or who has to accept us first; empty if we picked none

// Those two at the top of the screen, and what to press. Empty unless we are in a waiting room. Also not over the ship list,
// nor over the new hangar, which shows them itself.
std::vector<WaitingRoomLine> GetWaitingRoomLines();

// Those lines as every style but Modern draws them, and Modern too where its own panel (flyingpanels.cpp) doesn't show: only while
// pboolShowOld is true, and from ptop down. The other one is how high they are; 0 without any.
TRef<Image> CreateWaitingRoomImage(Viewport* pviewport, Number* ptime, Boolean* pboolShowOld, Number* ptop);
float GetOldWaitingRoomHeight(const std::vector<WaitingRoomLine>& lines);

//////////////////////////////////////////////////////////////////////////////
//
// Training Overlay
//
//////////////////////////////////////////////////////////////////////////////
enum TrainingOverlay
{
    NoTrainingOverlay,
    SpeedTrainingOverlay,
    MotionIndicatorTrainingOverlay,
    ReticuleTrainingOverlay,
    ThrottleTrainingOverlay,
    FuelTrainingOverlay,
    EnergyTrainingOverlay,
    AmmoTrainingOverlay,
    HullTrainingOverlay,
    ShieldTrainingOverlay,
    ChatTrainingOverlay,
    SectorTrainingOverlay,
    InventoryTrainingOverlay,
    TargetTrainingOverlay,
    CommandTrainingOverlay,
    EyeballTrainingOverlay,
    KillBonusTrainingOverlay,
    RollTrainingOverlay,
    BoosterTrainingOverlay,
    TargetCenterTrainingOverlay,
    FireGunsTrainingOverlay,
    TargetEnemyTrainingOverlay,
    MissileTrainingOverlay,
    CloakTrainingOverlay
};
void        SetTrainingOverlay(TrainingOverlay overlay);
inline
void        ClearTrainingOverlay(void) { SetTrainingOverlay(NoTrainingOverlay); }

#endif
