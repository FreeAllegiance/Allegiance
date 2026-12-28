#ifndef _loadout_h_
#define _loadout_h_

//////////////////////////////////////////////////////////////////////////////
//
// Loadout
//
//////////////////////////////////////////////////////////////////////////////

class Loadout : public Screen {
public:
    virtual void   UpdateHullType(void)      = 0;
    virtual Pane*  GetPane()             = 0;
};

//////////////////////////////////////////////////////////////////////////////
//
// The numbers of ships and parts, with our side's technology counted. The old
// loadout and the new one (loadoutscreen.h) share them.
//
//////////////////////////////////////////////////////////////////////////////

// What fills the bars. The old loadout reads its own from hullinfo.mdl and partinfo.mdl in Artwork, which have the same numbers.
struct LoadoutLimits {
    float maxSpeed = 180.0f;
    float acceleration = 32.0f;
    float turnRate = 60.0f;
    float hitPoints = 6000.0f;
    float energy = 2400.0f;
    float scanRange = 7200.0f;
    float signature = 2.0f;         // of 1 divided by the signature

    float weaponDamage = 50.0f;
    float weaponRate = 15.0f;
    float weaponRange = 2000.0f;
    float weaponSpeed = 1250.0f;
    float missileDamage = 2000.0f;  // maxMagazineHitDamage and maxMagazineAreaDamage together
    float missileRange = 6000.0f;
    float missileLockTime = 2.0f;
    float shieldStrength = 400.0f;
    float shieldRecharge = 10.0f;
    float cloakEnergy = 150.0f;
    float boosterThrust = 1125.0f;
    float boosterDuration = 0.0012f;
    float chaffStrength = 0.9f;
    float probeScanRange = 5000.0f;
    float probeHitPoints = 200.0f;
    float probeLifespan = 3600.0f;
    float mineDamage = 600.0f;
    float mineRadius = 100.0f;
    float mineLifespan = 25.0f;
    float partSignature = 2.0f;
};

// In the units that the loadout shows, except that a signature of 1 shows as 100
struct ShipStatistics {
    float           maxSpeed;
    float           acceleration;
    float           turnRate;       // degrees per second
    float           hitPoints;
    float           energy;
    float           scanRange;
    float           signature;
    float           mass;
    DefenseTypeID   defense;
};

// The mass and signature are those of the whole ship, with its parts
ShipStatistics GetShipStatistics(const IhullTypeIGC* phull, float mass, float signature);

// The mass and signature of a ship with the parts that it comes with at this base
void GetFactoryLoadout(IhullTypeIGC* phull, IstationIGC* pstation, float* pmass, float* psignature);

// One line in the log, the same for both loadouts
void LogShipStatistics(const char* szHull, const ShipStatistics& ship, const ShipStatistics& factory);

struct WeaponNumbers {
    float           damage;         // per second
    float           rate;           // shots per second
    float           range;
    float           speed;
    DamageTypeID    damageClass;
};
WeaponNumbers GetWeaponNumbers(IpartTypeIGC* ppartType);

struct MissileNumbers {
    float           damage;
    float           range;
    float           lockTime;
    float           maxLock;        // from 0 to 1
    DamageTypeID    damageClass;
};
MissileNumbers GetMissileNumbers(IpartTypeIGC* ppartType);

// A dispenser holds either probes or mines
bool HoldsProbes(IpartTypeIGC* ppartType);

struct ProbeNumbers {
    float   scanRange;
    float   visibility;             // from 0 to 1
    float   hitPoints;
    float   lifespan;
};
ProbeNumbers GetProbeNumbers(IpartTypeIGC* ppartType);

struct MineNumbers {
    float   damage;
    float   visibility;             // from 0 to 1
    float   radius;
    float   lifespan;
};
MineNumbers GetMineNumbers(IpartTypeIGC* ppartType);

struct ShieldNumbers {
    float           strength;
    float           recharge;
    DefenseTypeID   defense;
};
ShieldNumbers GetShieldNumbers(IpartTypeIGC* ppartType);

struct CloakNumbers {
    float   cloaking;               // from 0 to 1
    float   duration;               // -1 if this hull can keep it on
    float   longest;                // what fills the bar
};
CloakNumbers GetCloakNumbers(IpartTypeIGC* ppartType, const IhullTypeIGC* phull, float maxEnergy);

struct BoosterNumbers {
    float   maxSpeed;
    float   fastest;                // what fills the bar
    float   duration;
};
BoosterNumbers GetBoosterNumbers(IpartTypeIGC* ppartType, const IhullTypeIGC* phull, float maxThrust);

float GetChaffStrength(IpartTypeIGC* ppartType);    // from 0 to 1
float GetPartSignature(IpartTypeIGC* ppartType);    // the same

//////////////////////////////////////////////////////////////////////////////
//
// The rules for choosing and buying a ship, for both loadouts
//
//////////////////////////////////////////////////////////////////////////////

// What we are short for a ship that costs this much with its parts, or 0. Our own ship is traded in. Everything that says
// what we are short has to ask this, so that the list, the buttons and what we ask the team for always agree.
Money GetShortfall(Money cost, Money money, Money shipValue);
Money GetShortfall(Money cost); // with our own money and ship

// Whether anyone else on our side has that much
bool CanTeamCover(Money shortfall);

// Asks the teammate with the most money for it
void AskTeamForMoney(Money shortfall, IhullTypeIGC* phull);

// Whether the base has this hull or part to choose. An older version goes away when there is a newer one.
bool IsSoldAt(IstationIGC* pstation, IbuyableIGC* pbuyable);

// Whether the hull has any mount for the part. Every hull can carry every part in its cargo.
bool CanMountAnywhere(const IhullTypeIGC* phull, IpartTypeIGC* ppartType);

// Replaces what the mount of a ship that is being put together holds. NULL leaves it empty. Cargo has NA and a mount below 0.
void MountPart(IshipIGC* pship, EquipmentType et, Mount mount, IpartTypeIGC* ppartType);

// A line in the list of ships
struct ShipOffer {
    IhullTypeIGC*   phull;
    ZString         strUnlock;      // what it takes to get it, such as "Research Stealth Fighter". Empty if we can have it now
};

// What the base sells and the current hull, in the order of the core. With bLocked also what our side could have later.
std::vector<ShipOffer> GetShipOffers(IstationIGC* pstation, IhullTypeIGC* phullCurrent, bool bLocked);

// What picking this hull gives us: the parts that it last had, or the default ones. Its value is the price. Terminate and release it before
// anything else makes a temporary ship, as they all have the same number.
IshipIGC* CreateShipToBuy(IstationIGC* pstation, IhullTypeIGC* phull);

//////////////////////////////////////////////////////////////////////////////
//
// Constructor
//
//////////////////////////////////////////////////////////////////////////////

TRef<Loadout> CreateLoadout(Modeler* pmodeler, Number* ptime);

#endif
