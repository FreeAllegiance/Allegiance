#ifndef _font_h_
#define _font_h_

#include <tref.h>
#include <point.h>

#include "value.h"

class Surface;
struct UIFONTVERTEX;

//////////////////////////////////////////////////////////////////////////////
//
// IEngineFont
//
//////////////////////////////////////////////////////////////////////////////

class IEngineFont : public IObject {
public:
    virtual int      GetMaxTextLength(const ZString& str, int maxWidth, bool bLeft) = 0;
    virtual WinPoint GetTextExtent(const ZString& str)                              = 0;
    virtual WinPoint GetTextExtent(const char* sz)                                  = 0;
    virtual int      GetHeight()                                                    = 0;

    virtual void DrawString(
        const Point& point,
        const ZString&  str, 
        const Color&    color,
        bool bYAxisInversion
    ) = 0;

    // The text as triangles, instead of drawing it. toScreen brings a point to the pixels of the surface: x = m[0] x + m[1] y + m[2],
    // y = m[3] x + m[4] y + m[5]. There must be room for 6 corners for each character. Gives how many it needed.
    virtual int GetCorners(
        const Point&    point,
        const ZString&  str,
        const Color&    color,
        bool            bYAxisInversion,
        const float     (&toScreen)[6],
        UIFONTVERTEX*   pcorners
    ) = 0;
    // The letters
    virtual Surface* GetSurface() = 0;

    virtual void DrawStringScreenSpace(
        const WinPoint& point,
        const ZString&  str,
        const Color&    color
    ) = 0;
};

//////////////////////////////////////////////////////////////////////////////
//
// Color Codes
//
//////////////////////////////////////////////////////////////////////////////
// moved to zlib\color.h

//////////////////////////////////////////////////////////////////////////////
//
// FontValue
//
//////////////////////////////////////////////////////////////////////////////

ZString GetString(int indent, TRef<IEngineFont> pfont);
void Write(IMDLBinaryFile* pmdlFile, TRef<IEngineFont> pfont);
ZString GetFunctionName(const TRef<IEngineFont>& value);

typedef TStaticValue<TRef<IEngineFont> > FontValue;

#endif
