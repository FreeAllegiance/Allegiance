#ifndef slideshow_h_
#define slideshow_h_

#include "screen.h"
#include "scriptpopup.h"

//////////////////////////////////////////////////////////////////////////////
//
// Slideshow Screen
//
//////////////////////////////////////////////////////////////////////////////

class Slideshow :
    public Screen,
    public IEventSink,
    public IKeyboardInput
{
    private:
        TRef<IObjectList>       m_pSlideList;
        TRef<Image>             m_pImage;
        TRef<WrapImage>         m_pWrapImage;
        bool                    m_bNextSlide;
        TRef<ISoundInstance>    m_pSoundInstance;
        TRef<IKeyboardInput>    m_pkeyboardInputOldFocus;
        TRef<IEventSink>        m_pEventSink;
        bool                    m_bInTimer;

        class PickImage : public Image
        {
            private:
                Slideshow*  m_pSlideshow;

            public:
                PickImage (Slideshow* pSlideshow) :
                    m_pSlideshow(pSlideshow)
                {
                }

                MouseResult HitTest (IInputProvider* pProvider, const Point& point)
                {
                    return MouseResultHit();
                }

                MouseResult Button (IInputProvider* pProvider, const Point& point, int button, bool bCaptured, bool bInside, bool bDown)
                {
                    if (bDown)
                        m_pSlideshow->Picked();
                    return MouseResult();
                }
        };

        // The slide in its frame. It lets clicks through to the frame.
        class SlidePicture : public TransformImage
        {
            public:
                SlidePicture (Image* pImage, Transform2* pTransform) :
                    TransformImage (pImage, pTransform)
                {
                }

                MouseResult HitTest (IInputProvider* pProvider, const Point& point, bool bCaptured) override
                {
                    return MouseResult();
                }
        };

        // Only with the new screens: the frame around the slides, Artwork/global/slides.lua
        TRef<MatrixTransform2>  m_pTransform;       // where the slide goes, null without the frame
        ScriptText              m_pTextSlide;
        ScriptNumber            m_pNumberSlide;
        ScriptNumber            m_pNumberX;
        ScriptNumber            m_pNumberY;
        ScriptNumber            m_pNumberWidth;
        ScriptNumber            m_pNumberHeight;
        bool                    m_bLeave;
        int                     m_iSlide;           // from 1

                void        CleanUpTimers (void);
                void        StopSound (void);
                void        DrawFrame (UiEngine& uiEngine, const ZString& strLesson, const char* szTitle);
                void        PlaceSlide (void);

        static  bool        m_bIsInSlideShow;

    public:
                // without a UiEngine the slides fill the window, as they always did
                /* void */  Slideshow (Modeler* pmodeler, const ZString& strNamespace, UiEngine* puiEngine, const char* szTitle);
                /* void */  ~Slideshow (void);
                void        NextSlide (void);
        virtual Image*      GetImage (void);
        virtual void        OnFrame (void);
        virtual void        Dismiss (void);
        virtual bool        OnEvent (IEventSource* pevent);
        virtual void        Picked (void);
        virtual bool        OnKey (IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate);
        static  bool        IsInSlideShow (void);
};

#endif
