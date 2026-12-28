#ifndef _SCANZONES_H_
#define _SCANZONES_H_

constexpr bool c_bFlatFog = true;

struct ScanSwitch
{
    bool zones = false;
};

struct ScanLayers
{
    bool flat = false, skins = false;
};

inline void PressScanZones(ScanSwitch& state, bool enabled = c_bFlatFog)
{
    if (enabled)
        state.zones = !state.zones;
}

inline ScanLayers GetScanLayers(bool command, bool otherSectors, bool old3D, const ScanSwitch& state, bool enabled = c_bFlatFog)
{
    if (!command)
        return {};
    if (enabled)
        return { true, state.zones };
    return { otherSectors && !old3D, otherSectors && old3D };
}

inline const char* GetZonesName(bool enabled = c_bFlatFog)
{
    return enabled ? "Scan zones in F3" : "Radar in 3D in F3";
}

inline bool ZonesLineIsOn(bool old3D, const ScanSwitch& state, bool enabled = c_bFlatFog)
{
    return enabled ? state.zones : old3D;
}

#endif
