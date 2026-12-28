#include "pch.h"
#include "slideshow.h"
#include "training.h"


//////////////////////////////////////////////////////////////////////////////
//
// Training Screen
//
//////////////////////////////////////////////////////////////////////////////

class PostTrainingSlideshow :
    public Slideshow
{
public:
    PostTrainingSlideshow (Modeler* pModeler, const ZString& strNamespace, int iMission, UiEngine* puiEngine) :
    Slideshow (pModeler, strNamespace, puiEngine, GetTrainingName (iMission))
    {
    }

    ~PostTrainingSlideshow (void)
    {
    }

    void    Dismiss (void)
    {
        Slideshow::Dismiss ();
        GetWindow ()->screen(ScreenIDTrainScreen);
    }

};

//////////////////////////////////////////////////////////////////////////////
//
// Constructor
//
//////////////////////////////////////////////////////////////////////////////

TRef<Screen> CreatePostTrainingSlideshow (Modeler* pModeler, const ZString& strNamespace, int iMissionIndex, UiEngine* puiEngine)
{
    return new PostTrainingSlideshow (pModeler, strNamespace, iMissionIndex, puiEngine);
}
