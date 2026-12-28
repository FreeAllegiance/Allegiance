#ifndef HELIUM_LOCALTEAM_H
#define HELIUM_LOCALTEAM_H

#include "../Igc/igc.h"
#include "teamsets.h"
#include "teamedit.h"
#include "doorcolors.h"

using TeamColorReader = int (*)(int);

inline TeamColorReader& LocalTeamReader()
{
    static TeamColorReader reader = nullptr;
    return reader;
}

inline Color LocalTeamColor(IsideIGC* side)
{
    if (!c_bTeamSets || !LocalTeamReader())
        return side->GetColor();
    const int rgb = LocalTeamReader()(side->GetObjectID());
    if (rgb == -1)
        return side->GetColor();
    return Color(((rgb >> 16) & 255) / 255.0f, ((rgb >> 8) & 255) / 255.0f,
        (rgb & 255) / 255.0f, side->GetColor().GetAlpha());
}

#endif
