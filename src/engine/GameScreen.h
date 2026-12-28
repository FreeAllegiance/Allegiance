#pragma once

#include <cstdint>
#include <vector>

#include "RenderBackend.h"

//////////////////////////////////////////////////////////////////////////////
//
// The game's own side of the screen: which renderer it has, and what was chosen for it. Nothing here names Direct3D.
//
// What the menu can change (VSync, smoothing, small versions, the size of textures and the rate) is in g_DX9Settings, EngineSettings.h.
// The rest is asked for here. It is not kept a second time: GetGameScreen reads it from where BackendDX9 and the code outside the
// engine keep it, in CD3DDevice9, so a change is seen at once. A second renderer needs a place of its own for it: only GameScreen.cpp
// changes then.
//
//////////////////////////////////////////////////////////////////////////////

// The renderer of the game. Direct3D 9 for now
ScreenBackend* GetScreen();

struct GameScreen {
    bool            bStarted;                   // the renderer is there. It can still have lost the card: see GetCardState
    bool            bInFrame;                   // also after an EndFrame that failed

    // As last set
    bool            bWindowed;
    uint32_t        width;
    uint32_t        height;
    TextureFormat   format;                     // of the mode it started with, also after a change to the other one. It always was so
    uint32_t        colorBits;                  // 32 or 16
    uint32_t        largestTexture;             // its longest side

    // As chosen before the start
    uint32_t        adapter;                    // the card, counted from 0
    PixelRect       monitor;                    // its place on the desktop
    bool            bStartWindowed;
    uint32_t        fullscreenWidth;
    uint32_t        fullscreenHeight;
};

GameScreen GetGameScreen();
// The sizes to switch between without a window
std::vector<ScreenMode> GetScreenSizes();

// What PromptUserForVideoSettings settled on, for Start
ScreenSettings GetStartSettings();
// The menu's settings with that size, for Resize. refreshRate: only without a window
ScreenSettings GetResizeSettings(bool bWindowed, uint32_t width, uint32_t height, int refreshRate);
// Resize with those
bool ResizeScreen(bool bWindowed, uint32_t width = 0, uint32_t height = 0, int refreshRate = 60);

// All of it to black, and the depth. The doorway's Clear
void ClearScreen();

//
// For what chooses: PromptUserForVideoSettings and the menu
//

void SetScreenSizes(const std::vector<ScreenMode>& sizes);
// level: 0 for 256, 1 for 512 and so on
void SetStartTextures(int level, bool bSmallVersions);
// For the menu, and from the next change on for the card's name
void SetSmoothingText(const char* szText);
