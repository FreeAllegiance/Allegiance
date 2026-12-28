#ifndef _twoplaces_h_
#define _twoplaces_h_

//////////////////////////////////////////////////////////////////////////////
//
// One of two places that the same image has among others, for example under
// some of them and over them. It shows in only one at a time: there it is
// drawn and finds the mouse. A Boolean says which.
//
// A button that is held down stays with the place where it was pressed. So
// what the player pulls can change its place on the way.
//
//////////////////////////////////////////////////////////////////////////////

class OneOfTwoPlaces : public WrapImage
{
private:
    const bool m_bWhen;

    bool Shows() { return Boolean::Cast(GetChild(1))->GetValue() == m_bWhen; }

public:
    OneOfTwoPlaces(Image* pimage, Boolean* pboolean, bool bWhen) :
        WrapImage(pimage, pboolean),
        m_bWhen(bWhen)
    {
    }

    void CalcBounds() override
    {
        m_bounds = Shows() ? GetImage()->GetBounds() : Bounds2::GetEmpty();
    }

    void Render(Context* pcontext) override
    {
        if (Shows())
            WrapImage::Render(pcontext);
    }

    bool CanKeepDrawing() override { return true; }

    MouseResult HitTest(IInputProvider* pprovider, const Point& point, bool bCaptured) override
    {
        return bCaptured || Shows() ? WrapImage::HitTest(pprovider, point, bCaptured) : MouseResult();
    }

    // The other place told the image that the mouse left, after this one had found it. Without this, a click before the next move would be lost.
    void MouseEnter(IInputProvider* pprovider, const Point& point) override
    {
        WrapImage::MouseEnter(pprovider, point);
        GetImage()->HitTest(pprovider, point, false);
    }

    // The same for two places in different groups: there it is told so after this one's MouseEnter, or without one
    MouseResult Button(IInputProvider* pprovider, const Point& point, int button, bool bCaptured, bool bInside, bool bDown) override
    {
        if (!bCaptured)
            GetImage()->HitTest(pprovider, point, false);
        return WrapImage::Button(pprovider, point, button, bCaptured, bInside, bDown);
    }

    ZString GetFunctionName() override { return "OneOfTwoPlaces"; }
};

#endif
