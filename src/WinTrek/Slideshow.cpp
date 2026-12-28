#include "pch.h"
#include "slideshow.h"


//////////////////////////////////////////////////////////////////////////////
//
// Training Screen
//
//////////////////////////////////////////////////////////////////////////////

void    Slideshow::CleanUpTimers (void)
{
    if (m_bInTimer)
    {
        // if a timer event had already been fired, then we need to remove it now
        ITimerEventSource*  pTimer = GetWindow ()->GetTimer ();
        pTimer->RemoveSink (m_pEventSink);
        m_bInTimer = false;
    }
}

void    Slideshow::StopSound (void)
{
    // check to see if there is a sound already playing
    if (static_cast<ISoundInstance*> (m_pSoundInstance))
        if (m_pSoundInstance->IsPlaying () == S_OK)
        {
            m_pSoundInstance->GetFinishEventSource ()->RemoveSink(m_pEventSink);
            m_pSoundInstance->Stop (true);
        }
}

// A failed script leaves the slides as they always were, and lua.log says why. The script has slides of its own for the lessons in
// Artwork/training/lessons.lua, and frames the old ones of any other lesson. The voices are the same, so there are as many slides as in the old one.
void    Slideshow::DrawFrame (UiEngine& uiEngine, const ZString& strLesson, const char* szTitle)
{
    const char* szScript = "global/slides.lua";
    ScriptValues values;
    values["Title"] = Plain (std::string (szTitle));
    values["Lesson"] = Plain (std::string ((PCC)strLesson));
    values["Slide count"] = Plain ((int)m_pSlideList->GetCount ());
    const auto pbOwnSlides = std::make_shared<bool> (false);
    values["Own slides"] = TypeExposer<std::function<void (bool)>>::Create ([pbOwnSlides](bool bOwn) { *pbOwnSlides = bOwn; });
    m_pTextSlide = MakeText (values, "Slide");
    m_pNumberSlide = MakeNumber (values, "Slide number", 1);
    m_pNumberX = MakeNumber (values, "Picture x");
    m_pNumberY = MakeNumber (values, "Picture y");
    m_pNumberWidth = MakeNumber (values, "Picture width");
    m_pNumberHeight = MakeNumber (values, "Picture height");
    m_pTransform = new MatrixTransform2 (Matrix2::GetIdentity ());
    PlaceSlide ();

    // both wait for the next frame, because they can take this screen away
    TRef<Image> pFrame = uiEngine.LoadImageFromLua (UiScreenConfiguration::Create (szScript, {
        { "next", [this]() { m_bNextSlide = true; return true; } },
        { "leave", [this]() { m_bLeave = true; return true; } },
    }, values));
    pFrame->Update ();
    if (pFrame->GetBounds ().GetRect ().IsEmpty ())
    {
        debugf ("Training: %s failed, see lua.log. The slides show without it.\n", szScript);
        m_pTransform = NULL;
        return;
    }
    if (*pbOwnSlides)
        m_pImage = pFrame;
    else
        m_pImage = new GroupImage (new SlidePicture (m_pWrapImage, m_pTransform), pFrame);
}

// The slides are made for a window of 800x600, with y going up
void    Slideshow::PlaceSlide (void)
{
    const WinPoint sizeWindow = GetEngine ()->GetResolutionSizeModifiable ()->GetValue ();
    const float x = (float)sizeWindow.X (), y = (float)sizeWindow.Y ();
    const float scale = std::min (x / 1024, y / 768);
    const float width = floorf (800 * scale + 0.5f), height = floorf (600 * scale + 0.5f);
    const float left = floorf ((x - width) / 2), top = floorf ((y - 768 * scale) / 2 + 64 * scale);

    SetNumber (m_pNumberX, left);
    SetNumber (m_pNumberY, top);
    SetNumber (m_pNumberWidth, width);
    SetNumber (m_pNumberHeight, height);

    Matrix2 matrix = Matrix2::GetIdentity ();
    matrix.SetScale (Point (width / 800, height / 600));
    matrix.Translate (Point (left, y - top - height));
    if (!(m_pTransform->GetValue () == matrix))
        m_pTransform->SetValue (matrix);
}

Slideshow::Slideshow (Modeler* pmodeler, const ZString& strNamespace, UiEngine* puiEngine, const char* szTitle) :
m_bNextSlide (false),
m_bInTimer (false),
m_bLeave (false),
m_iSlide (0)
{
    // create the wrap image
    m_pWrapImage = new WrapImage(Image::GetEmpty());
    m_pImage = new GroupImage(new PickImage (this), m_pWrapImage);

    // create a namespace for exporting information
    TRef<INameSpace>    pTrainingDataNameSpace = pmodeler->CreateNameSpace ("SlideshowData", pmodeler->GetNameSpace ("gamepanes"));

    // Load the members from MDL
    TRef<INameSpace> pNameSpace = pmodeler->GetNameSpace(strNamespace);
    CastTo(m_pSlideList,    pNameSpace->FindMember("slides"));
    pmodeler->UnloadNameSpace(strNamespace);

    // create a delegate for myself
    m_pEventSink = IEventSink::CreateDelegate(this);

    // make the keyboard inputs come to us
    m_pkeyboardInputOldFocus = GetWindow()->GetFocus();
    GetWindow()->SetFocus(IKeyboardInput::CreateDelegate(this));

    // set the flag to indicate we are in a slideshow
    m_bIsInSlideShow = true;

    if (puiEngine)
        DrawFrame (*puiEngine, strNamespace, szTitle);

    // start with the first slide
    m_pSlideList->GetFirst();
    NextSlide ();
}

Slideshow::~Slideshow (void)
{
    // set the flag to indicate we are no longer in a slideshow
    m_bIsInSlideShow = false;

    // clean up timers so nothing fires an event at us when we're gone
    CleanUpTimers ();

    // stop sounds so nothing fires an event at us when we're gone
    StopSound ();

    // reset the focus for inputs
    GetWindow()->SetFocus(m_pkeyboardInputOldFocus);
}

// do the work
void    Slideshow::NextSlide (void)
{
    // stop any playing sounds
    StopSound ();

    // clean up any existing timers
    CleanUpTimers ();

    // check to see if there are any more slides to show
    if (m_pSlideList->GetCurrent() != NULL)
    {
        // get the image and sound id for the slide
        TRef<IObjectPair> pPair;
        CastTo (pPair, m_pSlideList->GetCurrent());
        //TRef<Image>     pImage = Image::Cast((Value*)pPair->GetFirst ());
        TRef<Image>     pImage = Image::Cast (static_cast<Value*> (pPair->GetFirst ()));
        SoundID         soundID = static_cast<SoundID> (GetNumber (pPair->GetSecond ()));

        // advance to the next slide
        m_pSlideList->GetNext();

        // set the image to the next image in the list
        m_pWrapImage->SetImage (pImage);
        m_iSlide++;
        if (m_pTransform)
        {
            SetNumber (m_pNumberSlide, (float)m_iSlide);
            SetText (m_pTextSlide, "Slide " + std::to_string (m_iSlide) + " of " + std::to_string (m_pSlideList->GetCount ()));
        }

        // start the sound
        m_pSoundInstance = GetWindow ()->StartSound (soundID);

        // wait for the sound to finish
        m_pSoundInstance->GetFinishEventSource ()->AddSink (m_pEventSink);
    }
    else
    {
        // get out of the slideshow
        Dismiss ();
    }

}

void    Slideshow::Dismiss (void)
{
}

// UI Events
bool    Slideshow::OnEvent (IEventSource* pEventSource)
{
    // get the timer event source
    ITimerEventSource*  pTimer = GetWindow ()->GetTimer ();

    // XXX something strange, in that timers are not passing the event source in,
    // so I am assuming that if there is an event source, then it is from the
    // current sound ending.
    if (pEventSource)
    {
        // delay one second before processing the event
        pTimer->AddSink (m_pEventSink, 1.0f);
        m_bInTimer = true;
    }
    else
    {
        // skip to the next slide on the next update
        m_bNextSlide = true;
        pTimer->RemoveSink (m_pEventSink);
        m_bInTimer = false;
    }
    return false;
}

void    Slideshow::Picked (void)
{
    NextSlide ();
}

// Screen Methods
Image*  Slideshow::GetImage (void)
{
    return m_pImage;
}

void    Slideshow::OnFrame (void) 
{
    if (m_bLeave)
    {
        // as Leave the training in the menu does. Nothing may come after it, because it takes this screen away.
        GetWindow ()->screen (ScreenIDTrainScreen);
        return;
    }
    if (m_pTransform)
        PlaceSlide ();
    if (m_bNextSlide)
    {
        m_bNextSlide = false;
        NextSlide ();
    }
}

bool        Slideshow::m_bIsInSlideShow = false;
bool        Slideshow::IsInSlideShow (void)
{
    return m_bIsInSlideShow;
}

//////////////////////////////////////////////////////////////////////////////
//
// IKeyboardInput
//
//////////////////////////////////////////////////////////////////////////////

bool    Slideshow::OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate)
{
    if (ks.bDown)
        NextSlide();
    return false;
}

