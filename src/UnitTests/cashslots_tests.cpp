// Cash-only slots: every ship has 3, a lifepod none (GetCashOnlySlots, src/Igc/shipIGC.cpp), and cash
// fills them first, then free normal cargo slots (CshipIGC::FindCashSlot). The design: "Every ship gets 3 cash-only slots on top of
// its 5 normal ones." This file is compiled as the Igc project compiles Igc, as it uses the ship class itself.
//
// Real hulls come from the rules (core) files and their models, which this program doesn't have. So the hulls here are stand-ins
// with the numbers that used to set the classes apart (armor, speed, scanner range, turrets, cloak, abilities): one of each class
// that used to get 2, 3 or 5.
#include "shipIGC.h"
#include "doctest/doctest.h"

#include <string>
#include <vector>

namespace
{

// The smallest IhullTypeIGC: what GetCashOnlySlots could look at, and harmless values for the rest
class TestHull : public IhullTypeIGC
{
public:
  const char*        m_szName = "";
  HullAbilityBitMask m_habm = 0;
  DefenseTypeID      m_armor = 1;
  float              m_speed = 100.0f;
  float              m_scanner = 1000.0f;
  Mount              m_maxWeapons = 2;
  Mount              m_maxFixedWeapons = 2;
  PartMask           m_pmCloak = 0;

  // IbaseIGC, ItypeIGC
  HRESULT     Initialize(ImissionIGC*, Time, const void*, int) override  { return S_OK; }
  void        Terminate(void) override                                  {}
  ObjectType  GetObjectType(void) const override                        { return OT_hullType; }
  const void* GetData(void) const override                              { return NULL; }

  // IbuyableIGC
  const char*            GetName(void) const override         { return m_szName; }
  const char*            GetIconName(void) const override     { return ""; }
  const char*            GetDescription(void) const override  { return ""; }
  const char*            GetModelName(void) const override    { return ""; }
  const TechTreeBitMask& GetRequiredTechs(void) const override { return m_ttbm; }
  const TechTreeBitMask& GetEffectTechs(void) const override  { return m_ttbm; }
  Money                  GetPrice(void) const override        { return 0; }
  DWORD                  GetTimeToBuild(void) const override  { return 0; }
  BuyableGroupID         GetGroupID(void) const override      { return 0; }

  // IhullTypeIGC
  float                GetLength(void) const override              { return 10.0f; }
  float                GetMaxSpeed(void) const override            { return m_speed; }
  float                GetMaxTurnRate(Axis) const override         { return 1.0f; }
  float                GetTurnTorque(Axis) const override          { return 1.0f; }
  float                GetThrust(void) const override              { return 1.0f; }
  float                GetSideMultiplier(void) const override      { return 1.0f; }
  float                GetBackMultiplier(void) const override      { return 1.0f; }
  float                GetScannerRange(void) const override        { return m_scanner; }
  float                GetMaxEnergy(void) const override           { return 0.0f; }
  float                GetRechargeRate(void) const override        { return 0.0f; }
  HitPoints            GetHitPoints(void) const override           { return 100.0f; }
  DefenseTypeID        GetDefenseType(void) const override         { return m_armor; }
  PartMask             GetPartMask(EquipmentType et, Mount) const override { return et == ET_Cloak ? m_pmCloak : 0; }
  short                GetCapacity(EquipmentType) const override   { return 0; }
  Mount                GetMaxWeapons(void) const override          { return m_maxWeapons; }
  Mount                GetMaxFixedWeapons(void) const override     { return m_maxFixedWeapons; }
  const HardpointData& GetHardpointData(Mount) const override      { return m_hardpoint; }
  bool                 CanMount(IpartTypeIGC*, Mount) const override { return false; }
  const char*          GetTextureName(void) const override         { return ""; }
  const Vector&        GetCockpit(void) const override             { return m_vector; }
  const Vector&        GetChaffPosition(void) const override       { return m_vector; }
  float                GetMass(void) const override                { return 10.0f; }
  float                GetSignature(void) const override           { return 1.0f; }
  HullAbilityBitMask   GetCapabilities(void) const override        { return m_habm; }
  bool                 HasCapability(HullAbilityBitMask habm) const override { return (m_habm & habm) != 0; }
  const Vector&        GetWeaponPosition(Mount) const override     { return m_vector; }
  const Orientation&   GetWeaponOrientation(Mount) const override  { return m_orientation; }
  float                GetScale() const override                   { return 1.0f; }
  short                GetMaxAmmo(void) const override             { return 0; }
  float                GetMaxFuel(void) const override             { return 0.0f; }
  float                GetECM(void) const override                 { return 0.0f; }
  float                GetRipcordSpeed(void) const override        { return 0.0f; }
  float                GetRipcordCost(void) const override         { return 0.0f; }
  IhullTypeIGC*        GetSuccessorHullType(void) const override   { return NULL; }
  SoundID              GetInteriorSound(void) const override       { return NA; }
  SoundID              GetExteriorSound(void) const override       { return NA; }
  SoundID              GetMainThrusterInteriorSound(void) const override { return NA; }
  SoundID              GetMainThrusterExteriorSound(void) const override { return NA; }
  SoundID              GetManuveringThrusterInteriorSound(void) const override { return NA; }
  SoundID              GetManuveringThrusterExteriorSound(void) const override { return NA; }
  const PartTypeListIGC* GetPreferredPartTypes(void) const override { return &m_parts; }
  IObject*             GetIcon(void) const override                { return NULL; }
  int                  GetLaunchSlots(void) const override         { return 0; }
  const Vector&        GetLaunchPosition(int) const override       { return m_vector; }
  const Vector&        GetLaunchDirection(int) const override      { return m_vector; }
  int                  GetLandSlots(void) const override           { return 0; }
  int                  GetLandPlanes(int) const override           { return 0; }
  const Vector&        GetLandPosition(int, int) const override    { return m_vector; }
  const Vector&        GetLandDirection(int, int) const override   { return m_vector; }

private:
  TechTreeBitMask m_ttbm;
  HardpointData   m_hardpoint = {};
  Vector          m_vector = Vector(0.0f, 0.0f, 0.0f);
  Orientation     m_orientation;
  PartTypeListIGC m_parts;
};

const DefenseTypeID c_armorLight = 1;
const DefenseTypeID c_armorMedium = 2;
const DefenseTypeID c_armorHeavy = 4;

// One hull of each class that used to get a different number
TRef<TestHull> Hull(const char* szName)
{
  TRef<TestHull> pht = new TestHull();
  pht->m_szName = szName;
  pht->m_habm = c_habmFighter;
  const std::string name(szName);
  if (name == "scout")                // used to get 2
    pht->m_scanner = 2200.0f;
  else if (name == "interceptor")     // 2
  {
    pht->m_armor = c_armorMedium;
    pht->m_speed = 110.0f;
  }
  else if (name == "stealth fighter") // 2
  {
    pht->m_pmCloak = 1;
    pht->m_habm |= c_habmLeadIndicator;
  }
  else if (name == "fighter")         // 3
    ;
  else if (name == "heavy fighter")   // 3
  {
    pht->m_armor = c_armorMedium;
    pht->m_speed = 130.0f;
  }
  else if (name == "bomber")          // 5
  {
    pht->m_armor = c_armorMedium;
    pht->m_habm |= c_habmThreatToStation;
  }
  else if (name == "gunship")         // 5
  {
    pht->m_armor = c_armorMedium;
    pht->m_maxWeapons = 4;
  }
  else if (name == "troop transport") // 5
    pht->m_habm |= c_habmBoard;
  else if (name == "capital ship")    // 5
  {
    pht->m_habm = 0;
    pht->m_armor = c_armorHeavy;
  }
  else if (name == "lifepod")
    pht->m_habm = c_habmLifepod;
  return pht;
}

// A ship with this hull. FindCashSlot asks GetBaseHullType, which a real ship only gets with a mission and its models.
class TestShip : public CshipIGC
{
public:
  IhullTypeIGC* m_pht = NULL;
  IhullTypeIGC* GetBaseHullType(void) const override { return m_pht; }
};

const char* const c_rgszShips[] = { "scout", "interceptor", "stealth fighter", "fighter", "heavy fighter", "bomber", "gunship",
                                    "troop transport", "capital ship" };

}

TEST_SUITE("Cash slots")
{
  TEST_CASE("every ship has 3 cash-only slots, whatever its class")
  {
    for (const char* sz : c_rgszShips)
    {
      CAPTURE(sz);
      TRef<TestHull> pht = Hull(sz);
      CHECK(GetCashOnlySlots(pht) == 3);
    }
  }

  TEST_CASE("a lifepod has none, and so does a ship without a hull")
  {
    TRef<TestHull> pht = Hull("lifepod");
    CHECK(GetCashOnlySlots(pht) == 0);
    pht->m_habm |= c_habmFighter | c_habmBoard;   // whatever else it can do
    CHECK(GetCashOnlySlots(pht) == 0);
    CHECK(GetCashOnlySlots(NULL) == 0);
  }

  TEST_CASE("cash fills the 3 cash-only slots first, then the free normal slots")
  {
    for (const char* sz : c_rgszShips)
    {
      CAPTURE(sz);
      TRef<TestHull> pht = Hull(sz);
      TRef<TestShip> pship = new TestShip();
      pship->m_pht = pht;

      std::vector<int> slots;
      for (int slot = pship->FindCashSlot(); slot != NA; slot = pship->FindCashSlot())
      {
        slots.push_back(slot);
        pship->SetCash(slot, 10, c_csMiner);
      }
      // cash-only slots 0 to 2, never 3 and 4, then each of the normal ones
      std::vector<int> want = { 0, 1, 2 };
      for (int slot = c_cCashOnlyMax; slot < c_cCashSlots; slot++)
        want.push_back(slot);
      CHECK(slots == want);
      CHECK(pship->GetCashAboard() == 10 * (3 + c_maxCargo));
    }
  }

  TEST_CASE("a slot that is emptied is used again, a cash-only one before a normal one")
  {
    TRef<TestHull> pht = Hull("fighter");
    TRef<TestShip> pship = new TestShip();
    pship->m_pht = pht;
    for (int slot = pship->FindCashSlot(); slot != NA; slot = pship->FindCashSlot())
      pship->SetCash(slot, 10);
    pship->SetCash(c_cCashOnlyMax + 1, 0);
    CHECK(pship->FindCashSlot() == c_cCashOnlyMax + 1);
    pship->SetCash(1, 0);
    CHECK(pship->FindCashSlot() == 1);
  }

  TEST_CASE("a lifepod's cash goes only into free normal slots")
  {
    TRef<TestHull> pht = Hull("lifepod");
    TRef<TestShip> pship = new TestShip();
    pship->m_pht = pht;
    CHECK(pship->FindCashSlot() == c_cCashOnlyMax);
  }
}
