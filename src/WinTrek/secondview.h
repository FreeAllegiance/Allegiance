#ifndef _SECONDVIEW_H_
#define _SECONDVIEW_H_

#include "viewpictures.h"
#include <smallpick.h>

//////////////////////////////////////////////////////////////////////////////
//
// The second live picture (job 11b): your own view in a small window while the
// large picture shows a sector, or the other way round, or both side by side.
//
// The large one is the scene that the window always had, with the sector of
// TrekWindow::SetCluster and its camera. This one has its own cameras, stars,
// light and grid. The models of a sector are there once, so it shows and hides
// them for its own camera while it draws, and leaves them as they were.
//
// While it's hidden, there is nothing in the window's list of images to draw.
//
//////////////////////////////////////////////////////////////////////////////

struct SmallMapMark
{
    Point   point;
    float   half;
    Color   color;
    ZString name;
    int     weight;
};

struct LivePicture
{
    IclusterIGC*    pcluster = NULL;
    bool            bInLarge = true;            // the large picture shows this sector too, so its models are ready
    bool            bMap = false;               // the map of the sector: its grid, and a mark for each thing. If not, the pilot's view with its marks
    Vector          position = Vector(0.0f, 0.0f, 0.0f);
    Orientation     orientation;
    float           fov = 0.0f;                 // across, in radians
    float           marks = 1.0f;               // how large the marks are. 1 is as on the full screen
    float           gauges = 0.0f;              // the same for the round gauges that a panel draws over the middle. 0: there are none
    bool            bBidirectional = true;      // the player's choice of light
    bool            bThumbnail = false;
    bool            bUpdateEngines = true;
    bool            bDocked = false;
    bool            bPickRocks = false;
};

class ViewPictures : public IObject
{
public:
    static TRef<ViewPictures> Create(Modeler* modeler, Number* time, ModifiableNumber* debris);
    virtual Image* GetImage() = 0;
    virtual unsigned HeldButtons() const = 0;
    virtual void Show(const LivePicture& ship, const LivePicture& map, int width, int height, int pointed) = 0;
    virtual void Hide() = 0;
};

class SecondView : public IObject
{
public:
    static TRef<SecondView> Create(Modeler* pmodeler, Number* ptime, ModifiableNumber* pdebris);

    // Only one of these holds the scene at a time
    virtual Image* GetImage() = 0;
    virtual Image* FrontImage() = 0;
    virtual void Raise(bool front) = 0;
    virtual bool IsRaised() const = 0;

    // In every frame, with the place in the window as the engine has it: y goes up. What it needs is made the first time
    virtual void Show(const LivePicture& picture, const Rect& rect) = 0;
    virtual void Hide() = 0;
    virtual bool IsShown() const = 0;
    virtual Camera* SectorCamera(IclusterIGC* cluster) = 0;
    virtual const std::vector<SmallMapMark>& MapMarks() const = 0;
    virtual bool SectorMark(ImodelIGC* model, Point& center, float& radius) = 0;
};

#endif
