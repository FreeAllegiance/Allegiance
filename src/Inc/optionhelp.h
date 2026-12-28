#ifndef _OPTIONHELP_H_
#define _OPTIONHELP_H_

// What each setting of the Escape menu does: one short line under its name.
//
// A new setting needs one line in c_optionHelp: its name as the menu shows it, and what it does. Keep it to c_cOptionHelpMax
// letters, or its end is cut off. A setting that isn't in the list shows the text it was made with (the third argument of
// MakeMenuChoice and the others), which is right for a line that changes while the game runs.

#include "gameoption.h"

struct OptionHelp
{
    const char* szName;
    const char* szHelp;
};

// Of the letters that fit in a row in 1080p. The row is as wide in every resolution, compared with its letters.
const int c_cOptionHelpMax = 62;

static const OptionHelp c_optionHelp[] =
{
    // Waiting room
    { "I'm ready",                          "Everyone sees that you are ready. The Y key does it too" },
    { "Start the match",                    "The match starts for everyone who is ready" },
    { "Back to the waiting room",           "Closes the game setup" },
    { "Game setup",                         "Shows the map, the teams and the rules of the next match" },
    { "I'll command",                       "Offers to lead a team in the next match" },
    { "I won't command",                    "Says that you don't want to lead a team" },
    { "Pick another ship",                  "Takes you back to the hangar" },

    // Controls. The others there have their text in WinTrek.cpp
    { "Force feedback strength",            "How hard the joystick pushes back and shakes" },

    // Sound
    { "Sound effects",                      "How loud guns, engines, explosions and buttons are" },
    { "Voices",                             "How loud spoken messages and voice commands are" },
    { "Test sound",                         "Plays a hit on your shield and a voice, as loud as you set it" },
    { "Sound quality",                      "High sounds clearest, and plays the most sounds at once" },
    { "Use the sound card's own mixing",    "The sound card mixes the sounds. Rarely better on a newer PC" },
    { "Sound system",                       "The new or the old way to play sound, from the next start on" },

    // Graphics
    { "HUD style",                          "The whole flying screen: Modern, or one of six older looks" },
    { "Reticle",                            "The aiming mark and round bars of the Modern flying screen" },
    { "Round bars and reticle",             "The aiming mark and round bars of the Modern flying screen" },
    { "HUD map",                            "An older one goes bottom left, and then the chat is at the top" },
    { "HUD weapons and cargo",              "The list at the bottom right: weapons, parts and cargo" },
    { "HUD target",                         "What you aim at. In the command view it stays Modern" },
    { "HUD messages",                       "Big news and votes at the top, and the tips at the bottom" },
    { "HUD chat",                           "Older: 10 lines at most. The map goes to the bottom left" },
    { "Transparency",                       "How much you see through the map, the chat and the rest" },
    { "Screen",                             "The game fills the whole screen, or runs in a window" },
    { "Colors",                             "Of the new screens: cyan, or the colors of the original game" },
    { "Smooth edges",                       "Antialiasing: smoother ships and bases, but it costs speed" },
    { "Wait for the screen (VSync)",        "Stops torn pictures and limits the frame rate, in full screen" },
    { "Texture size",                       "The pictures on ships and bases. Larger ones are sharper" },
    { "Brighter",                           "Each click makes the picture a little brighter, in full screen" },
    { "Darker",                             "Takes back a little of what Brighter added, in full screen" },
    { "Background",                         "The picture of deep space around the whole sector" },
    { "Posters",                            "Planets and nebulas far away" },
    { "Stars",                              "The small stars all around you" },
    { "Debris",                             "Specks that fly past, so you see how fast you are" },
    { "Smoke and particles",                "Such as the smoke of damaged ships and boosters" },
    { "Engine trails",                      "The bright trails that ships leave behind" },
    { "Blinking lights",                    "The lights that blink on ships and bases" },
    { "Lens flare",                         "Rings of light when you look toward the sun" },
    { "Light from two sides",               "A second light on the side of ships that is away from the sun" },
    { "Marker colors",                      "Around ships and bases: friend and enemy, or team colors" },
    { "Chat and map in flight",             "Puts both in their Modern or their Classic places" },
    { "Escape menu",                        "This one or the classic one, which Shift+Escape always opens" },
    { "Home screen",                        "The new one, or the classic one with all of its old menus" },
    { "Hangar",                             "The new hangar and loadout, or the classic ones" },
    { "View in the new hangar",             "What you see around you while you are in base" },
    { "Map in the new hangar",              "The map's look while the view there is Live window or Ship" },
    { "Pictures in the new loadout",        "Weapons and parts: Modern ones in cyan, or the Classic ones" },
    { "Ship list in the new loadout",       "Modern also lists locked ships, and says what unlocks them" },
    { "Buy button in the new loadout",      "Modern says the price, or how much to ask your team for" },
    { "Balance buttons of the team screen", "Modern has two buttons, each with its own job. Classic has one" },

    // Game and chat
    { "Give found cash to the commander",   "Cash you bring home. Off: you keep it for ship upgrades" },
    { "Cash setting in the hangar",         "Shows the choice about found cash in the new hangar too" },
    { "Start in the chase view",            "On: you see your ship from behind. Off: you sit in the cockpit" },
    { "Chat text size",                     "How large the letters of the chat are" },
    { "Lines of chat",                      "How many show at once, fewer in the hangar if room is short" },
    { "Hide swearing",                      "Swear words turn into signs such as *&^%" },
    { "Hide chat sent to everyone",         "During a match. Chat of your team and to you still shows" },
    { "Mute voice commands",                "Voice commands of players show as text, without the voice" },
    { "Hide unknown voice commands",        "Leaves out voice commands that your version doesn't know" },
    { "Chat from the waiting room",         "What you see of players without a team while you play" },

    // Match info
    { "Game details",                       "The map, the rules and the settings of this match" },
    { "Everyone's connection",              "How long messages take to reach each player (ping)" },

    // Help
    { "Manual and quick reference",         "How to fly, fight and command, page by page" },
    { "All keys",                           "Every key and button, the way you have set them" },
};

// Null if the setting isn't in the list
inline const char* FindOptionHelp(const std::string& strName)
{
    for (const OptionHelp& help : c_optionHelp) {
        if (strName == help.szName)
            return help.szHelp;
    }
    return nullptr;
}

// Once, when the menu is made
inline void AddOptionHelp(std::vector<GameOption>& options)
{
    for (GameOption& option : options) {
        const char* szHelp = option.kind == OptionKind::Heading ? nullptr : FindOptionHelp(option.strName);
        if (szHelp)
            option.strDescription = szHelp;
    }
}

#endif
