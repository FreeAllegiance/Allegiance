#ifndef _lessonkeylist_h_
#define _lessonkeylist_h_

#include "lessonkeys.h"

// What the texts of the lessons call the keys (lessonkeys.h), with the commands behind them. Every command that a step of a lesson waits for is
// here, so there is always a key for it: see the steps in src/UnitTests/lessonkeys_tests.cpp. Needs igc.h before it.
inline std::vector<LessonKey> GetLessonKeyList()
{
    return {
        { "boost",         { TK_FireBooster },                                          VK_SPACE },
        { "full throttle", { TK_ThrottleFull },                                         VK_OEM_5 },
        { "slower",        { TK_ThrottleDown },                                         VK_OEM_MINUS },
        { "roll left",     { TK_RollLeft },                                             'Q' },
        { "roll right",    { TK_RollRight },                                            'E' },
        { "zoom in",       { TK_ZoomIn },                                               VK_OEM_7 },
        { "zoom out",      { TK_ZoomOut },                                              VK_OEM_1 },
        { "mouse",         { TK_ToggleMouse },                                          'V' },
        { "center",        { TK_TargetCenter },                                         '6' },
        { "enemy",         { TK_TargetEnemy, TK_TargetEnemyNearest },                   'F' },  // both go on in a lesson (GetKeyCondition.cpp)
        { "friendly",      { TK_TargetFriendly, TK_TargetFriendlyNearest },             'T' },
        { "base",          { TK_TargetFriendlyBase, TK_TargetFriendlyBaseNearest },     'B' },
        { "fire",          { TK_FireWeapon },                                           0 },
        { "missile",       { TK_FireMissile },                                          '5' },
        { "cloak",         { TK_ToggleCloak },                                          'G' },
        { "inventory",     { TK_ConModeInventory },                                     VK_F4 },
        { "swap",          { TK_SwapWeapon1 },                                          0 },
        { "reload",        { TK_Reload },                                               'R' },
        { "chat",          { TK_StartChat },                                            VK_RETURN },
        { "quick chat",    { TK_QuickChatMenu },                                        VK_OEM_3 },
        { "accept",        { TK_AcceptCommand },                                        VK_INSERT },
        { "help",          { TK_Help },                                                 VK_F1 },
    };
}

#endif
