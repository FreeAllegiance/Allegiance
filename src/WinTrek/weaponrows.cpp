#include "pch.h"
#include "consoledata.h"
#include "flyingtext.h"
#include <weaponrange.h>
#include <weaponrows.h>

//////////////////////////////////////////////////////////////////////////////
//
// Reads our ship into the rows of the weapons and cargo panel: the same rows
// in the same order as InventoryImage::Rebuild in inventoryimage.cpp. The one
// new row is that of a turret without a gunner.
//
//////////////////////////////////////////////////////////////////////////////

namespace {
    // An equipment mount without a part: the words and pictures of invempty*.mdl
    struct EmptyMount
    {
        WeaponRowIcon   icon;
        const char*     szName;
    };

    EmptyMount GetEmptyMount(EquipmentType et)
    {
        switch (et) {
        case ET_Weapon:         return { WeaponRowIcon::Weapon,    "<small weapon mount>" };
        case ET_Magazine:       return { WeaponRowIcon::Weapon,    "<missile mount>" };
        case ET_ChaffLauncher:  return { WeaponRowIcon::Equipment, "<chaff mount>" };
        case ET_Shield:         return { WeaponRowIcon::Equipment, "<shield mount>" };
        case ET_Cloak:          return { WeaponRowIcon::Equipment, "<cloak mount>" };
        case ET_Afterburner:    return { WeaponRowIcon::Equipment, "<afterburner mount>" };
        case ET_Dispenser:      return { WeaponRowIcon::Equipment, "<mine mount>" };
        default:                return { WeaponRowIcon::Equipment, "<cargo mount>" };
        }
    }

    WeaponRowKind GetKind(IpartIGC* ppart)
    {
        static const struct { const char* szLayout; WeaponRowKind kind; } c_kinds[] = {
            { "invsweapon",   WeaponRowKind::Weapon },
            { "invsmissile",  WeaponRowKind::Missile },
            { "invchaff",     WeaponRowKind::Chaff },
            { "invsmine",     WeaponRowKind::Mine },
            { "invshield",    WeaponRowKind::Shield },
            { "invcloak",     WeaponRowKind::Cloak },
            { "invafterburn", WeaponRowKind::Afterburner },
        };
        const char* szLayout = ppart->GetPartType()->GetInventoryLineMDLName();
        for (const auto& entry : c_kinds) {
            if (_stricmp(szLayout, entry.szLayout) == 0)     // it is a file name, so case doesn't matter
                return entry.kind;
        }
        return WeaponRowKind::Default;
    }

    WeaponRowIcon GetIcon(WeaponRowKind kind)
    {
        switch (kind) {
        case WeaponRowKind::Weapon:     return WeaponRowIcon::Weapon;
        case WeaponRowKind::Missile:    return WeaponRowIcon::Missile;
        default:                        return WeaponRowIcon::Equipment;
        }
    }

    // Lives for one read only, because the wrapper holds on to its part.
    class WeaponRowReader
    {
        IshipIGC*               m_pship;
        const IhullTypeIGC*     m_pht;
        bool                    m_bIsPilot;
        TRef<PartWrapper>       m_ppart;
        std::vector<WeaponRow>  m_rows;

        float GetGunRange(IweaponIGC* pweapon, WeaponRow& row)
        {
            const Mount mount = pweapon->GetMountID();
            IshipIGC* pshipAim = mount < m_pht->GetMaxFixedWeapons() ? m_pship : m_pship->GetGunner(mount);

            // As in GetShot, the ship carries the gun and the gunner aims it.
            IprojectileTypeIGC* ppt = pweapon->GetProjectileType();
            ShotFacts shot;
            shot.speed = ppt->GetSpeed();
            if (pweapon->GetAmmoPerShot())
                shot.speed *= m_pship->GetSide()->GetGlobalAttributeSet().GetAttribute(c_gaSpeedAmmo);
            shot.lifespan = pweapon->GetLifespan();
            shot.bIgnoresShip = ppt->GetAbsoluteF();
            shot.shipForward = pshipAim ? m_pship->GetVelocity() * pshipAim->GetOrientation().GetForward() : 0.0f;    // nobody aims an empty turret

            const float range = GetRangeNow(shot);
            row.bLonger = IsRangeLonger(range, GetRangeStanding(shot));
            return range;
        }

        std::string GetText(WeaponRowKind kind, IpartIGC* ppart, WeaponRow& row)
        {
            switch (kind) {
            case WeaponRowKind::Weapon: {
                const float range = c_bRangeCountsSpeed && ppart->GetMountID() >= 0 && ppart->GetEquipmentType() == ET_Weapon
                    ? GetGunRange(static_cast<IweaponIGC*>(ppart), row) : m_ppart->GetRange();
                return GetWeaponText(range, m_ppart->GetDamage(), m_ppart->GetRate());
            }
            case WeaponRowKind::Missile:
                return GetMissileText(m_ppart->GetCount(), m_ppart->GetRange(), m_ppart->GetDamage());
            case WeaponRowKind::Chaff:
            case WeaponRowKind::Mine:
                return GetCountText(m_ppart->GetCount());
            case WeaponRowKind::Shield:
                return GetShieldText(m_ppart->GetShieldStrength(), m_ppart->GetRechargeTime());
            case WeaponRowKind::Cloak:
                // as ModelData::GetCloaking gives it for our ship
                return GetCloakText(100.0f * (1.0f - m_pship->GetCloaking()), m_ppart->GetCloakTimeLeft());
            case WeaponRowKind::Afterburner:
                return GetAfterburnerText(m_ppart->GetAfterburnerTopSpeed(), m_ppart->GetAfterburnerTimeLeft());
            default:
                return GetPackCountText(m_ppart->GetCount());
            }
        }

        void AddPart(IpartIGC* ppart, const char* szKey)
        {
            const WeaponRowKind kind = GetKind(ppart);
            m_ppart->SetPart(ppart);

            WeaponRow row;
            row.strKey = szKey;
            row.icon = GetIcon(kind);
            row.strName = (const char*)m_ppart->GetPartName();

            if (kind == WeaponRowKind::Weapon) {
                // The pilot never picks a turret's gun, and IsSelected has no answer for it.
                const bool bTurretOfPilot = m_bIsPilot && ppart->GetMountID() >= m_pht->GetMaxFixedWeapons();
                row.bPicked = !bTurretOfPilot && m_ppart->IsSelected() != 0.0f;
                row.bOutOfAmmo = m_ppart->IsOutOfAmmo() != 0.0f;
            }

            switch (GetRowContent(kind, (int)m_ppart->GetReadyState())) {
            case WeaponRowContent::Text:
                row.strText = GetText(kind, ppart, row);
                break;
            case WeaponRowContent::ArmingBar:
                row.bar = WeaponRowBar::Arming;
                row.fBar = GetGaugeFraction(m_ppart->GetArmedFraction());
                break;
            case WeaponRowContent::MountingBar:
                row.bar = WeaponRowBar::Mounting;
                row.fBar = GetGaugeFraction(m_ppart->GetMountedFraction());
                break;
            case WeaponRowContent::Nothing:
                break;
            }
            m_rows.push_back(std::move(row));
        }

        void AddEmptyMount(EquipmentType et, const char* szKey)
        {
            const EmptyMount empty = GetEmptyMount(et);
            WeaponRow row;
            row.strKey = szKey;
            row.icon = empty.icon;
            row.strName = empty.szName;
            row.bDim = true;
            m_rows.push_back(std::move(row));
        }

        // Whether anything aboard fits an empty mount, in cargo or mounted elsewhere, as InventoryImage::ShipHasPartForMount.
        bool HasPartForMount(EquipmentType et, Mount mount)
        {
            for (const PartLinkIGC* ppl = m_pship->GetParts()->first(); ppl; ppl = ppl->next()) {
                if (ppl->data()->GetEquipmentType() == et && m_pht->CanMount(ppl->data()->GetPartType(), mount))
                    return true;
            }
            return false;
        }

        // False if the mount has no row.
        bool AddMount(EquipmentType et, Mount mount, const char* szKey)
        {
            if (m_pht->GetPartMask(et, mount) == 0)
                return false;
            if (IpartIGC* ppart = m_pship->GetMountedPart(et, mount))
                AddPart(ppart, szKey);
            else if (HasPartForMount(et, mount))
                AddEmptyMount(et, szKey);
            else
                return false;
            return true;
        }

        void AddObservers()
        {
            int cObservers = 0;
            for (ShipLinkIGC* psl = m_pship->GetChildShips()->first(); psl; psl = psl->next()) {
                if (psl->data()->GetTurretID() == NA)
                    ++cObservers;
            }
            if (cObservers > 0) {
                WeaponRow row;
                row.strName = GetObserversText(cObservers);
                m_rows.push_back(std::move(row));
            }
        }

        void AddTurret(Mount mount, const char* szKey)
        {
            const bool bHasGunRow = AddMount(ET_Weapon, mount, szKey);

            WeaponRow row;
            row.icon = WeaponRowIcon::Turret;
            if (IshipIGC* pshipGunner = m_pship->GetGunner(mount))
                row.strName = ::GetModelName(pshipGunner);     // as ModelData::GetName
            else {
                row.strKey = bHasGunRow ? "" : szKey;
                row.strName = GetUnmannedText(m_pht->GetHardpointData(mount).locationAbreviation);
                row.bDim = true;
            }
            m_rows.push_back(std::move(row));
        }

        void AddCargo(Mount mount, const char* szKey)
        {
            // as InventoryImage::ShowCargoSlot: a pod has no cargo, and packs of one type share a row
            if ((m_pht->GetCapabilities() & c_habmLifepod) || !trekClient.IsCargoItem(m_pship, mount))
                return;

            if (const short amount = m_pship->GetCash(CashSlotFromMount(mount))) {
                WeaponRow row;
                row.strKey = szKey;
                row.icon = WeaponRowIcon::Cargo;
                row.strName = "Cash";
                row.strText = GetCashText(amount);
                m_rows.push_back(std::move(row));
            }
            else if (IpartIGC* ppart = m_pship->GetMountedPart(NA, mount))
                AddPart(ppart, szKey);
            else
                AddEmptyMount(NA, szKey);
        }

    public:
        WeaponRowReader(IshipIGC* pship, bool bIsPilot) :
            m_pship(pship),
            m_pht(pship->GetHullType()),
            m_bIsPilot(bIsPilot),
            m_ppart(new PartWrapper())
        {
            m_rows.reserve(24);     // this is read in every frame
        }

        ShipRows Read()
        {
            static const char* const c_vszWeaponKeys[c_maxUnmannedWeapons] = { "1", "2", "3", "4" };
            static const char* const c_vszTurretKeys[] = { "Y", "U", "I", "O" };

            const int cFixed = m_pht->GetMaxFixedWeapons();
            const int cWeapons = m_pht->GetMaxWeapons();
            for (int i = 0; i < cFixed; ++i)
                AddMount(ET_Weapon, (Mount)i, m_bIsPilot && i < _countof(c_vszWeaponKeys) ? c_vszWeaponKeys[i] : "");
            AddObservers();
            for (int i = cFixed; i < cWeapons; ++i)
                AddTurret((Mount)i, m_bIsPilot && i - cFixed < _countof(c_vszTurretKeys) ? c_vszTurretKeys[i - cFixed] : "");

            AddMount(ET_Magazine, 0, "5");
            AddMount(ET_ChaffLauncher, 0, "6");
            AddMount(ET_Shield, 0, "7");
            AddMount(ET_Cloak, 0, "8");
            AddMount(ET_Afterburner, 0, "9");
            AddMount(ET_Dispenser, 0, "0");

            ShipRows rows;
            rows.weapons = std::move(m_rows);
            m_rows.clear();

            // the selected slot first, then the others in the order the key goes through them
            const Mount mountLast = MountFromCashSlot(c_cCashOnlyMax - 1);
            const Mount mountSelected = trekClient.GetSelectedCargoMount();
            Mount mountCargo = mountSelected;
            do {
                AddCargo(mountCargo, mountCargo == mountSelected ? "S" : "");
                if (--mountCargo < mountLast)
                    mountCargo = -1;
            } while (mountCargo != mountSelected);

            rows.cargo = std::move(m_rows);
            return rows;
        }
    };
}

ShipRows ReadWeaponRows()
{
    IshipIGC* pshipMe = trekClient.GetShip();
    IshipIGC* pship = pshipMe ? pshipMe->GetSourceShip() : nullptr;
    if (!pship || !pship->GetHullType())
        return {};
    return WeaponRowReader(pship, pshipMe->GetParentShip() == nullptr).Read();
}
