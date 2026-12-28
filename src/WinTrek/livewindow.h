#ifndef _livewindow_h_
#define _livewindow_h_

#include "livebase.h"

class Screen;
class SecondView;

bool HasShipSector(Screen* screen);

// A read-only map. Its caller supplies the sector and the rectangle in pixels from the top left.
class DockedMap : public WrapImage {
    TRef<ModifiableNumber> m_pdebris;
    TRef<SecondView>       m_pview;
    TRef<IclusterIGC>      m_pcluster;
    TRef<IEngineFont>      m_pfont;
    int                    m_heightFont = 0;

    void DrawNames(Context* pcontext, IclusterIGC* pcluster, const Rect& rect);

public:
    DockedMap();
    ~DockedMap();
    void UpdateMap(IclusterIGC* pcluster, const Rect& room);
    void Hide();
    void CalcBounds() override;
    void Render(Context* pcontext) override;
    bool CanKeepDrawing() override { return false; }
    MouseResult HitTest(IInputProvider*, const Point&, bool) override { return MouseResult(); }
};

//////////////////////////////////////////////////////////////////////////////
//
// The live window: a small picture of the sector outside, in the place of the
// ship in the new hangar, for players who choose it (HangarView in
// Inc/hangarview.h). The window only shows our own base. A click on it opens
// the command view, as the Command button does.
//
// The layout is Artwork/menubase/livewindow.lua: a frame, and a script says
// where its middle is. The game draws the sector in front of it there, with
// the same images as in flight, so TrekWindow gives their viewports the
// rectangle of the window while its camera is on (cmExternalLiveWindow).
//
//////////////////////////////////////////////////////////////////////////////

class LiveWindow : public IObject {
private:
    TRef<Image>                 m_pimage;
    TRef<ModifiableRectValue>   m_prect;
    TRef<ModifiableRectValue>   m_prectStars;
    TRef<PointValue>            m_ppoint;       // the script's place for it, from the top left corner. Null without a script
    TRef<PointValue>            m_psize;
    TRef<SimpleModifiableValue<ZString>> m_pstrText;
    TRef<SimpleModifiableValue<bool>> m_pbShown;

    LiveViewRequest m_view;
    LiveViewWait    m_wait;
    int             m_idStation = -1;                   // the base we were in at the last frame
    int             m_idCameraSector = c_noLiveSector;  // where the camera is, or it has to start
    LiveBaseCamera  m_camera;

    void UpdatePlace();

public:
    // With the images of the sector, from the front to the back
    LiveWindow(Image* pimageSector);

    // What the script needs
    void AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map);

    // Its hangar was just opened, so nothing of the last time counts
    void Open();

    // Call it every frame. It asks the server for the sector of our base. Something else can be in the window's place, and then it
    // isn't drawn.
    void Update(float dt, bool bShown);

    // Moves the camera. There has to be a sector.
    void UpdateCamera(float dt);
    const LiveBaseCamera& GetCamera() const { return m_camera; }

    // To draw in front of the hangar's screen. The mouse goes through it.
    Image* GetImage() { return m_pimage; }

    // For the viewports. The stars count from the top of the picture where everything else counts from the bottom, which makes no
    // difference in the middle of the screen, so they have a rectangle of their own.
    RectValue* GetRect() { return m_prect; }
    RectValue* GetRectOfStars() { return m_prectStars; }
};

#endif
