#pragma once

//////////////////////////////////////////////////////////////////////////////
//
// Where the time of a frame goes, for the setting Debug.FrameTimes
//
// Off by default, and then each of these does nothing but look whether it is on. On, the log gets a line every second:
//
//   Frame times: 351 frames, average 2.85 ms, longest 4.10 ms | update 0.41, clear 0.01, render 1.62, show 0.55, rest 0.26 ms | clock 351 |
//   card 1.20 ms | a frame has 214 draws, 40211 triangles, 610 settings, 180 textures
//
// "update" is reading the game and the values of all images, "render" is drawing, "show" is handing the picture to Windows, and "rest" is
// what the game does between two frames: messages, the network and the match itself. "clock" is how many of the frames found the game's
// clock (timeGetTime, see ztime.h) at a new value: as many as there are frames, if it is fine enough for them. The card works beside all
// of that, so its time is not a part of the sum.
//
//////////////////////////////////////////////////////////////////////////////

class FrameTimes {
public:
    enum Step { Update, Clear, Render, Show, c_cSteps };

    static void SetOn(bool bOn);

    // At the start of a frame, after each step of it, and when it is over
    static void Start()             { if (s_bOn) DoStart(); }
    static void Done(Step step)     { if (s_bOn) DoDone(step); }
    static void Finish()            { if (s_bOn) DoFinish(); }

private:
    static bool s_bOn;

    static void DoStart();
    static void DoDone(Step step);
    static void DoFinish();
};
