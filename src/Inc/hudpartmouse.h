#ifndef _hudpartmouse_h_
#define _hudpartmouse_h_

#include <functional>

//////////////////////////////////////////////////////////////////////////////
//
// Lies right under a part of the HUD that the player moved, and takes the
// clicks that would go to what the part hides, such as an order button.
//
// It never holds on to the mouse. A press in space has the mouse until it is
// let go, so a pull and the box around ships go on over a part. The wheel and
// the other buttons are for the camera or a key, so they reach space from
// here as well.
//
//////////////////////////////////////////////////////////////////////////////

class HudPartMouse : public Image
{
public:
    typedef std::function<bool(const Point&)>   Hides;      // whether the part hides what is there. As the engine has it: up from the bottom
    typedef std::function<Image*()>             GetSpace;   // what the buttons after the first two go to. Can be null

private:
    const Hides     m_fnHides;
    const GetSpace  m_fnGetSpace;

public:
    HudPartMouse(const Hides& fnHides, const GetSpace& fnGetSpace) :
        m_fnHides(fnHides),
        m_fnGetSpace(fnGetSpace)
    {
    }

    MouseResult HitTest(IInputProvider* pprovider, const Point& point, bool bCaptured) override
    {
        return m_fnHides(point) ? MouseResultHit() : MouseResult();
    }

    MouseResult Button(IInputProvider* pprovider, const Point& point, int button, bool bCaptured, bool bInside, bool bDown) override
    {
        const int cClickButtons = 2;    // left and right
        const TRef<Image> pspace = button >= cClickButtons ? m_fnGetSpace() : nullptr;
        return pspace ? pspace->Button(pprovider, point, button, bCaptured, bInside, bDown) : MouseResult();
    }

    // It draws nothing
    bool CanKeepDrawing() override { return true; }

    ZString GetFunctionName() override { return "HudPartMouse"; }
};

#endif
