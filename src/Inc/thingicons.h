#ifndef _THINGICONS_H_
#define _THINGICONS_H_

#include "lineart.h"
#include <cctype>
#include <string>

constexpr bool c_bSharpThingIcons = true;

enum class ThingIcon { None, Rock, Helium, Uranium, Silicon, Carbon, Aleph, Probe, Pickup, Pulse, Mine, Missile, Tech, Power, Artifact, Cash, Flag, Point };

inline ThingIcon GetThingIcon(const std::string& name, bool on = c_bSharpThingIcons)
{
    if (!on)
        return ThingIcon::None;

    static const struct { const char* name; ThingIcon icon; } names[] = {
        { "meteoricon", ThingIcon::Rock }, { "heliumrock", ThingIcon::Helium }, { "hotrock", ThingIcon::Uranium },
        { "copperrock", ThingIcon::Silicon }, { "carbonrock", ThingIcon::Carbon }, { "aleph", ThingIcon::Aleph },
        { "probe", ThingIcon::Probe }, { "pickupprobe", ThingIcon::Pickup }, { "pulseprobe", ThingIcon::Pulse },
        { "minefield", ThingIcon::Mine }, { "missle", ThingIcon::Missile }, { "icontech", ThingIcon::Tech },
        { "iconpu", ThingIcon::Power }, { "articon", ThingIcon::Artifact }, { "cashicon", ThingIcon::Cash },
        { "flag", ThingIcon::Flag }, { "buoyicon", ThingIcon::Point }
    };
    std::string lower = name;
    for (char& ch : lower)
        ch = char(std::tolower((unsigned char)ch));
    for (const auto& entry : names)
        if (lower == entry.name)
            return entry.icon;
    return ThingIcon::None;
}

inline LineArt GetThingArt(ThingIcon icon)
{
    switch (icon)
    {
        case ThingIcon::Rock:
        case ThingIcon::Helium:
        case ThingIcon::Uranium:
        case ThingIcon::Silicon:
        case ThingIcon::Carbon:
            return { {
                LineArt::Solid({ { 2.0f, 10.0f }, { 3.0f, 7.0f }, { 6.0f, 5.0f }, { 10.0f, 5.0f }, { 12.0f, 6.0f },
                                 { 15.0f, 6.5f }, { 17.0f, 8.0f }, { 20.0f, 9.5f }, { 22.0f, 12.0f }, { 21.0f, 15.0f },
                                 { 18.0f, 18.0f }, { 14.0f, 18.5f }, { 11.0f, 19.0f }, { 8.0f, 17.0f }, { 6.0f, 16.5f },
                                 { 3.0f, 14.5f } }),
                LineArt::Solid({ { 2.0f, 10.0f }, { 3.0f, 7.0f }, { 6.0f, 5.0f }, { 10.0f, 5.0f }, { 12.0f, 6.0f },
                                 { 15.0f, 6.5f }, { 13.0f, 8.5f }, { 8.0f, 10.0f }, { 4.0f, 12.0f } }),
                LineArt::Solid({ { 6.0f, 16.5f }, { 11.0f, 15.5f }, { 16.0f, 14.0f }, { 20.0f, 12.0f }, { 22.0f, 12.0f },
                                 { 21.0f, 15.0f }, { 18.0f, 18.0f }, { 14.0f, 18.5f }, { 11.0f, 19.0f }, { 8.0f, 17.0f } })
            } };
        case ThingIcon::Aleph:
            return { {
                LineArt::Line({ { 2.0f, 11.0f }, { 3.0f, 8.0f }, { 5.0f, 6.0f }, { 8.0f, 5.0f }, { 11.0f, 5.0f },
                                { 15.0f, 6.0f }, { 17.0f, 8.0f }, { 17.0f, 11.0f }, { 15.0f, 14.0f } }),
                LineArt::Solid({ { 3.0f, 8.0f }, { 5.0f, 6.0f }, { 8.0f, 5.0f }, { 11.0f, 5.0f }, { 10.0f, 6.5f },
                                 { 6.0f, 7.5f }, { 3.0f, 10.0f } }),
                LineArt::Solid({ { 11.0f, 5.0f }, { 15.0f, 6.0f }, { 17.0f, 8.0f }, { 17.0f, 11.0f }, { 15.0f, 14.0f },
                                 { 12.0f, 13.0f }, { 13.0f, 9.0f } }),
                LineArt::Line({ { 22.0f, 13.0f }, { 21.0f, 16.0f }, { 19.0f, 18.0f }, { 16.0f, 19.0f }, { 13.0f, 19.0f },
                                { 9.0f, 18.0f }, { 7.0f, 16.0f }, { 7.0f, 13.0f }, { 9.0f, 10.0f } }),
                LineArt::Solid({ { 21.0f, 16.0f }, { 19.0f, 18.0f }, { 16.0f, 19.0f }, { 13.0f, 19.0f }, { 14.0f, 17.5f },
                                 { 18.0f, 16.5f }, { 21.0f, 14.0f } }),
                LineArt::Solid({ { 13.0f, 19.0f }, { 9.0f, 18.0f }, { 7.0f, 16.0f }, { 7.0f, 13.0f }, { 9.0f, 10.0f },
                                 { 12.0f, 11.0f }, { 11.0f, 15.0f } })
            }, { LineArt::Circle(12.0f, 12.0f, 2.8f, true) } };
        case ThingIcon::Probe:
        case ThingIcon::Pickup:
        case ThingIcon::Pulse:
        {
            const float x = icon == ThingIcon::Probe ? 9.0f : 5.0f;
            LineArt art{ {
                LineArt::Line({ { x, 2.0f }, { x + 3, 5.0f }, { x + 4, 9.0f }, { x + 4, 15.0f }, { x + 3, 19.0f }, { x, 22.0f } }),
                LineArt::Solid({ { x + 1, 3.0f }, { x + 3, 5.0f }, { x + 4, 9.0f }, { x + 4, 15.0f }, { x + 3, 19.0f },
                                 { x + 1, 21.0f } }),
                LineArt::Line({ { 2.0f, 12.0f }, { x + 4, 12.0f } }),
                LineArt::Line({ { x + 7, 12.0f }, { x + 8, 12.0f }, { x + 8, 19.0f } }),
                LineArt::Solid({ { x + 6.8f, 19.0f }, { x + 9.2f, 19.0f }, { x + 9.2f, 22.0f }, { x + 6.8f, 22.0f } })
            } };
            if (icon == ThingIcon::Pickup)
            {
                art.strokes.push_back(LineArt::Solid({ { 12.0f, 5.0f }, { 22.0f, 5.0f }, { 22.0f, 7.5f }, { 12.0f, 7.5f } }));
                art.strokes.push_back(LineArt::Solid({ { 15.75f, 2.0f }, { 18.25f, 2.0f }, { 18.25f, 10.5f }, { 15.75f, 10.5f } }));
            }
            if (icon == ThingIcon::Pulse)
                art.rings = { LineArt::Circle(17.5f, 6.5f, 4.5f), LineArt::Circle(17.5f, 6.5f, 3.5f) };
            return art;
        }
        case ThingIcon::Mine:
            return { {
                LineArt::Closed({ { 2.0f, 2.0f }, { 22.0f, 2.0f }, { 22.0f, 22.0f }, { 2.0f, 22.0f } })
            }, {
                LineArt::Circle(12.0f, 7.0f, 2.8f, true), LineArt::Circle(12.0f, 17.0f, 2.8f, true),
                LineArt::Circle(7.0f, 12.0f, 2.8f, true), LineArt::Circle(17.0f, 12.0f, 2.8f, true)
            } };
        case ThingIcon::Missile:
            return { {
                LineArt::Solid({ { 2.0f, 9.0f }, { 6.0f, 12.0f }, { 2.0f, 15.0f } }),
                LineArt::Solid({ { 4.0f, 10.8f }, { 16.0f, 10.8f }, { 16.0f, 13.2f }, { 4.0f, 13.2f } }),
                LineArt::Solid({ { 15.0f, 10.8f }, { 17.0f, 10.0f }, { 22.0f, 12.0f }, { 17.0f, 14.0f }, { 15.0f, 13.2f } })
            } };
        case ThingIcon::Tech:
            return { {
                LineArt::Solid({ { 3.0f, 3.0f }, { 21.0f, 3.0f }, { 21.0f, 7.0f }, { 3.0f, 7.0f } }),
                LineArt::Solid({ { 9.5f, 7.0f }, { 14.5f, 7.0f }, { 14.5f, 21.0f }, { 9.5f, 21.0f } })
            } };
        case ThingIcon::Power:
            return { {
                LineArt::Solid({ { 2.0f, 22.0f }, { 9.0f, 7.0f }, { 13.0f, 11.0f }, { 11.0f, 13.0f } }),
                LineArt::Solid({ { 22.0f, 2.0f }, { 15.0f, 17.0f }, { 11.0f, 13.0f }, { 13.0f, 11.0f } })
            } };
        case ThingIcon::Artifact:
            return { {
                LineArt::Solid({ { 12.0f, 2.0f }, { 14.0f, 8.0f }, { 20.0f, 4.0f }, { 16.0f, 10.0f },
                                 { 22.0f, 12.0f }, { 16.0f, 14.0f }, { 20.0f, 20.0f }, { 14.0f, 16.0f },
                                 { 12.0f, 22.0f }, { 10.0f, 16.0f }, { 4.0f, 20.0f }, { 8.0f, 14.0f },
                                 { 2.0f, 12.0f }, { 8.0f, 10.0f }, { 4.0f, 4.0f }, { 10.0f, 8.0f } })
            } };
        case ThingIcon::Cash:
            return { {
                LineArt::Solid({ { 11.0f, 2.0f }, { 13.0f, 2.0f }, { 13.0f, 5.0f }, { 11.0f, 5.0f } }),
                LineArt::Solid({ { 11.0f, 19.0f }, { 13.0f, 19.0f }, { 13.0f, 22.0f }, { 11.0f, 22.0f } }),
                LineArt::Solid({ { 7.0f, 8.0f }, { 10.0f, 5.0f }, { 15.0f, 5.0f }, { 14.0f, 7.5f }, { 11.0f, 7.5f }, { 9.0f, 9.0f } }),
                LineArt::Solid({ { 14.0f, 5.0f }, { 15.0f, 5.0f }, { 17.0f, 8.0f }, { 14.0f, 7.5f } }),
                LineArt::Solid({ { 7.0f, 8.0f }, { 9.0f, 8.0f }, { 10.0f, 10.0f }, { 9.0f, 12.0f }, { 6.0f, 10.0f } }),
                LineArt::Solid({ { 9.0f, 10.0f }, { 15.0f, 11.5f }, { 15.0f, 14.0f }, { 9.0f, 12.5f } }),
                LineArt::Solid({ { 15.0f, 12.0f }, { 18.0f, 14.0f }, { 17.0f, 16.0f }, { 15.0f, 16.0f }, { 14.0f, 14.0f } }),
                LineArt::Solid({ { 17.0f, 16.0f }, { 14.0f, 19.0f }, { 9.0f, 19.0f }, { 10.0f, 16.5f }, { 13.0f, 16.5f },
                                 { 15.0f, 15.0f } }),
                LineArt::Solid({ { 10.0f, 19.0f }, { 9.0f, 19.0f }, { 7.0f, 16.0f }, { 10.0f, 16.5f } })
            } };
        case ThingIcon::Flag:
            return { {
                LineArt::Solid({ { 18.5f, 2.0f }, { 20.0f, 2.0f }, { 20.0f, 22.0f }, { 18.5f, 22.0f } }),
                LineArt::Solid({ { 20.0f, 2.0f }, { 14.0f, 3.5f }, { 9.0f, 2.0f }, { 4.0f, 3.5f }, { 4.0f, 12.0f },
                                 { 9.0f, 10.5f }, { 14.0f, 12.0f }, { 20.0f, 10.5f } })
            } };
        case ThingIcon::Point:
            return { {
                LineArt::Line({ { 2.0f, 12.0f }, { 22.0f, 12.0f } }),
                LineArt::Line({ { 12.0f, 2.0f }, { 12.0f, 22.0f } })
            }, { LineArt::Circle(12.0f, 12.0f, 9.0f) } };
        default:
            return {};
    }
}

inline ShapeColor GetThingColor(ThingIcon icon, const ShapeColor& tint)
{
    int rgb;
    switch (icon)
    {
        case ThingIcon::Rock:    rgb = 0xA49183; break;
        case ThingIcon::Helium:  rgb = 0xFFFFFF; break;
        case ThingIcon::Uranium: rgb = 0xF6AE7B; break;
        case ThingIcon::Silicon: rgb = 0x62AA7B; break;
        case ThingIcon::Carbon:  rgb = 0xB4A5CD; break;
        case ThingIcon::Tech:    rgb = 0x83BAF6; break;
        case ThingIcon::Power:   rgb = 0xB4DAFF; break;
        case ThingIcon::Cash:    rgb = 0x20A1FF; break;
        case ThingIcon::Point:   rgb = 0x29C600; break;
        default: return tint;
    }
    return { (rgb >> 16) / 255.0f, ((rgb >> 8) & 255) / 255.0f, (rgb & 255) / 255.0f, tint.alpha };
}

inline void DrawThingArt(AimShape& shape, ThingIcon icon, float unit, float width, float edgeWidth,
                         const ShapeColor& ink, const ShapeColor& edge)
{
    const LineArt art = GetThingArt(icon);
    if (icon >= ThingIcon::Rock && icon <= ThingIcon::Carbon)
    {
        // Only the outside of the rock has a rim. The other two areas are light and shadow.
        const auto shade = [&](float scale) {
            return ShapeColor{ ink.red * scale, ink.green * scale, ink.blue * scale, ink.alpha };
        };
        const LineArt rock{ { art.strokes[0] } };
        rock.AddLines(shape, unit, edgeWidth, edge);
        rock.AddInsides(shape, unit, shade(0.9f));
        rock.AddLines(shape, unit, width, shade(0.9f));
        LineArt{ { art.strokes[1] } }.AddInsides(shape, unit, ink);
        LineArt{ { art.strokes[2] } }.AddInsides(shape, unit, shade(0.76f));
        return;
    }

    ShapeColor inside = ink;
    if (icon == ThingIcon::Artifact)
        inside.alpha *= 0.4f;
    art.AddLines(shape, unit, edgeWidth, edge);
    art.AddInsides(shape, unit, inside);
    art.AddLines(shape, unit, width, ink);
}

enum class ThingSource { Original, Current, Drawing };

inline ThingSource GetThingSource(bool modern, bool inGroup, ThingIcon icon, bool on = c_bSharpThingIcons)
{
    if (!on || !inGroup)
        return modern ? ThingSource::Current : ThingSource::Original;
    return icon == ThingIcon::None ? ThingSource::Original : ThingSource::Drawing;
}

#endif
