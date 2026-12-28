#ifndef _gamecontrols_h_
#define _gamecontrols_h_

// What the new controls screen (controlspanel.cpp) needs from trekinput.cpp

#include "controlmap.h"
#include "lessonkeys.h"

struct ControlCommand
{
    int         command;    // a TrekKey
    std::string strName;
    std::string strGroup;   // the heading that it stands under in the old window
};

std::vector<ControlCommand> GetControlCommands();

// INPUTMAP_FILE or DEFAULTINPUTMAP_FILE. False if it isn't there. Keeps the settings of a joystick that isn't plugged in
bool ReadGameControls(const char* szFile, ControlMap& map);

// The keys of commands that are newer than the file, as ReadGameControls gives them. For the other files of the controls screen
void GiveNewerKeys(ControlMap& map);

// Whether the lists of keys have this command. One that can do nothing at the moment isn't in them
bool IsListedCommand(int command);

// The player's own key for a command, such as "Ctrl+A" or "Thumb 1 mouse". Empty if there is none. It reads the file, so not in every frame
std::string GetPlayerKeyName(int command);

// The key that opens "Move to another base", or empty (ChaseKeyMoves in baselook.h). It's kept until the controls are saved, so it can be asked in every frame
const std::string& GetMoveKeyName();

// What the texts of the lessons call the keys, and the commands that their steps wait for (lessonkeys.h)
const std::vector<LessonKey>& GetLessonKeys();

// A text of a lesson with the player's own keys in it (lessonkeys.h). It reads the file, so not in every frame
std::string GetLessonText(const std::string& strText);

// All of the player's keys, or the usual ones. The same: it reads the file
ControlMap GetPlayerControls();

// How a key or a button is called on the screen, such as "Page Up", and with what is held down, such as "Ctrl+A"
std::string GetKeyName(int vk);
std::string GetControlName(const ControlKey& key);

#endif
