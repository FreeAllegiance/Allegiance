#ifndef _GAMESETUPKEY_H_
#define _GAMESETUPKEY_H_

// Whether a key leaves the game setup over a waiting room (TrekWindow::OpenGameSetup): Escape by itself, when it goes down. With Shift
// it opens the main menu there. The rule takes plain values and needs no other header of the game, so tests can call it.

const int c_vkLeaveGameSetup = 0x1B; // VK_ESCAPE

inline bool LeavesGameSetup(bool bSetupOpen, int vk, bool bDown, bool bShift, bool bControl, bool bAlt)
{
    return bSetupOpen && vk == c_vkLeaveGameSetup && bDown && !bShift && !bControl && !bAlt;
}

// As a panel in the hangar it takes the keys only while the name or the password is being typed. Enter, Tab and Escape give them back to
// the hangar, and what was typed stays.
inline bool EndsSetupTyping(int vk, bool bDown)
{
    return bDown && (vk == 0x0D || vk == 0x09 || vk == c_vkLeaveGameSetup); // VK_RETURN and VK_TAB
}

#endif
