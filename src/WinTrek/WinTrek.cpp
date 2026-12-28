#include "pch.h"

#include <shellapi.h>
#include "cmdview.h"
#include "maparrows.h"
#include "teamcolor.h"
#include "gamefeatures.h"
#include "localtest.h"
//#include "console.h"
#include "trekctrls.h"

#include "gamesite.h"

#include "badwords.h"
#include "slideshow.h"
#include "Training.h"
#include "CommandAcknowledgedCondition.h"
#include "SteamClans.h" // BT - STEAM
#include <loadtimer.h>
#include <bitset>

#include <Delayimp.h>   // For error handling & advanced features
//#include "..\\icqapi\\ICQAPIInterface.h"

class QuickChatNode : public IMDLObject {};

#include "quickchat.h"
#include "newmessagebox.h"
#include "newpanels.h"
#include "hudgrounds.h"
#include "hudparts.h"
#include <menusize.h>
#include <gamesetupkey.h>
#include <setupplace.h>
#include <newscreens.h>
#include <optionhelp.h>
#include <EngineSettings.h>
#include <paneimage.h>
#include <D3DDevice9.h>

#include "FileLoader.h"

#include "Configuration.h"

#include "livewindow.h"
#include <hangarview.h>
#include "livebase.h"
#include "lookhere.h"
#include "sectorpick.h"
#include "sectorsight.h"
#include "panelareas.h"
#include "gamecontrols.h"
#include <baselook.h>
#include "pointerimage.h"
#include <commandturn.h>
#include <sectorviews.h>
#include <oldparts.h>
#include <flyingtext.h>
#include <framesteps.h>
#include <lookcontrols.h>
#include <orderpick.h>
#include <openpanels.h>
#include <startrules.h>
#include "secondview.h"
#include "lookpanel.h"

// Tell the linker that my DLL should be delay loaded
//#pragma comment(linker, "/DelayLoad:icqmapi.dll")

const float AnyViewMinRenderScreenSize = 1.0f;

const float c_dtFlashOn = 0.25f;
const float c_dtFlashOff = 0.25f;
const float c_dtFlashingDuration = 2.0f;

const int c_nCountdownMax = 1000000; // just a big number
const float c_nMinGain = -60;
const float c_nMinFFGain = 0; //Imago

// -Imago: manual AFK toggle flags for auto-AFK
extern bool g_bActivity = true;
extern bool g_bAFKToggled = false;

unsigned g_controlsOpened = 0; // flyingpanels.cpp reads the key again when the menus close




//////////////////////////////////////////////////////////////////////////////
//
// Stuff that was moved out of this file
//
//////////////////////////////////////////////////////////////////////////////

namespace SoundInit {
    void InitializeSoundTemplates(
        Modeler* pmodeler,
        TVector<TRef<ISoundTemplate> >& vSoundMap
    );
    void AddMembers(INameSpace* pns);
}

//////////////////////////////////////////////////////////////////////////////
//
// Global Variables
//
//////////////////////////////////////////////////////////////////////////////

TRef<ZWriteFile> g_pzfFrameDump = NULL;
FrameDumpInfo    g_fdInfo;

const float s_fCommandViewDistanceMax = 20000.0f;
const float s_fCommandViewDistanceMin = 50.0f;
const float s_fCommandViewDistanceDefault = 6000.0f;
const float c_fCommandGridRadius = 7500.0f;

const float s_fCommandViewDisplacementMax = 10000.0f;
const float s_fFreeCameraSpeed = 1500.0f;       // a second to the sides with the keys, and twice that ahead. The wheel: GetFreeCameraNotch
const float s_fFreeCameraDistance = 300.0f;     // of the point that the free camera turns the rest of the view around

const float s_fExternalViewDistanceMax = 6000.0f;
const float s_fExternalViewDistanceMin = 100.0f;
const float s_fExteralViewDistanceDefault = 500.0f;

const float c_dtRejectQueuedCommand = 15.0f;

const float c_fVolumeDelta = 1;
const float c_fFFGainDelta = 100; //Imago 7/10 #187
const float c_fMouseSensDelta = 0.01f; //Imago 7/10 #187

const float g_hudBright = 0.85f;

//const float g_fJoystickDeadZoneNone = 0.0f; //imago added 7/1/09 removed 7/23/09 causes crashes /w joysticks
const float g_fJoystickDeadZoneSmallest = 0.04f; //imago added 7/13/09
const float g_fJoystickDeadZoneSmall = 0.1f;
const float g_fJoystickDeadZoneLarge = 0.3f;


float g_fJoystickDeadZone = g_fJoystickDeadZoneSmall;
float g_fInverseJoystickDeadZone = g_fJoystickDeadZone - 1.0f;

//////////////////////////////////////////////////////////////////////////////
//
// Joystick Helpers
//
//////////////////////////////////////////////////////////////////////////////

static const unsigned char buttonDown = 0x01;
static const unsigned char buttonChanged = 0x80;

struct  JoystickResults
{
    ControlData     controls;
    unsigned char   button1;
    unsigned char   button2;
    unsigned char   button3;
    unsigned char   button4;
    unsigned char   button5;
    unsigned char   button6;
    float           hat;  // low 7 bits: 0=center, 1-8=direction, high bit: 1=hat position changed
};

float   GetThrottle(ImodelIGC*  pmodel)
{
    assert (pmodel);
    if (trekClient.GetShip()->GetParentShip() == NULL)
    {
        float speed      = pmodel->GetVelocity().Length();
        float myMaxSpeed = trekClient.GetShip()->GetHullType()->GetMaxSpeed();

        return (speed >= myMaxSpeed)
               ? 1.0f
               : ((2.0f * speed / myMaxSpeed) - 1.0f);
    }
    else
        return 0.0f;
}

//////////////////////////////////////////////////////////////////////////////
//
// Misc Helpers
//
//////////////////////////////////////////////////////////////////////////////

//Imago 7/29/09
DWORD WINAPI DDVidCreateThreadProc( LPVOID param ) {
	
	//windowed 7/10 #112
	PlayVideoInfo * pData = (PlayVideoInfo*)param;
	DDVideo *DDVid = new DDVideo();
	bool bOk = true;
	bool bHide = false;
	HWND hwndFound = NULL;
	if (pData->bWindowed) {
		hwndFound=FindWindow(NULL, TrekWindow::GetWindowTitle()); // BT - 9/17 - Updated to dynamic value.
	} else {
		//this window will have our "intro" in it...
		hwndFound = ::CreateWindow("MS_ZLib_Window", "Intro", WS_VISIBLE|WS_POPUP, 0, 0,
			GetSystemMetrics(SM_CXFULLSCREEN),GetSystemMetrics(SM_CYFULLSCREEN),NULL, NULL,
			::GetModuleHandle(NULL), NULL);
		bHide = true;
	}
	
	DDVid->m_hWnd = hwndFound;	

	if( SUCCEEDED( DDVid->Play(pData->pathStr,pData->bWindowed))) //(WMV2 is good as most machines read it)
    {
		::ShowCursor(FALSE);
		
		while (DDVid->m_Running && bOk) //we can now do other stuff while playing
		{
			if (!DDVid->m_pVideo->IsPlaying() || GetAsyncKeyState(VK_ESCAPE) ||
				GetAsyncKeyState(VK_SPACE) || GetAsyncKeyState(VK_RETURN) ||
				GetAsyncKeyState(VK_LBUTTON) || GetAsyncKeyState(VK_RBUTTON))
			{
				DDVid->m_Running = FALSE;
				DDVid->m_pVideo->Stop();
			}
			else {
				DDVid->m_pVideo->Draw(DDVid->m_lpDDSBack);
				if (pData->bWindowed) {
					bOk = DDVid->Flip(); //windowed #112 Imagooooo
				}
				else {
					DDVid->m_lpDDSPrimary->Flip(0, DDFLIP_WAIT);
				}
			}
		}


		::ShowCursor(TRUE);
		DDVid->DestroyDDVid();
	} else {
		DDVid->DestroyDirectDraw();
	}

	delete pData;

	if (bHide)
		::DestroyWindow(hwndFound);


	return 0;
}
//

TRef<IMessageBox> CreateMessageBox(
    const ZString& str,
    ButtonPane*    pbuttonIn,
    bool           fAddDefaultButton,
    bool           fAddCancelButton,
    float          paintDelay
) {
    TRef<ButtonPane> pbutton = pbuttonIn;

    debugf("Creating message box with text \"%s\"\n", (const char*)str);

    if (fAddDefaultButton) {
        assert(pbutton == NULL);

        TRef<Surface> psurfaceButton = GetModeler()->LoadImage("btnokbmp", true)->GetSurface();

        pbutton =
            CreateTrekButton(
                CreateButtonFacePane(psurfaceButton, ButtonNormal, 0, psurfaceButton->GetSize().X()),
                false,
                positiveButtonClickSound
            );
    }

    TRef<ButtonPane> pbuttonCancel;

    if (fAddCancelButton) {
        TRef<Surface> psurfaceButton = GetModeler()->LoadImage("btnabortbmp", true)->GetSurface();

        pbuttonCancel =
            CreateTrekButton(
                CreateButtonFacePane(psurfaceButton, ButtonNormal, 0, psurfaceButton->GetSize().X()),
                false,
                negativeButtonClickSound
            );
    }

    // a button that the caller made has a picture for the old panel
    const MessageBoxDrawer fnDraw = pbuttonIn == NULL ? GetWindow()->GetMessageBoxDrawer() : MessageBoxDrawer();

    return CreateMessageBox(GetWindow(), GetModeler(), str, pbutton, false, pbuttonCancel, paintDelay, fnDraw);
}

ImodelIGC*  GetCurrentTarget(void)
{
    ImodelIGC*  pmodelTarget = trekClient.GetShip()->GetCommandTarget(c_cmdCurrent);

    if (pmodelTarget != NULL)
    {
        if (pmodelTarget->GetObjectType() == OT_ship)
            pmodelTarget = ((IshipIGC*)pmodelTarget)->GetSourceShip();

        if ((pmodelTarget == trekClient.GetShip()->GetSourceShip()) ||
            (pmodelTarget->GetHitTest() == NULL) ||
            (pmodelTarget->GetCluster() != trekClient.GetCluster()) ||
            !trekClient.GetShip()->CanSee(pmodelTarget))
        {
            pmodelTarget = NULL;
        }
    }

    return pmodelTarget;
}

int   GetSimilarTargetMask(ImodelIGC* pmodel)
{
    assert (pmodel);

    ObjectType  type = pmodel->GetObjectType();

    int tt = GetTypebits(type);
    if ((type == OT_ship) || (type == OT_station) || (type == OT_probe))
		tt |= ((trekClient.GetShip()->GetSide() == pmodel->GetSide()) || IsideIGC::AlliedSides(trekClient.GetShip()->GetSide(), pmodel->GetSide())) // #ALLY -was: == imago fixed 7/8/09
              ? c_ttFriendly
              : c_ttEnemy;
    else
        tt |= c_ttAllSides;

    return tt;
}

//This class wraps all the functionality for controlling a camera'a position, orientation, field of view & orientation
class   CameraControl
{
    public:
        CameraControl(void)
        :
            m_dtAnimate(0.0f),
            m_jiggle(0.0f),
            m_fov(s_fDefaultFOV),
            m_oldHeadYaw(0.0f),
            m_headPitch(0.0f)
        {
            m_orientationHead.Reset();
        }

        ~CameraControl(void)
        {
        }

        void    SetHeadOrientation(float    yaw)
        {
            if (yaw != m_oldHeadYaw || m_headPitch != 0.0f)
                SetHeadLook(yaw, 0.0f);
        }

        // In any direction: yaw to the right, then pitch up, in radians from straight ahead.
        void    SetHeadLook(float yaw, float pitch)
        {
            m_oldHeadYaw = yaw;
            m_headPitch = pitch;
            m_orientationHead.Reset();
            m_orientationHead.Yaw(-yaw);
            m_orientationHead.Pitch(pitch);
        }

        float   GetHeadYaw(void) const
        {
            return m_oldHeadYaw;
        }

        const Orientation&  GetHeadOrientation(void) const
        {
            return m_orientationHead;
        }

        void SetCameras(Camera* pcamera, Camera* pcameraPosters/*, Camera* pcameraTurret*/)
        {
            m_pcamera                = pcamera;
            m_pcameraPosters         = pcameraPosters;
            //m_pcameraTurret          = pcameraTurret;

            SetZClip(5.0f, 10000.0f);

            m_pcameraPosters->SetZClip(10, 10000);
            //m_pcameraTurret->SetZClip(0.5, 10000);

            m_pcameraTarget->SetZClip(1, 20);
            m_pcamera->SetFOV(s_fDefaultFOV);
            m_pcameraTarget->SetPosition(Vector(0, 0, 8.0f));
        }

        void    SetZClip(float  zMin, float zMax)
        {
            m_pcamera->SetZClip(zMin, zMax);
        }

        bool    Apply(float dt, bool bJiggle, bool bTarget)
        {
            bool    animatingF = false;
            if (m_dtAnimate > 0.0f)
            {
                float   tNext = m_tnowAnimate + dt;
                if (tNext >= m_dtAnimate)
                {
                    //but the animation has finished
                    if (m_bAnimatePosition)
                        m_position = m_position2;
                    m_orientation = m_quaternion2;
                    m_fov = m_fov2;

                    m_dtAnimate = 0.0f;
                }
                else
                {
                    float   interpolate = 0.5f - 0.5f * cos(pi * (tNext / m_dtAnimate));

                    if (m_bAnimatePosition)
                        m_position = (m_position1 * (1.0f - interpolate)) +
                                     (m_position2 * interpolate);
                    m_orientation = Slerp(m_quaternion1, m_quaternion2, interpolate);
                    m_fov = (m_fov1 * (1.0f - interpolate)) +
                            (m_fov2 * interpolate);

                    m_tnowAnimate = tNext;

                    animatingF = true;
                }
            }

            m_pcamera->SetPosition(m_position);

            //
            // Jiggle the camera orientation based on the amount of afterburner and any residual effects
            //

            // Student TODO: reduce camera jiggle on afterburn (maybe make it adjustable? also potential accessibility issue)

            const double jiggleHalfLife = 0.25f;
            m_jiggle *= (float)pow(jiggleHalfLife, (double)dt);

            float               fov = m_fov;
            Orientation         orientation;
            const Orientation*  porientation = &m_orientation;
            if (bJiggle)
            {
                IafterburnerIGC*    afterburner = (IafterburnerIGC*)(trekClient.GetShip()->GetSourceShip()->GetMountedPart(ET_Afterburner, 0));
                if (afterburner || m_jiggle > 1.0)
                {
                    float power = m_jiggle + (afterburner ? afterburner->GetPower() : 0);
                    if (power != 0.0f)
                    {
                        float amount = RadiansFromDegrees(0.5) * power;

                        orientation = m_orientation;

                        orientation.Yaw(random(-amount, amount));
                        orientation.Pitch(random(-amount, amount));

                        porientation = &orientation;
                    }
                }

                //Hack alert ... find the closest aleph and use it to provide an override for the fov
                IshipIGC*   pshipSource = trekClient.GetShip()->GetSourceShip();

                ImodelIGC*  pmodelAleph = FindTarget(pshipSource, c_ttWarp | c_ttNearest | c_ttAllSides);
                if (pmodelAleph)
                {
                    float   range = (pmodelAleph->GetPosition() - pshipSource->GetPosition()).Length() -
                                    trekClient.GetShip()->GetRadius();

                    float   radius = pmodelAleph->GetRadius();

                    if (range < radius)
                    {
                        fov = (range / radius) * s_fDefaultFOV;
                        if (fov < 0.1f)
                            fov = 0.1f;
                        else if (fov > m_fov)
                            fov = m_fov;
                    }
                }
            }

            Orientation viewOrientation = m_orientationHead * *porientation;

            m_pcamera->SetOrientation(viewOrientation);
            m_pcameraPosters->SetOrientation(viewOrientation);


            if (bTarget)
            {
                ImodelIGC* pmodelTarget = GetCurrentTarget();

                if (pmodelTarget != NULL)
                {
                    Orientation orientTarget = *porientation;

                    Vector  dp = pmodelTarget->GetPosition() - m_position;

                    static const Vector c_dpDefault(0.0f, 1.0f, 5.0f);
                    orientTarget.TurnTo(dp.LengthSquared() < 1.0f ? c_dpDefault : dp);
                    orientTarget.Invert();

                    m_porientTransformTarget->SetValue(Matrix(orientTarget, Vector(0, 0, 0), 1));
                    m_pwrapGeoTarget->SetGeo(m_pgeoTarget);
                }
                else
                {
                    m_pwrapGeoTarget->SetGeo(Geo::GetEmpty());
                }
            }

            m_pcamera->SetFOV(fov);
            m_pcameraPosters->SetFOV(fov);
            //m_pcameraTurret->SetFOV(m_fov);

            m_pcamera->Update();
            m_pcameraPosters->Update();
            //m_pcameraTurret->Update();

            return animatingF;
        }

        void    SetAnimation(float t)
        {
            if (t > 0.0f)
            {
                //Start a new animation
                m_position1 = m_position;
                m_quaternion1 = m_orientation;
                m_fov1 = m_fov;

                if (m_dtAnimate == 0.0f)
                {
                    //We were not animating ... so set default destinations for the things that animate
                    m_position2 = m_position1;
                    m_quaternion2 = m_quaternion1;
                    m_fov2 = m_fov1;
                }

                m_tnowAnimate = 0.0f;
                m_dtAnimate = t;

                m_bAnimatePosition = true;  //by default
            }
            else if ((t == 0.0f) && (m_dtAnimate != 0.0f))
            {
                //Turn animations off
                m_dtAnimate = 0.0f;

                m_position = m_position2;
                m_quaternion = m_quaternion2;
                m_fov = m_fov2;
            }
        }

        float   GetAnimation(void) const
        {
            return m_dtAnimate;
        }

        void    SetJiggle(float jiggle)
        {
            ZAssert(jiggle >= 0.0f);
            m_jiggle = jiggle;
        }

        void    SetToModel(ImodelIGC* pmodel)
        {
            assert (pmodel);
            SetPosition(pmodel->GetPosition());
            SetOrientation(pmodel->GetOrientation());
        }

        void    SetFOV(float   fov)
        {
            if (m_dtAnimate <= 0.0f)
            {
                //Snap to a position instantly
                m_fov = fov;
            }
            else
            {
                //Modify the endpoint of an existing animation
                m_fov2 = fov;
            }
        }

        void    SetPosition(const Vector&   position)
        {
            if ((m_dtAnimate <= 0.0f) || !m_bAnimatePosition)
            {
                //Snap to a position instantly
                m_position = position;
            }
            else
            {
                //Modify the endpoint of an existing animation
                m_position2 = position;
            }
        }

        void    SetOrientation(const Orientation&   orientation)
        {
            if (m_dtAnimate <= 0.0f)
            {
                m_orientation = orientation;
            }
            else
            {
                m_quaternion2 = orientation;
            }
        }

        float               GetFOV(void) const
        {
            return m_fov;
        }

        const Vector&       GetPosition(void) const
        {
            return m_position;
        }

        const Orientation&  GetOrientation(void) const
        {
            return m_orientation;
        }

        const Vector&       GetCameraPosition(void) const
        {
            if (m_pcamera)
            {
                return m_pcamera->GetPosition();
            }
            else
            {
                return m_position;
            }
        }

        const Orientation&  GetCameraOrientation(void) const
        {
            if (m_pcamera)
            {
                return m_pcamera->GetOrientation();
            }
            else
            {
                return m_orientation;
            }
        }

        void                SetAnimatePosition(bool bAnimatePosition)
        {
            m_bAnimatePosition = bAnimatePosition;
        }

    private:
        TRef<Camera>          m_pcamera;
        TRef<Camera>          m_pcameraPosters;
        //TRef<Camera>          m_pcameraTurret;

        Orientation     m_orientationHead;

        Vector          m_position;
        Orientation     m_orientation;
        Quaternion      m_quaternion;
        float           m_fov;

        float           m_dtAnimate;
        float           m_tnowAnimate;

        float           m_jiggle;

        Vector          m_position1;
        Vector          m_position2;

        Quaternion      m_quaternion1;
        Quaternion      m_quaternion2;

        float           m_fov1;
        float           m_fov2;

        float           m_oldHeadYaw;
        float           m_headPitch;

        bool            m_bAnimatePosition;

    public:
        // some members are public

        //
        // Target HUD
        //

        TRef<Camera>           m_pcameraTarget;
        TRef<WrapGeo>          m_pwrapGeoTarget;
        TRef<Geo>              m_pgeoTarget;
        TRef<MatrixTransform>  m_porientTransformTarget;
};

// this class wraps the logic for tracking the listener's head position based
// on camera position
class CameraListener : public ISoundListener
{
private:
    // the camera to which this coresponds
    const CameraControl& m_camera;

public:

    // constructor
    CameraListener(CameraControl& camera) :
      m_camera(camera)
    {
    }

    //
    // ISoundListener
    //

    // get the "up" vector for the listener
    HRESULT GetUpDirection(Vector& vectUp)
    {
        vectUp = m_camera.GetCameraOrientation().GetUp();
        return S_OK;
    }


    //
    // ISoundPositionSource
    //

    // Gets the position of the sound in space
    HRESULT GetPosition(Vector& vectPosition)
    {
        vectPosition = m_camera.GetCameraPosition();
        return S_OK;
    }

    // Gets the velocity of the sound in space
    HRESULT GetVelocity(Vector& vectVelocity)
    {
        // REVIEW: the camera's velocity is not the same as the ships!
        vectVelocity = trekClient.GetShip()->GetCluster() ?
            trekClient.GetShip()->GetVelocity() : Vector(0,0,0);
        return S_OK;
    }

    // Gets the orientation of the sound in space, used for sound cones.
    HRESULT GetOrientation(Vector& vectOrientation)
    {
        vectOrientation = m_camera.GetCameraOrientation().GetForward();
        return S_OK;
    }

    // Returns S_OK if the position, velocity and orientation reported are
    // relative to the listener, S_FALSE otherwise.
    HRESULT IsListenerRelative()
    {
        return S_FALSE; // Of course
    }

    // Returns S_OK if this source is still playing the sound, S_FALSE
    // otherwise.  This might be false if a sound emitter is destroyed, for
    // example, in which case the sound might fade out.  Once it returns
    // S_FALSE once, it should never return S_OK again.
    HRESULT IsPlaying()
    {
        return S_OK;
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// Main Trek Window
//
//////////////////////////////////////////////////////////////////////////////

TRef<TrekWindow> g_ptrekWindow;
TRef<UpdatingConfiguration> g_pConfiguration = new UpdatingConfiguration(
    std::make_shared<FallbackConfigurationStore>(
        CreateJsonConfigurationStore(GetExecutablePath() + "\\config.json"),
        std::make_shared<RegistryConfigurationStore>(HKEY_CURRENT_USER, ALLEGIANCE_REGISTRY_KEY_ROOT)
        )
);

TrekWindow* GetWindow()     { return g_ptrekWindow;               }
Engine*     GetEngine()     { return g_ptrekWindow->GetEngine();  }
Modeler*    GetModeler()    { return g_ptrekWindow->GetModeler(); }
UpdatingConfiguration* GetConfiguration() { return g_pConfiguration; }

/*
 * DelayLoadDllExceptionFilter
 *
   Purpose: Determine whether we need to halt if ICQ dll isn't found

   Side Effects: Handle exception if it's just ICQ not found, otherwise pass exception along
 */
LONG WINAPI DelayLoadDllExceptionFilter(PEXCEPTION_POINTERS pep)
{
   // Assume we recognize this exception

   LONG lDisposition = EXCEPTION_EXECUTE_HANDLER;

   // If this is a Delay-load problem, ExceptionInformation[0] points
   // to a DelayLoadInfo structure that has detailed error info

   PDelayLoadInfo pdli = PDelayLoadInfo(pep->ExceptionRecord->ExceptionInformation[0]);

   // we're not going to do anything if the dll isn't loaded, just make sure to pass on any error that's not ours.

   switch (pep->ExceptionRecord->ExceptionCode)
   {
        case VcppException(ERROR_SEVERITY_ERROR, ERROR_MOD_NOT_FOUND):
            // The DLL module was not found at runtime

        case VcppException(ERROR_SEVERITY_ERROR, ERROR_PROC_NOT_FOUND):
            // The DLL module was found but it doesn?t contain the function
            break;

        default:
            lDisposition = EXCEPTION_CONTINUE_SEARCH;  // We don?t recognize this exception
            break;
   }

   return lDisposition;
}

class TrekWindowImpl :
    public TrekWindow,
    public IIntegerEventSink,
    public ISubmenuEventSink,
    public IMenuCommandSink,
    public IClientEventSink,
    public ModelerSite,
    public TrekInputSite
{
public:
    const char*     m_pszCursor;

    //////////////////////////////////////////////////////////////////////////////
    //
    // SuperKeyboardInputFilter
    //
    //////////////////////////////////////////////////////////////////////////////

    class SuperKeyboardInputFilter : public IKeyboardInput {
    private:
        TrekWindowImpl* m_pwindow;

    public:
        SuperKeyboardInputFilter(TrekWindowImpl* pwindow) :
            m_pwindow(pwindow)
        {
        }

        bool OnChar(IInputProvider* pprovider, const KeyState& ks)
        {
            return false;
        }

        bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate)
        {
			g_bActivity = true; // - Imago: Key press = activity
            return m_pwindow->OnSuperKeyFilter(pprovider, ks, fForceTranslate);
        }

        void SetFocusState(bool bFocus)
        {
        }
    };

    bool OnSuperKeyFilter(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate)
    {
        // before the main menu, the chat and the hangar see the key
        if (OnBriefingKey(ks))
            return true;
        // Esc makes the large sector window small again
        if (OnSectorEscape(ks))
            return true;

        if (
               ks.bDown
            && m_pmenuQuickChat
            && ks.vk == VK_TAB
            && m_pconsoleImage != NULL
        ) {
            //
            // Grab the tab so we can change the chat target
            //

			// Imago NYI-  VK_ESC should close the chat compose window, saving any text
			//				in the chat entry box to a buffer to later redsiplay in the chat box
			//				as highlighted text.

            m_pconsoleImage->CycleChatTarget();

            return true;
        }

        return false;
    }

    TRef<SuperKeyboardInputFilter> m_psuperKeyboardInputFilter;

    //////////////////////////////////////////////////////////////////////////////
    //
    // KeyboardInputFilter
    //
    //////////////////////////////////////////////////////////////////////////////

    class KeyboardInputFilter : public IKeyboardInput {
    private:
        TrekWindowImpl* m_pwindow;

    public:
        KeyboardInputFilter(TrekWindowImpl* pwindow) :
            m_pwindow(pwindow)
        {
        }

        bool OnChar(IInputProvider* pprovider, const KeyState& ks)
        {
            return false;
        }

        bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate)
        {
            return m_pwindow->OnKeyFilter(pprovider, ks, fForceTranslate);
        }

        void SetFocusState(bool bFocus)
        {
        }
    };

    bool OnKeyFilter(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate)
    {
        if (OnGameSetupKey(ks))
            return true;

        // The lessons go on with the Space bar, as their voices say, whatever the player's own keys do with it
        if (ks.bDown && ks.vk == VK_SPACE && Training::IsTraining() && GetPopupContainer()->IsEmpty()
            && (!m_pconsoleImage || !m_pconsoleImage->IsComposing()) && Training::RecordSpaceBar())
            return true;

        if (ks.bDown) {
            TrekKey tk = m_ptrekInput->TranslateKeyMessage(ks);

            if (TK_NoKeyMapping != tk) {
                return OnTrekKeyFilter(tk);

                /*!!!
                // hook to send this keypress to training missions
                if (Training::RecordKeyPress (tk))
                {
                    OnTrekKey(tk);
                    return true;
                }
                */
            }

            // over an open popup, the Escape menu itself takes this key
            if (IsClassicMenuKey(ks.vk, ks.bDown, ks.bShift, ks.bControl, ks.bAlt)
                && m_screen != ScreenIDSplashScreen && GetPopupContainer()->IsEmpty() && GetMenuEngine() && CanOpenMainMenu()) {
                ShowClassicMenu();
                return true;
            }
        }

        return false;
    }


    TRef<KeyboardInputFilter> m_pkeyboardInputFilter;

    #include "quickchatmenu.inl"

    //////////////////////////////////////////////////////////////////////////////
    //
    // Sonic Chats
    //
    //////////////////////////////////////////////////////////////////////////////

    void PlaySonicChat(int id, int voice)
    {
        if ((id >= 0) && (id < m_vsonicChats.GetCount()))
        {
            SonicChat*           psonicChat  = m_vsonicChats[id];
            if (psonicChat)
            {
                TRef<IObjectList>    plistVoices = psonicChat->GetVoices();
                if (plistVoices)
                {
                    TRef<SonicChatVoice> pvoice      = (SonicChatVoice*)(plistVoices->GetNth(voice));

                    if (pvoice)
                        StartSound((ISoundTemplate*)(IObject*)pvoice->GetSound());
                    else
                        trekClient.PlaySoundEffect(id);
                }
            }
        }
    }

    ZString GetSonicChatText(int id, int voice)
    {
        if ((id >= 0) && (id < m_vsonicChats.GetCount()))
        {
            SonicChat*           psonicChat  = m_vsonicChats[id];
            if (psonicChat)
            {
                TRef<IObjectList>    plistVoices = psonicChat->GetVoices();
                if (plistVoices)
                {
                    TRef<SonicChatVoice> pvoice      = (SonicChatVoice*)(plistVoices->GetNth(voice));
                    if (pvoice)
                        return pvoice->GetString();
                }
            }
        }

        static ZString  unknown("Unknown chat");
        return unknown;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // member variables
    //
    //////////////////////////////////////////////////////////////////////////////

    unsigned long       m_frameID;
    Time                m_timeLastFrame;
    Time                m_timeLastDamage;
    float               m_fDeltaTime;
	// -Imago: Last activity timer
	Time				m_timeLastActivity;
	
    //Imago 7/10
    bool					m_bFFAutoCenter;
	TRef<ModifiableNumber>  m_pnumFFGain;
	//8/10
	int						m_iMouseAccel;
	int						m_iWheelDelay; //Spunky #282
	TRef<ModifiableNumber>  m_pnumMouseSens;
	//

    //
    // Rendering Toggles
    //

    bool m_bShowMeteors;
    bool m_bShowStations;
    bool m_bShowProjectiles;
    bool m_bShowAlephs;
    bool m_bShowShips;
    bool m_bBidirectionalLighting;

    TRef<ModifiableBoolean> m_pboolChatHistoryHUD;
    TRef<ModifiableBoolean> m_pboolCenterHUD;
    TRef<ModifiableBoolean> m_pboolTargetHUD;
    TRef<ModifiableNumber>  m_pnumberStyleHUD;
    bool                    m_bStartedModernHUD = false;    // config.json picked the Modern style
    TRef<ModifiableNumber>  m_pnumberIsGhost;
    TRef<ModifiableNumber>  m_pnumberFlash;
    TRef<ModifiableNumber>  m_pnumberTeamPaneCollapsed;
    TRef<WrapNumber>        m_pwrapNumberStyleHUD;
    // The parts of the flying screen that can have an older look in the Modern style, in the order of HudStylePart in hudstyles.h
    TRef<ModifiableNumber>  m_vpnumberPartStyle[(int)HudStylePart::Count];  // what each of them has now, for dialog.mdl. Null if that doesn't need it
    int                     m_vpartLook[(int)HudStylePart::Count];          // what the player chose

	// #294 - Turkey
	TRef<ModifiableNumber>		m_pnumberChatLinesDesired;
	TRef<ModifiableNumber>		m_pnumberChatLines;
	int							m_cOldChatLinesMost = c_cChatLinesOldMax;	// see LimitOldChat
	TRef<WrapNumber>			m_pwrapNumberChatLines;

    TRef<ModifiableNumber>        m_pchatSize;
    TRef<WrapNumber>              m_pwrapChatSize;

    TRef<ModifiableNumber>        m_pchatWidth;
    TRef<WrapNumber>              m_pwrapChatWidth;


    //
    // exports
    //

    TRef<ModifiableNumber>     m_pplayerThrottle;
    TRef<ModifiableColorValue> m_pcolorHUD;
    TRef<ModifiableColorValue> m_pcolorHUDshadows;
    TRef<ModifiableColorValue> m_pcolorTargetHUD;

    TRef<ModifiableNumber>     m_pnumSFXGain;
    TRef<ModifiableNumber>     m_pnumMusicGain;
    TRef<ModifiableNumber>     m_pnumVoiceOverGain;

    //
    // Screens
    //

    TRef<UiEngine>       m_pUiEngine;
    TRef<Image>          m_pimageScreen;
    TRef<Screen>         m_pscreen;
    ScreenID             m_screen;
	TRef<MatrixTransform2> m_pMatrixTransformScreen;

    // The game setup over a waiting room. The screen is null while it isn't open. The mission is kept once made, as the screen's
    // lists point into it, so it is declared first and goes last.
    std::unique_ptr<MissionInfo> m_pmissionSetup;
    TRef<Image>            m_pimageSetup;
    TRef<Screen>           m_pscreenSetup;
    TRef<MatrixTransform2> m_pMatrixTransformSetup;
    ScreenID               m_screenSetup = ScreenIDCombat;
    ScreenID               m_screenSetupNext = ScreenIDCombat;  // asked for, or ScreenIDCombat if nothing is
    bool                   m_bCloseSetup = false;
    bool                   m_bMakingSetup = false;
    bool                   m_bUnsavedTold = false; // the server knows that Game setup has changes it doesn't have
    bool                   m_bSetupInHangar = false;            // it is a panel there instead of a screen over the game
    TRef<ChatListPane>     m_pchatListPaneBehindSetup;
    int                    m_nSetupRevision = 0;                // what m_pmissionSetup was last made from
    int                    m_nSetupMembers = 0;
    FMD_S_MISSIONDEF       m_defSetup;

    //
    // Lighting
    //

    Color            m_color;
    Color            m_colorAlt;
    float            m_ambientLevel;
    float            m_ambientLevelBidirectional;
    bool             m_bLiveBaseLight = false;  // the live base shows, with more light on the dark sides

    //
    // The scene
    //

    TRef<Camera>           m_pcamera;
    TRef<Camera>           m_pcameraPosters;
    TRef<Camera>           m_pcameraCockpit;    // in the ship, at the pilot's eye
    //TRef<Camera>           m_pcameraTurret;

    TRef<Viewport>         m_pviewport;
    TRef<Viewport>         m_pviewportPosters;
    TRef<Viewport>         m_pviewportStars;
    //TRef<Viewport>         m_pviewportTurret;

    CameraControl          m_cameraControl;

    TRef<JoystickImage>    m_pjoystickImage;

    TRef<Geo>        m_pgeoDebris;
    TRef<WrapGeo>          m_pwrapGeoDebris;
	TRef<ModifiableNumber> m_debrisDensity; //LANS
    //TRef<Geo>              m_pgeoTurret;
    //TRef<MatrixTransform>  m_pmtTurret;
    TRef<WrapGeo>          m_pgeoScene;

    TRef<GeoImage>         m_pimageScene;
    TRef<WrapGeo>          m_pwrapGeoCockpit;
    TRef<GeoImage>         m_pimageCockpit;
    TRef<WrapImage>        m_pwrapImageCockpit; // empty except in the cockpit view
    TRef<Geo>              m_pgeoCockpit;       // for m_strCockpitModel, NULL if that ship has none
    ZString                m_strCockpitModel;
    TRef<StarImage>        m_pimageStars;
    TRef<GeoImage>         m_pimageEnvironment;
    //TRef<GeoImage>         m_pimageTurret;
    TRef<LensFlareImage>   m_pimageLensFlare;
    TRef<Image>            m_pimageBlack;
    TRef<WrapImage>        m_pwrapImageStars;
    TRef<WrapImage>        m_pwrapImageLensFlare;
    TRef<WrapImage>        m_pwrapImageScene;
    TRef<WrapImage>        m_pwrapImagePosters;
    TRef<WrapImage>        m_pwrapImageEnvironment;
    //TRef<WrapImage>        m_pwrapImageTurret;
    TRef<WrapImage>        m_pwrapImagePostersInside;
    TRef<WrapImage>        m_pwrapImageHudGroup;
    TRef<WrapImage>        m_pwrapImageComm;
    TRef<WrapImage>        m_pwrapImageRadar;
    TRef<WrapImage>        m_pwrapImageConsole;
    TRef<WrapImage>        m_pwrapImageHelp;
    TRef<WrapImage>        m_pwrapImageTop;
    TRef<MatchCount>       m_pmatchCount;
    TRef<ConsoleImage>     m_pconsoleImage;
    TRef<RadarImage>       m_pradarImage;
    TRef<MuzzleFlareImage> m_pmuzzleFlareImage;
    TRef<WrapImage>        m_pwrapImageBackdrop;
    TRef<GroupImage>       m_pgroupImage;
    TRef<GroupImage>       m_pgroupImage3D;
    TRef<GroupImage>       m_pgroupImageGame;
    TRef<GroupImage>       m_pgroupImageHUD;

    //
    // camera stuff
    //

    CameraMode          m_cm;
    CameraMode          m_cmOld;
    CameraMode          m_cmPreviousCommand;
    bool                m_bPreferChaseView;
    Time                m_timeOverrideStop;
    Time                m_timeRejectQueuedCommand;
    //Time                m_timeAutopilotWarning;
    bool                m_bUseOverridePosition;
    Vector              m_positionOverrideTarget;
    Vector              m_positionCommandView;
    Vector              m_displacementCommandView;
    TRef<ImissileIGC>   m_pmissileLast;
    Orientation         m_orientationExternalCamera;
    float               m_distanceExternalCamera;
    float               m_distanceCommandCamera;
    float               m_rollCommandCamera;
    CommandTurn         m_turnCommand;
    bool                m_bTurningCommand = false;
    Point               m_pointTurnFrom = Point(0.0f, 0.0f);
    // What the player did to the view of the sector that shows, see KeepSectorView
    SectorViews         m_sectorViews;
    MapPull             m_mapPull;
    Time                m_timePullHeld;             // the button for it was down then
    bool                m_bViewMoved = false;       // since it was kept last
    bool                m_bViewPlaced = false;      // it isn't where it started
    bool                m_bViewWhole = false;       // "Whole sector" in the command view, and nothing since
    bool                m_bFreeCamera = false;
    int                 m_idFollowed = -1;
    int                 m_idStartsWhole = -1;       // the sector of the base that we came to, which starts with all of it
    bool                m_bEnableDisplacementCommandView;
    int                 m_suicideCount;
    Time                m_suicideTime;
    bool                m_bCommandGrid;
    bool                m_bTrackCommandView;
    int                 m_radarCockpit;
    int                 m_radarCommand;

    //
    // Pane stuff
    //

    ViewMode            m_viewmode;
    OverlayMask         m_voverlaymask[c_cViewModes];
    bool                m_bOverlaysChanged;
	bool				m_bShowSectorMapPane;
	bool				m_bShowInventoryPane;
    unsigned            m_freshPanels = 0;


    //
    // chase view stuff
    //

    #define ARRAY_OF_SAMPLES_SIZE  4092 // BT - 8/17 - Was 128. Fixing sample under-run issues. Dx9 takes way more samples than Dx7 did, especially when zoomed out. 
    struct  TurnRateSample
    {
        float   fTurnRate[3];
        Time    time;
    };
    TurnRateSample      m_turnRateSamples[ARRAY_OF_SAMPLES_SIZE];
    int                 m_turnRateSampleIndex;

    //
    // LOD
    //

    TRef<ScrollPane>          m_pscrollPane;
    TRef<IIntegerEventSource> m_peventLOD;
    TRef<Image>               m_pimageLOD;
    TRef<WrapImage>           m_pwrapImageLOD;

    //
    // Menus
    //

    TRef<IMenu>                m_pmenu;
    bool                       m_bOldControlsLooked = false; // for the keys of an older Allegiance, once at each start
    TRef<IMenuCommandSink>     m_pmenuCommandSink;
    TRef<ISubmenuEventSink>    m_psubmenuEventSink;
    TRef<IIntegerEventSink>    m_pintegerEventSink;
    TRef<IKeyboardInput>       m_pkeyboardInput;
    TRef<IClientEventSink>     m_pClientEventSink;
    TRef<IClientEventSource>   m_pClientEventSource;

    TRef<IMenuItem>            m_pitemTogglePosters;
    TRef<IMenuItem>            m_pitemToggleDebris;
    TRef<IMenuItem>            m_pitemToggleStars;
    TRef<IMenuItem>            m_pitemToggleEnvironment;
    TRef<IMenuItem>			   m_pitemToggleUseOldUi;
    TRef<IMenuItem>			   m_pitemToggleNewBaseUi;
    TRef<IMenuItem>			   m_pitemToggleModernMap;
    TRef<IMenuItem>			   m_pitemToggleModernChatAndMap;
    TRef<IMenuItem>			   m_pitemToggleModernMarkerColors;
    TRef<IMenuItem>			   m_pitemToggleModernParts;
    TRef<IMenuItem>			   m_pitemToggleModernShips;
    TRef<IMenuItem>			   m_pitemToggleModernBuy;
    TRef<IMenuItem>			   m_pitemToggleModernTeams;
    TRef<IMenuItem>			   m_pitemToggleOriginalColors;
    TRef<IMenuItem>			   m_pitemToggleLiveBase;
    TRef<IMenuItem>			   m_pitemToggleShowJoystickIndicator;
    TRef<IMenuItem>            m_pitemToggleRoundRadar;
    TRef<IMenuItem>            m_pitemToggleLinearControls;
    TRef<IMenuItem>            m_pitemToggleLargeDeadZone;
    TRef<IMenuItem>            m_pitemToggleVirtualJoystick;
    TRef<IMenuItem>            m_pitemToggleFlipY;
    //Imago 7/10
    TRef<IMenuItem>            m_pitemToggleEnableFeedback; //moved around & fixed up 7/10 #187
	TRef<IMenuItem>            m_pitemToggleFFAutoCenter; 
	TRef<IMenuItem>            m_pitemToggleFFGainUp; 
	TRef<IMenuItem>            m_pitemToggleFFGainDown;
	// 8/10 #215
	TRef<IMenuItem>            m_pitemToggleMouseSensUp;
	TRef<IMenuItem>            m_pitemToggleMouseSensDown;
	TRef<IMenuItem>            m_pitemToggleMouseAccel;
	TRef<IMenuItem>            m_pitemToggleWheelDelay; //Spunky #282
	 //
    TRef<IMenuItem>            m_pitemToggleStrobes;
    TRef<IMenuItem>            m_pitemToggleTrails;
    TRef<IMenuItem>            m_pitemToggleBounds;
    TRef<IMenuItem>            m_pitemToggleTransparentObjects;
    TRef<IMenuItem>            m_pitemToggleSmoke;
    TRef<IMenuItem>            m_pitemToggleLensFlare;
    TRef<IMenuItem>            m_pitemToggleBidirectionalLighting;
    TRef<IMenuItem>            m_pitemToggleChatHistoryHUD;
    TRef<IMenuItem>            m_pitemToggleCenterHUD;
    TRef<IMenuItem>            m_pitemToggleTargetHUD;
    TRef<IMenuItem>            m_pitemStyleHUD;
    TRef<IMenuItem>            m_pitemToggleCensorChats;
    TRef<IMenuItem>            m_pitemToggleStickyChase;
    TRef<IMenuItem>            m_pitemToggleContributeLoot;
    TRef<IMenuItem>            m_pitemToggleLootSettingPlace;
    TRef<IMenuItem>            m_pitemFilterChatsToAll;
    TRef<IMenuItem>            m_pitemFilterQuickComms;
    TRef<IMenuItem>            m_pitemFilterLobbyChats;
	TRef<IMenuItem>			   m_pitemIncreaseChatLines;	// #294 - Turkey
	TRef<IMenuItem>			   m_pitemReduceChatLines;		// #294 - Turkey
    TRef<IMenuItem>            m_pitemCycleChatSize;
    TRef<IMenuItem>            m_pitemReduceChatFontSize;
    TRef<IMenuItem>            m_pitemSoundQuality;
    TRef<IMenuItem>            m_pitemToggleSoundHardware;
    TRef<IMenuItem>            m_pitemToggleDSound8Usage;
    TRef<IMenuItem>            m_pitemToggleMusic;
    TRef<IMenuItem>            m_pitemMusicVolumeUp;
    TRef<IMenuItem>            m_pitemMusicVolumeDown;
    TRef<IMenuItem>            m_pitemSFXVolumeUp;
    TRef<IMenuItem>            m_pitemSFXVolumeDown;
    TRef<IMenuItem>            m_pitemVoiceOverVolumeUp;
    TRef<IMenuItem>            m_pitemVoiceOverVolumeDown;
    TRef<IMenuItem>            m_pitemMaxTextureSize;		// yp Your_Persona August 2 2006 : MaxTextureSize Patch
    /* pkk May 6th: Disabled bandwidth patch
    TRef<IMenuItem>            m_pitemToggleBandwidth; // w0dk4 June 2007: Bandwith Patch*/
    TRef<IMenuItem>            m_pitemMuteFilter;			//TheBored 30-JUL-07: Filter Unknown Chat patch
    TRef<IMenuItem>            m_pitemFilterUnknownChats;	//TheBored 30-JUL-07: Filter Unknown Chat patch
	//imago added -- 6/29/09
	TRef<IMenuItem>            m_pitemMip;
	TRef<IMenuItem>            m_pitemPack;
	TRef<IMenuItem>            m_pitemAA;
	TRef<IMenuItem>            m_pitemVsync;

    bool                       m_bLensFlare;
    bool                       m_bMusic;
    bool                       m_bRoundRadar;

    bool                       m_bShowJoystickIndicator;

    //
    // CommandView
    //

    TRef<CommandGeo>    m_pCommandGeo;
    TRef<VisibleGeo>    m_pCommandVisibleGeo;

    //
    // UI stuff
    //

    int             m_nLastCountdown;
    TRef<IMessageBox> m_pmessageBoxLockdown;

	//
	//	ContextMenu data
	//
	PlayerInfo * contextPlayerInfo;

    //
    // Sound support
    //

    TRef<ISoundEngine>              m_pSoundEngine;
    TVector<TRef<ISoundTemplate> >  m_vSoundMap;
    ISoundEngine::Quality           m_soundquality;
    bool                            m_bEnableSoundHardware;
	bool                            m_bUseDSound8;
    TRef<ISoundMutex>               m_psoundmutexSal;
    TRef<ISoundMutex>               m_psoundmutexVO;

    //
    // VT members.
    //

    DWORD m_cVTVersion;
    HWND  m_hwndVTEdit;

    std::map<std::string, TRef<Image>> m_pointers;          // by the names in cursor.mdl
    TRef<SimpleModifiableValue<bool>> m_pUseOldUi;          // false for the newer home screen, the next time it is made
    bool                              m_bOldHomeMade;       // the home screen made last is the classic one
    bool                              m_bHomeChangeAsked;   // make the home screen again at the next frame, see UpdateHomeScreen
    bool                              m_bMakingHomeAgain;   // and now it is being made
    TRef<SimpleModifiableValue<bool>> m_pUseOldBaseUi;      // false for the new screens at base
    bool                              m_bNewHangar;         // the hangar opened last is the new one
    bool                              m_bNewLoadout;        // the same for the loadout
    TRef<SimpleModifiableValue<bool>> m_pContributeLoot;    // the cash we bring home goes to our commander
    TRef<SimpleModifiableValue<bool>> m_pLootSettingInHangar; // the new hangar has that setting too, and not only the menu
    TRef<SimpleModifiableValue<bool>> m_pModernSectorMap;   // the new hangar draws its own sector map
    TRef<SimpleModifiableValue<bool>> m_pModernChatAndMap;  // the Modern flying screen has its chat bottom left and its map top right
    TRef<SimpleModifiableValue<bool>> m_pModernMarkerColors; // the radar shows friends in cyan and enemies in pink, in every style
    TRef<SimpleModifiableValue<bool>> m_pModernPartPictures; // the new loadout shows the cyan ones
    TRef<SimpleModifiableValue<bool>> m_pModernShipList;    // it lists the locked ships too
    TRef<SimpleModifiableValue<bool>> m_pModernBuyButton;   // its Buy button says "Ask your team for $N"
    TRef<SimpleModifiableValue<bool>> m_pModernTeamButtons; // the team screen has two named buttons instead of Balance / Flush
    TRef<SimpleModifiableValue<bool>> m_pOriginalColors;    // the new screens have the colors of the original game instead of cyan
    TRef<SimpleModifiableValue<bool>> m_pClassicEscapeMenu; // the Escape key opens the classic menu over the new screens too
    TRef<SimpleModifiableValue<bool>> m_pLiveBase;          // the new hangar shows the sector outside behind it
    bool                              m_bLiveBase;          // the new hangar opened last does
    bool                              m_bHangarInLiveBase;  // the player wants the hangar instead until they launch
    TRef<SimpleModifiableValue<bool>> m_pOtherSectors;      // see ShowsOtherSectors
    TRef<IMenuItem>                   m_pitemToggleOtherSectors;
    TRef<SimpleModifiableValue<bool>> m_pRadarIn3D;         // see ShowsRadarIn3D
    TRef<IMenuItem>                   m_pitemToggleRadarIn3D;
    bool                              m_bMapAtLook = false; // see IsMapAtLook
    float                             m_distanceWholeScene = 0.0f;  // that shows all of the sector we look at in flight
    Vector                            m_positionWholeScene = Vector::GetZero();     // for m_positionCommandView then
    Point                             m_sizeWholeScene = Point(0, 0);               // in a picture of this size
    float                             m_distanceBeforeLook = 0.0f;  // the zoom over our own sector. 0 while we don't look at another one
    bool                              m_bLiveBaseFailed;    // its script did, so don't try again until the next docking
    bool                              m_bDropView;          // at the next frame, see KeepsBaseScreen
    TRef<SimpleModifiableValue<ZString>> m_pHangarPlace;    // what is in the ship's place without the live base, see hangarview.h
    TRef<LiveWindow>                  m_pliveWindow;
    bool                              m_bLiveWindow = false; // the new hangar opened last has it
    StationID                         m_idStationInCommand; // the base we were in when the command view opened, or NA
    // The view of the whole sector in base (LiveViewFit in livebaserules.h). It is in the middle between the panels until the player moves
    // it, and zooming in goes to our base.
    bool                              m_bLiveViewWhole = true;
    float                             m_distanceLiveView = 0.0f;    // that shows all of it, at the last frame
    float                             m_shareLiveView = 1.0f;       // GetLiveViewShare, as long as it is in the middle
    float                             m_liveDoorSpace = 0.0f;       // row and hint above Launch, in design pixels
    float                             m_shareLivePanel = 0.0f;      // how far it has made room for the investments or the teams
    float                             m_distanceBeforeBase = s_fCommandViewDistanceDefault; // of the command view in flight, which comes back
    float                             m_rollBeforeBase = 0.0f;
    TRef<WrapImage>                   m_pwrapImageLiveSector;
    TRef<Image>                       m_pimageLiveView;     // that behind the screen of the live base
    TRef<Image>                       m_pimageInLiveView;   // that screen
    bool                              m_bColorsChanged;     // load their scripts again at the next frame, see UpdateColors

    //
    // Input
    //

    TRef<TrekInput> m_ptrekInput;
    bool            m_bEnableVirtualJoystick;

    // Free look, see UpdateFreeLook
    bool            m_bFreeLook;            // held
    bool            m_bLookMoved;           // the mouse has moved since, so this is more than a click
    bool            m_bLookSteering;        // the mouse steers when it doesn't look around
    bool            m_bLookEngineMouse;     // read from m_pmouse, not from the Windows cursor
    Point           m_pointLookStart;       // where the mouse was, and goes back to
    Point           m_pointLookFrom;        // where the next movement is counted from
    float           m_yawLook;              // to the right, in radians
    float           m_pitchLook;            // up
    float           m_secondsLookGlide;     // left until straight ahead, after letting go
    float           m_yawLookReleased;
    float           m_pitchLookReleased;

    // Your ship while you look at a sector, see UpdateLook
    LookControls     m_lookControls;
    bool             m_bShipViews = false;              // "Debug.ShipViews": the look at another sector in F3 has the four views and the warning
    LookSharing      m_lookSharingAway = lookKeysFly;   // "LookControls": the way for that
    LookSharing      m_lookSharing = lookAsToday;       // "Debug.LookControls": the way for every F3, instead of that one
    bool             m_bLookInOwnSector = false;        // "Debug.LookInOwnSector": F3 is such a look too
    bool             m_bMapInWindow = false;            // your ship is on the full screen, and the sector in the window
    SectorID         m_idSectorInWindow = NA;           // the one that m_positionCommandView is for then
    bool             m_bSwapsLook = false;              // SwapLook changes the view mode, and that doesn't end the look
    int              m_shipView = c_shipViewAtFirst;    // which of the four the player chose
    TRef<SecondView>          m_psecondView;
    ShipViewLayout            m_lookLayout;             // of this frame. Its second picture is empty if there is only one
    TRef<ModifiableRectValue> m_prectHalf;              // where the large picture goes side by side
    TRef<WrapImage>           m_pwrapImageLarge;        // cuts it off there
    bool                      m_bHalfLarge = false;
    ShipWarningWatch          m_shipWarning;
    double                    m_secondsHit = -1.0e9;    // when somebody last hit our ship, by the clock of the frames

    bool            m_bFlipY;
    bool            m_bEnableFeedback;
    bool            m_bLinearControls;

    AsteroidAbilityBitMask          m_aabmInvest;
    AsteroidAbilityBitMask          m_aabmCommand;

public:

    bool      OnActivateApp(bool bActive) override {
        bool result = EngineWindow::OnActivateApp(bActive);
        //Imago 1/20 added below if.  makes no sense but it fixes a controls loss when alt+tabbing bug
        //Student 6/25/2023 - check if m_ptrekInput is null
        if (bActive && m_ptrekInput)
            m_ptrekInput->SetFocus(false);
        //end imago
        UpdateMouseEnabled();
        return result;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Animated Image cache
    //
    //////////////////////////////////////////////////////////////////////////////

protected:
    TMap<ZString, TRef<AnimatedImage> > m_mapAnimatedImages;

public:
    TRef<AnimatedImage> LoadAnimatedImage(Number* ptime, const ZString& str)
    {
        TRef<AnimatedImage> pimage;

        if (m_mapAnimatedImages.Find(str, pimage)) {
            return new AnimatedImage(ptime, pimage);
        } else {
            TRef<Surface> psurface = GetModeler()->LoadSurface(str, true);

            if (psurface == NULL) {
                return NULL;
            }

            pimage = new AnimatedImage(ptime, psurface);

            m_mapAnimatedImages.Set(str, pimage);

            return pimage;
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    class GameStateCloseSink : public IEventSink {
    public:
        TrekWindowImpl*    m_pwindow;
        TRef<IEventSource> m_pevent;

        GameStateCloseSink(TrekWindowImpl* pwindow, IEventSource* pevent) :
            m_pwindow(pwindow),
            m_pevent(pevent)
        {
            m_pevent->AddSink(this);
        }

        void Terminate()
        {
            m_pevent->RemoveSink(this);
        }

        bool OnEvent(IEventSource* pevent)
        {
            m_pwindow->OnGameStateClose();
            return true;
        }
    };

    TRef<GameStateContainer> m_pgsc;
    TRef<GameStateCloseSink> m_pgameStateCloseSink;

    TRef<StringPane>         m_pstringPaneConquest;
    TRef<StringPane>         m_pstringPaneTerritory;
    TRef<StringPane>         m_pstringPaneDeathMatch;
    TRef<StringPane>         m_pstringPaneCountdown;
    TRef<StringPane>         m_pstringPaneProsperity;
    TRef<StringPane>         m_pstringPaneArtifacts;
    TRef<StringPane>         m_pstringPaneFlags;

    TRef<StringGridImage>    m_pstringGridImageConquest;
    TRef<StringGridImage>    m_pstringGridImageTerritory;
    TRef<StringGridImage>    m_pstringGridImageDeathMatch;
    TRef<StringGridImage>    m_pstringGridImageProsperity;
    TRef<StringGridImage>    m_pstringGridImageArtifacts;
    TRef<StringGridImage>    m_pstringGridImageFlags;

    void OnGameStateClose()
    {
        TurnOffOverlayFlags(ofGameState);
    }

    void InitializeGameStateContainer()
    {
        m_pgsc = m_pconsoleImage->GetGameStateContainer();
        m_pgameStateCloseSink =
            new GameStateCloseSink(
                this,
                m_pgsc->GetCloseEvent()
            );

        //
        // Add a game state tile for each winning condition
        // artifacts, deathmatch, prosperity, countdown
        //

        //
        // Conquest grid
        //

        const MissionParams* pmp = trekClient.m_pCoreIGC->GetMissionParams();

        if (pmp->IsConquestGame()) {
            m_pstringGridImageConquest = CreateStringGridImage(3, 2, m_pgsc->GetFont());

            TRef<Pane> ppaneGrid = new AnimatedImagePane(m_pstringGridImageConquest);

            m_pstringPaneConquest = m_pgsc->AddGameStateTile("wctitleconquestbmp", ppaneGrid);
            m_pstringPaneConquest->SetFont(TrekResources::SmallFont());
            m_pstringPaneConquest->SetTextColor(Color::White());

            if (pmp->GetConquestPercentage() == 100) {
                m_pstringPaneConquest->SetString("1st team to own all of the starbases wins");
            } else {
                m_pstringPaneConquest->SetString(
                    "1st team to own " + ZString(pmp->GetConquestPercentage()) + "% of the starbases wins"
                );
            }
        } else {
            m_pstringGridImageConquest = NULL;
        }

        if (pmp->IsTerritoryGame()) {
            m_pstringGridImageTerritory = CreateStringGridImage(3, 2, m_pgsc->GetFont());

            TRef<Pane> ppaneGrid = new AnimatedImagePane(m_pstringGridImageTerritory);

            m_pstringPaneTerritory = m_pgsc->AddGameStateTile("wctitleterritorybmp", ppaneGrid);  //NYI need new artwork
            m_pstringPaneTerritory->SetFont(TrekResources::SmallFont());
            m_pstringPaneTerritory->SetTextColor(Color::White());

            m_pstringPaneTerritory->SetString(
                "1st team to own " + ZString((50 + trekClient.m_pCoreIGC->GetClusters()->n() *
                                                   pmp->GetTerritoryPercentage()) / 100) + " sectors wins"
            );
        } else {
            m_pstringGridImageTerritory = NULL;
        }


        if (pmp->IsProsperityGame()) {
            m_pstringGridImageProsperity = CreateStringGridImage(3, 2, m_pgsc->GetFont());

            TRef<Pane> ppaneGrid = new AnimatedImagePane(m_pstringGridImageProsperity);

            m_pstringPaneProsperity = m_pgsc->AddGameStateTile("wctitleprosperitybmp", ppaneGrid);
            m_pstringPaneProsperity->SetFont(TrekResources::SmallFont());
            m_pstringPaneProsperity->SetTextColor(Color::White());
            m_pstringPaneProsperity->SetString(
                "First team to purchase reinforcements wins"
            );
        } else {
            m_pstringGridImageProsperity = NULL;
        }

        if (pmp->IsArtifactsGame()) {
            m_pstringGridImageArtifacts = CreateStringGridImage(3, 2, m_pgsc->GetFont());

            TRef<Pane> ppaneGrid = new AnimatedImagePane(m_pstringGridImageArtifacts);

            m_pstringPaneArtifacts = m_pgsc->AddGameStateTile("wctitleartifactsbmp", ppaneGrid);
            m_pstringPaneArtifacts->SetFont(TrekResources::SmallFont());
            m_pstringPaneArtifacts->SetTextColor(Color::White());
            m_pstringPaneArtifacts->SetString(
                "First team to own " + ZString(pmp->nGoalArtifactsCount) + " artifacts wins"
            );
        } else {
            m_pstringGridImageArtifacts = NULL;
        }

        if (pmp->IsFlagsGame()) {
            m_pstringGridImageFlags = CreateStringGridImage(3, 2, m_pgsc->GetFont());

            TRef<Pane> ppaneGrid = new AnimatedImagePane(m_pstringGridImageFlags);

            m_pstringPaneFlags = m_pgsc->AddGameStateTile("wctitlecapturebmp", ppaneGrid);
            m_pstringPaneFlags->SetFont(TrekResources::SmallFont());
            m_pstringPaneFlags->SetTextColor(Color::White());
            m_pstringPaneFlags->SetString(
                "First team to capture " + ZString(pmp->nGoalFlagsCount) + " flags wins"
            );
        } else {
            m_pstringGridImageFlags = NULL;
        }

        {
            m_pstringGridImageDeathMatch = CreateStringGridImage(5, 4, m_pgsc->GetFont());

            TRef<Pane> ppaneGrid = new AnimatedImagePane(m_pstringGridImageDeathMatch);

            m_pstringPaneDeathMatch = m_pgsc->AddGameStateTile(pmp->IsDeathMatchGame()
                                                               ? "wctitledeathmatchbmp"
                                                               : "wctitledeathsbmp",
                                                               ppaneGrid);
            m_pstringPaneDeathMatch->SetFont(TrekResources::SmallFont());
            m_pstringPaneDeathMatch->SetTextColor(Color::White());

            m_pstringPaneDeathMatch->SetString(pmp->IsDeathMatchGame()
                                               ? "1st team to kill " + ZString(pmp->GetDeathMatchKillLimit()) + " ships wins"
                                               : "");
        }
        UpdateGameStateContainer();
    }

    void TerminateGameStateContainer()
    {
        m_pgsc                = NULL;

        if (m_pgameStateCloseSink) {
            m_pgameStateCloseSink->Terminate();
            m_pgameStateCloseSink = NULL;
        }

        m_pstringPaneConquest   = NULL;
        m_pstringPaneTerritory  = NULL;
        m_pstringPaneDeathMatch = NULL;
        m_pstringPaneCountdown  = NULL;
        m_pstringPaneProsperity = NULL;
        m_pstringPaneArtifacts  = NULL;
        m_pstringPaneFlags  = NULL;

        m_pstringGridImageConquest   = NULL;
        m_pstringGridImageTerritory  = NULL;
        m_pstringGridImageDeathMatch = NULL;
        m_pstringGridImageProsperity = NULL;
        m_pstringGridImageArtifacts  = NULL;
        m_pstringGridImageFlags  = NULL;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    class WinConditionInfo {
    public:
        virtual void FillLine(StringGridImage* pgrid, int row, IsideIGC* pside) = 0;
        virtual void ClearLine(StringGridImage* pgrid, int row)                 = 0;
        virtual bool Greater(IsideIGC* pside1, IsideIGC* pside2)                = 0;
    };

    class WinConditionInfo3 : public WinConditionInfo {
    public:
        void ClearLine(StringGridImage* pgrid, int row)
        {
            pgrid->SetString(row, 2, ZString());
        }
    };

    class WinConditionInfo4 : public WinConditionInfo {
    public:
        void ClearLine(StringGridImage* pgrid, int row)
        {
            pgrid->SetString(row, 2, ZString());
            pgrid->SetString(row, 3, ZString());
        }
    };

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    class ShipWinConditionInfo {
    public:
        virtual void FillLine(StringGridImage* pgrid, int row, IshipIGC* pship) {}
        virtual bool Greater(IshipIGC* pship1, IshipIGC* pship2)                { return false; }
        virtual bool AnyInfo()                                                  { return false; }
        virtual void ClearLine(StringGridImage* pgrid, int row)                 {}
    };

    static ShipWinConditionInfo s_shipWinConditionInfo;

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    class ConquestWinConditionInfo : public WinConditionInfo3 {
    public:
        void FillLine(StringGridImage* pgrid, int row, IsideIGC* pside)
        {
            pgrid->SetString(
                row,
                2,
                ZString(pside->GetConquestPercent()) + "% owned"
            );
        }

        bool Greater(IsideIGC* pside1, IsideIGC* pside2)
        {
            return pside1->GetConquestPercent() > pside2->GetConquestPercent();
        }

    };

    static ConquestWinConditionInfo s_conquestWinConditionInfo;

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    class TerritoryWinConditionInfo : public WinConditionInfo3 {
    public:
        void FillLine(StringGridImage* pgrid, int row, IsideIGC* pside)
        {
            unsigned char   c = pside->GetTerritoryCount();
            pgrid->SetString(
                row,
                2,
                ZString(c) + ((c == 1) ? " sector owned" : " sectors owned")
            );
        }

        bool Greater(IsideIGC* pside1, IsideIGC* pside2)
        {
            return pside1->GetTerritoryCount() > pside2->GetTerritoryCount();
        }

    };

    static TerritoryWinConditionInfo s_territoryWinConditionInfo;

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    class DeathMatchWinConditionInfo : public WinConditionInfo4 {
    public:
        void FillLine(StringGridImage* pgrid, int row, IsideIGC* pside)
        {
            pgrid->SetString(row, 2, ZString(pside->GetKills() ) + " kills" );
            pgrid->SetString(row, 3, ZString(pside->GetEjections()) + " ejects");
            pgrid->SetString(row, 4, ZString(pside->GetDeaths()) + " deaths");
        }

        bool Greater(IsideIGC* pside1, IsideIGC* pside2)
        {
            if (pside1->GetKills() == pside2->GetKills()) {
                return pside1->GetDeaths() < pside2->GetDeaths();
            } else {
                return pside1->GetKills() > pside2->GetKills();
            }
        }
    };

    class DeathMatchShipWinConditionInfo : public ShipWinConditionInfo {
    public:
        void FillLine(StringGridImage* pgrid, int row, IshipIGC* pship)
        {
            pgrid->SetString(row, 2, ZString(pship->GetKills() ) + " kills" );
            pgrid->SetString(row, 3, ZString(pship->GetEjections()) + " ejects");
            pgrid->SetString(row, 4, ZString(pship->GetDeaths()) + " deaths");
        }
        virtual void ClearLine(StringGridImage* pgrid, int row)
        {
            pgrid->SetString(row, 2, ZString());
            pgrid->SetString(row, 3, ZString());
            pgrid->SetString(row, 4, ZString());
        }

        bool Greater(IshipIGC* pship1, IshipIGC* pship2)
        {
            if (pship1->GetKills() == pship2->GetKills()) {
                return pship1->GetDeaths() < pship2->GetDeaths();
            } else {
                return pship1->GetKills() > pship2->GetKills();
            }
        }

        bool AnyInfo() { return true; }
    };

    static DeathMatchWinConditionInfo     s_deathMatchWinConditionInfo;
    static DeathMatchShipWinConditionInfo s_deathMatchShipWinConditionInfo;

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    class ProsperityWinConditionInfo : public WinConditionInfo3 {
    public:
        void FillLine(StringGridImage* pgrid, int row, IsideIGC* pside)
        {
            int prosperity = 0; //Actually get from the status of the prosperity project

            BucketLinkIGC* pbl = pside->GetBuckets()->last();
            if (pbl)
            {
                IbuyableIGC* pbuyable = pbl->data()->GetBuyable();
                if ((pbuyable->GetObjectType() == OT_development) &&
                    (pbuyable->GetObjectID() == c_didTeamMoney))
                {
                    prosperity = pbl->data()->GetPercentComplete();
                }
            }

            pgrid->SetString(
                row,
                2,
                ZString(prosperity) + "% invested"
            );
        }

        bool Greater(IsideIGC* pside1, IsideIGC* pside2)
        {
            return false;
            //return pside1->GetProsperityPercent() > pside2->GetProsperityPercent();
        }

    };

    static ProsperityWinConditionInfo s_prosperityWinConditionInfo;

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    class ArtifactsWinConditionInfo : public WinConditionInfo3 {
    public:
        void FillLine(StringGridImage* pgrid, int row, IsideIGC* pside)
        {
            pgrid->SetString(
                row,
                2,
                ZString(pside->GetArtifacts()) + " owned"
            );
        }

        bool Greater(IsideIGC* pside1, IsideIGC* pside2)
        {
            return pside1->GetArtifacts() > pside2->GetArtifacts();
        }

    };

    static ArtifactsWinConditionInfo s_artifactsWinConditionInfo;

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    class FlagsWinConditionInfo : public WinConditionInfo3 {
    public:
        void FillLine(StringGridImage* pgrid, int row, IsideIGC* pside)
        {
            pgrid->SetString(
                row,
                2,
                ZString(pside->GetFlags()) + " captured"
            );
        }

        bool Greater(IsideIGC* pside1, IsideIGC* pside2)
        {
            return pside1->GetFlags() > pside2->GetFlags();
        }

    };

    static FlagsWinConditionInfo s_flagsWinConditionInfo;

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    void FillWinCondition(
        WinConditionInfo&     info,
        ShipWinConditionInfo& shipInfo,
        StringGridImage*      pgrid
    ) {
        // top team
        // my team
        // top player
        // me

        static const ZString    c_rank[c_cSidesMax] = { "#1", "#2", "#3", "#4", "#5", "#6" };
        static const ZString    c_pound("#");

        IsideIGC* psideMe = trekClient.GetSide();
        IshipIGC* pshipMe = trekClient.GetShip();

        //
        // Figure out the top side and my rank
        //

        {
            IsideIGC* psideTop = NULL;
            int       myRank   = 1;

            for (SideLinkIGC* psl = trekClient.m_pCoreIGC->GetSides()->first();
                 (psl != NULL);
                 psl = psl->next())
            {
                IsideIGC* pside = psl->data();

                if (pside != psideMe)
                {
                    if ((psideTop == NULL) || info.Greater(pside, psideTop))
                        psideTop = pside;

                    if (info.Greater(pside, psideMe))
                        myRank++;
                }
            }
            assert (psideTop != NULL);

            if (myRank == 1)
            {
                //Player side is the top rank
                pgrid->SetString(0, 0, c_rank[0]);
                pgrid->SetString(0, 1, CensorBadWords(psideMe->GetName()));
                pgrid->SetColor(0, GetTeamColor(psideMe));
                info.FillLine(pgrid, 0, psideMe);

                pgrid->SetString(1, 0, c_rank[1]);
                pgrid->SetString(1, 1, CensorBadWords(psideTop->GetName()));
                pgrid->SetColor(1, GetTeamColor(psideTop));
                info.FillLine(pgrid, 1, psideTop);
            }
            else
            {
                //Another side is the top rank
                pgrid->SetString(0, 0, c_rank[0]);
                pgrid->SetString(0, 1, CensorBadWords(psideTop->GetName()));
                pgrid->SetColor(0, GetTeamColor(psideTop));
                info.FillLine(pgrid, 0, psideTop);

                pgrid->SetString(1, 0, c_rank[myRank - 1]);
                pgrid->SetString(1, 1, CensorBadWords(psideMe->GetName()));
                pgrid->SetColor(1, GetTeamColor(psideMe));
                info.FillLine(pgrid, 1, psideMe);
            }
        }

        //
        // Figure out the top ship and my rank
        //

        if (shipInfo.AnyInfo())
        {
            IshipIGC* pshipTop = NULL;
            int       myRank   = 1;

            for (ShipLinkIGC* psl = trekClient.m_pCoreIGC->GetShips()->first();
                (psl != NULL);
                psl = psl->next())
            {
                IshipIGC* pship = psl->data();

                if ((pship != pshipMe) && (pship->GetPilotType() >= c_ptPlayer))
                {
                    if ((pshipTop == NULL) || shipInfo.Greater(pship, pshipTop))
                        pshipTop = pship;

                    if (shipInfo.Greater(pship, pshipMe))
                        myRank++;
                }
            }

            if (myRank == 1)
            {
                //Player side is the top rank
                pgrid->SetString(2, 0, c_rank[0]);
                pgrid->SetString(2, 1, pshipMe->GetName());
                pgrid->SetColor(2, GetTeamColor(psideMe));
                shipInfo.FillLine(pgrid, 2, pshipMe);

                if (pshipTop)
                {
                    pgrid->SetString(3, 0, c_rank[1]);
                    pgrid->SetString(3, 1, pshipTop->GetName());
                    pgrid->SetColor(3, GetTeamColor(pshipTop->GetSide()));
                    shipInfo.FillLine(pgrid, 3, pshipTop);
                }
                else
                {
                    pgrid->SetString(3, 0, ZString());
                    pgrid->SetString(3, 1, ZString());
                    shipInfo.ClearLine(pgrid, 3);
                }
            }
            else
            {
                assert (pshipTop);

                //Another side is the top rank
                pgrid->SetString(2, 0, c_rank[0]);
                pgrid->SetString(2, 1, pshipTop->GetName());
                pgrid->SetColor(2, GetTeamColor(pshipTop->GetSide()));
                shipInfo.FillLine(pgrid, 2, pshipTop);

                pgrid->SetString(3, 0, c_pound + ZString(myRank));
                pgrid->SetString(3, 1, pshipMe->GetName());
                pgrid->SetColor(3, GetTeamColor(psideMe));
                shipInfo.FillLine(pgrid, 3, pshipMe);
            }
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    void UpdateGameStateContainer()
    {
        if (m_pgsc) {
            if (m_pstringGridImageConquest) {
                FillWinCondition(
                    s_conquestWinConditionInfo,
                    s_shipWinConditionInfo,
                    m_pstringGridImageConquest
                );
            }

            if (m_pstringGridImageTerritory) {
                FillWinCondition(
                    s_territoryWinConditionInfo,
                    s_shipWinConditionInfo,
                    m_pstringGridImageTerritory
                );
            }

            if (m_pstringGridImageDeathMatch) {
                FillWinCondition(
                    s_deathMatchWinConditionInfo,
                    s_deathMatchShipWinConditionInfo,
                    m_pstringGridImageDeathMatch
                );
            }

            if (m_pstringGridImageProsperity) {
                FillWinCondition(
                    s_prosperityWinConditionInfo,
                    s_shipWinConditionInfo,
                    m_pstringGridImageProsperity
                );
            }

            if (m_pstringGridImageArtifacts) {
                FillWinCondition(
                    s_artifactsWinConditionInfo,
                    s_shipWinConditionInfo,
                    m_pstringGridImageArtifacts
                );
            }
            if (m_pstringGridImageFlags) {
                FillWinCondition(
                    s_flagsWinConditionInfo,
                    s_shipWinConditionInfo,
                    m_pstringGridImageFlags
                );
            }
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    void InitializeSoundTemplates()
    {
        SoundInit::InitializeSoundTemplates(GetModeler(), m_vSoundMap);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool GetUI()
    {
        return m_screen != ScreenIDCombat || IsGameSetupOpen();
    }

    void SetScreen(WrapImage* target, Screen* pscreen)
    {
        TRef<Image> pimageScreen = pscreen->GetImage();

        if (pimageScreen == NULL) {
            pimageScreen = Image::GetEmpty();
        }

        TRef<Pane> ppane = pscreen->GetPane();

        //
        // Add a caption
        //
        if (ppane) {
            SetCaption(CreateCaption(GetModeler(), ppane, this));
        }

        if (ppane == NULL) {
            ppane = new ImagePane(Image::GetEmpty());
        }

        //
        // Create the UI Window
        //

		m_pMatrixTransformScreen = new MatrixTransform2(Matrix2::GetIdentity());

        m_pimageScreen = new TransformImage(
            new GroupImage(
                CreatePaneImage(GetEngine(), false, ppane), 
                pimageScreen
            ),
			m_pMatrixTransformScreen
		);

		target->SetImage(m_pimageScreen);
		
        SetSizeable(true); // kg-: #226 always

        //
        // keep a reference to the screen to keep it alive
        //
        m_pscreen = pscreen;
    }

	void SetUiScreen(Screen * pscreen)
	{
		SetScreen(m_pwrapImageTop, pscreen);
	}

	void SetCombatScreen(Screen* pscreen)
	{
		SetScreen(m_pwrapImageBackdrop, pscreen);
	}

    ScreenID screen(void) const
    {
        return m_screen;
    }

    // review: this gets messy because it can be recursively called by a screen's
    // constructor.

    void screen(ScreenID s)
    {
        screen(s, -1);
    }

    void screen(ScreenID s, int idPlayer, const char * szPlayerName = NULL, const char * szOther = NULL)
    {

        static bool bSwitchingScreens = false;
        static ScreenID sNextScreen;
        ZString strPlayerName = szPlayerName ? szPlayerName : ""; // make copy of player name cause previous screen is going to be destroyed
        ZString strOther = szOther ? szOther : "";

        sNextScreen = s;

        // let the switch be handled later
        if (bSwitchingScreens)
            return;

        bSwitchingScreens = true;

		// kg- #226 main screen stuff here
        debugf("Switched to screen %d\n", s);
        if (s != m_screen || m_bMakingHomeAgain)
        {
            DropGameSetup();

            if (m_screen == ScreenIDCombat) {
				// this used to also save the current resolution. Still keeping the other functions.
                GetConsoleImage()->OnSwitchViewMode();
            }

            SetHideCursorTimer(s == ScreenIDCombat);

            // destroy the old windows

            if (m_pimageScreen != NULL) {
                m_pwrapImageTop->SetImage(m_pgroupImageGame);
                m_pimageScreen = NULL;
                m_pscreen      = NULL;
                SetCaption(NULL);
            }

            if (s != ScreenIDCombat)
            {
                if (GetViewMode() == vmOverride)
                    EndOverrideCamera();
                else
                    SetCameraMode(cmCockpit);

                m_pwrapImageConsole->SetImage(Image::GetEmpty());
                m_pconsoleImage = NULL;
                TerminateGameStateContainer();
                trekClient.RequestViewCluster(NULL);
				m_pscreen = NULL;
				m_pimageScreen = NULL;
                m_freshPanels = 0;
                m_viewmode = vmUI;
            }

            m_ptrekInput->SetFocus(s != ScreenIDCombat);
            RestoreCursor();

            // destroy any open popups
            if (!GetPopupContainer()->IsEmpty())
                GetPopupContainer()->ClosePopup(NULL);
            m_pmessageBox = NULL;
            m_pmessageBoxLockdown = NULL;

            // kill any capture
            m_pwrapImageTop->RemoveCapture();

            // create the new screen

            switch (s) {
                case ScreenIDCombat:
                {
                    SetFocus();
                    m_frameID = 0;
                    m_pconsoleImage = ConsoleImage::Create(GetEngine(), m_pviewport, *m_pUiEngine);
                    {
                        IsideIGC*   pside = trekClient.GetShip()->GetSide();
                        assert (pside);
                        assert (pside->GetObjectID() >= 0);
                        m_pconsoleImage->SetDisplayMDL(pside->GetCivilization()->GetHUDName());
                    }
                    m_pwrapImageConsole->SetImage(m_pconsoleImage);

                    ResetOverlayMask();
                    m_bHangarInLiveBase = false;
                    m_bMapAtLook = false;
                    m_sectorViews.Clear();
                    m_idStartsWhole = -1;
                    LiveBaseReader::AskToLook(NULL, NULL);

                    SetViewMode(trekClient.GetShip()->GetStation()
                        ? (trekClient.GetShip()->IsGhost() ? vmCommand : vmHangar)
                        : vmCombat, true);
                    PositionCommandView(NULL, 0.0f);

                    VTSetText("Screen=%d", ScreenIDCombat);

                    //
                    // Fill in the game state dialog
                    //

                    InitializeGameStateContainer();

                    //
                    // Bring up the game state pane by default, but not over the new hangar: it has the old look, and would
                    // cover the buttons. The key and the menu still open it there.
                    //

                    if (!IsShowingNewHangar())
                        TurnOnOverlayFlags(ofGameState);
                    break;
                }

                case ScreenIDTeamScreen:
                    SetUiScreen(CreateTeamScreen(GetModeler()));
                    break;

                case ScreenIDGameScreen:
					SetUiScreen(CreateGameScreen(GetModeler()));
                    break;

                case ScreenIDGameOverScreen:
					SetUiScreen(CreateGameOverScreen(GetModeler(), GetHomeLook()));
                    break;

                case ScreenIDCreateMission:
					SetUiScreen(CreateNewGameScreen(GetModeler()));
                    break;

                case ScreenIDIntroScreen:
					SetUiScreen(CreateHomeScreen());
                    break;

				case ScreenIDSplashScreen:
					{
						//Imago 6/29/09 7/28/09 dont allow intro vid on nonprimary
						HMODULE hVidTest = ::LoadLibraryA("WMVDECOD.dll");
						HMODULE hAudTest = ::LoadLibraryA("wmadmod.dll");
						bool bWMP = (hVidTest && hAudTest) ? true : false;
						::FreeLibrary(hVidTest); ::FreeLibrary(hAudTest); 
						if (!CD3DDevice9::Get()->GetDeviceSetupParams()->iAdapterID && bWMP) {					
							
							//dont' check for intro.avi, 
							// let the screen flash so they at least know this works
							DDVideo *DDVid = new DDVideo();
							if (m_pengine->IsFullscreen()) {
								CD3DDevice9::Get()->ResetDevice(true, 0, 0, 0);
							}

							bool bWindowCreated = false;

							// BT - 9/17 - Fixing the window frame that is shown around the movie when played in the intro screen.
							if (m_pengine->IsFullscreen() == false) {
								DDVid->m_hWnd = FindWindow(NULL, TrekWindow::GetWindowTitle());
							}
							else {
								//this window will have our "intro" in it...
								DDVid->m_hWnd = ::CreateWindow("MS_ZLib_Window", "Intro", WS_VISIBLE | WS_POPUP, 0, 0,
									GetSystemMetrics(SM_CXFULLSCREEN), GetSystemMetrics(SM_CYFULLSCREEN), NULL, NULL,
									::GetModuleHandle(NULL), NULL);

								bWindowCreated = true;
							}

							// BT - 9/17 - Replaced with the above.
							//DDVid->m_hWnd =  GetHWND();

							bool bOk = true;
							ZString pathStr = GetModeler()->GetArtPath() + "/intro_movie.avi"; //this can be any kind of AV file
							if(SUCCEEDED(DDVid->Play(pathStr,!m_pengine->IsFullscreen()))) //(Type WMV2 is good as most systems will play it)  
							{ 
								GetAsyncKeyState(VK_LBUTTON); GetAsyncKeyState(VK_RBUTTON);
								::ShowCursor(FALSE);
								while( DDVid->m_Running && bOk) //imago windooooow #112 7/10
								{
									if(!DDVid->m_pVideo->IsPlaying() || GetAsyncKeyState(VK_ESCAPE) || GetAsyncKeyState(VK_SPACE) || 
										GetAsyncKeyState(VK_RETURN) || GetAsyncKeyState(VK_LBUTTON) || GetAsyncKeyState(VK_RBUTTON))
									{
										DDVid->m_Running = FALSE;
										DDVid->m_pVideo->Stop();
									} else	{
										DDVid->m_pVideo->Draw(DDVid->m_lpDDSBack);
										if (m_pengine->IsFullscreen()) {
											DDVid->m_lpDDSPrimary->Flip(0,DDFLIP_WAIT);
										} else {
											bOk = DDVid->Flip();
										}
									}
								}

								::ShowCursor(TRUE);
								DDVid->DestroyDDVid();
								
							} else {
								DDVid->DestroyDirectDraw();
							}

							// BT - 9/17 - Clean up the movie window.
							if (bWindowCreated == true)
								::DestroyWindow(DDVid->m_hWnd);


							if (m_pengine->IsFullscreen()) {
								CD3DDevice9::Get()->ResetDevice(false);
							}
						}
						GetWindow()->screen(ScreenIDIntroScreen);
						SetUiScreen(CreateHomeScreen());
	                    break;
					}


                case ScreenIDTrainScreen:
					SetUiScreen(CreateTrainingScreen(GetModeler(), GetHomeLook()));
                    break;

                case ScreenIDZoneClubScreen:
					SetUiScreen(CreateZoneClubScreen(GetModeler(), GetTime()));
                    break;

                case ScreenIDSquadsScreen:
					SetUiScreen(CreateSquadsScreen(GetModeler(), szPlayerName ? PCC(strPlayerName) : NULL, idPlayer, szOther ? PCC(strOther) : NULL));
                    break;

                case ScreenIDGameStarting:
					m_pscreenGameStarting = CreateGameStartingScreen(m_pUseOldBaseUi->GetValue() ? NULL : (UiEngine*)m_pUiEngine); // it leads to the hangar
					SetUiScreen(m_pscreenGameStarting);
                    break;

                case ScreenIDCharInfo:
                    if(idPlayer==-1)
                        idPlayer = trekClient.GetZoneClubID();
					SetUiScreen(CreateCharInfoScreen(GetModeler(), idPlayer));
                    break;

                case ScreenIDTrainSlideshow:
                {
                    extern  TRef<ModifiableNumber>  g_pnumberMissionNumber;
                    int     iMission = static_cast<int> (g_pnumberMissionNumber->GetValue ());
                    ZAssert ((iMission >= 1) && (iMission <= 8)); //TheBored 06-JUL-07: second condition must be (iMission <= (number of training missions))
                    char*   strNamespace[] =
                    {
                        "",
                        "",
                        "tm_2_basic_flight",
                        "tm_3_basic_weaponry",
                        "tm_4_enemy_engagement",
                        "tm_5_command_view",
                        "tm_6_practice_arena",
						"", //TheBored 06-JUL-07: Mish #7, blank because its never used
						"tm_8_nanite", //TheBored 06-JUL-07: Mish #8 pregame panels.
                    };

					SetUiScreen(CreateTrainingSlideshow (GetModeler (), strNamespace[iMission], iMission, GetHomeLook()));
                    break;
                }

                case ScreenIDPostTrainSlideshow:
                {
                    extern  TRef<ModifiableNumber>  g_pnumberMissionNumber;
                    int     iMission = static_cast<int> (g_pnumberMissionNumber->GetValue ());
                    ZAssert ((iMission >= 1) && (iMission <= 10)); //TheBored 06-JUL-07: second condition must be (iMission <= (number of training missions))
                    char*   strNamespace[] =
                    {
                        "",
                        "tm_1_introduction",
                        "tm_2_basic_flight_post",
                        "tm_3_basic_weaponry_post",
                        "tm_4_enemy_engagement_post",
                        "tm_5_command_view_post",
                        "tm_6_practice_arena_post",
                        "", //TheBored 06-JUL-07: Mish #7, blank because its never used
                        "tm_8_nanite_post", //TheBored 06-JUL-07: Mish #8 postgame panels
                        "",
                        "tm_6_practice_arena_post" //05-NOV-17: FreeFlight pseudo training mission - use same post slides as tm6 (showing station instead of text in ui-stretch beta)
                    };
					SetUiScreen(CreatePostTrainingSlideshow (GetModeler (), strNamespace[iMission], iMission, GetHomeLook()));
                    break;
                }

                case ScreenIDZoneEvents:
					SetUiScreen(CreateZoneEventsScreen(GetModeler()));
                    break;

                case ScreenIDLeaderBoard:
					SetUiScreen(CreateLeaderBoardScreen(GetModeler(), strPlayerName));
                    break;

                default:
                    ZError("Bad screen id");
                    break;
            }

            m_screen = s;
        }

        bSwitchingScreens = false;

        if (s != sNextScreen)
            screen(sNextScreen, NULL);
    }

    void        CharInfoScreenForPlayer(int idZone)
    {
        screen(ScreenIDCharInfo, idZone);
    }

    void        SquadScreenForPlayer(const char * szName, int idZone, const char * szSquad)
    {
        screen(ScreenIDSquadsScreen, idZone, szName, szSquad);
    }

    void        LeaderBoardScreenForPlayer(const ZString & strCharacter)
    {
        screen(ScreenIDLeaderBoard, -1, PCC(strCharacter));
    }

    void OpenPopup(IPopup* ppopup, const Rect& rect)
    {
        GetPopupContainer()->OpenPopup(ppopup, rect);
        m_ptrekInput->SetFocus(false);
    }

    void OpenPopup(IPopup* ppopup, const Point& point)
    {
        GetPopupContainer()->OpenPopup(ppopup, point);
        m_ptrekInput->SetFocus(false);
    }

    bool IsProbablyNotForChat (int vk)
    {
        switch (vk)
        {
            case VK_PRIOR:
            case VK_NEXT:
            case VK_END:
            case VK_HOME:
            case VK_LEFT:
            case VK_UP:
            case VK_RIGHT:
            case VK_DOWN:
            case VK_SELECT:
            case VK_PRINT:
            case VK_EXECUTE:
            case VK_SNAPSHOT:
            case VK_INSERT:
            case VK_DELETE:
            case VK_NUMPAD0:
            case VK_NUMPAD1:
            case VK_NUMPAD2:
            case VK_NUMPAD3:
            case VK_NUMPAD4:
            case VK_NUMPAD5:
            case VK_NUMPAD6:
            case VK_NUMPAD7:
            case VK_NUMPAD8:
            case VK_NUMPAD9:
            case VK_MULTIPLY:
            case VK_ADD:
            case VK_SEPARATOR:
            case VK_SUBTRACT:
            case VK_DECIMAL:
            case VK_DIVIDE:
            case VK_F1:
            case VK_F2:
            case VK_F3:
            case VK_F4:
            case VK_F5:
            case VK_F6:
            case VK_F7:
            case VK_F8:
            case VK_F9:
            case VK_F10:
            case VK_F11:
            case VK_F12:
            case VK_F13:
            case VK_F14:
            case VK_F15:
            case VK_F16:
            case VK_F17:
            case VK_F18:
            case VK_F19:
            case VK_F20:
            case VK_F21:
            case VK_F22:
            case VK_F23:
            case VK_F24:
            case VK_NUMLOCK:
            case VK_SCROLL:
                return true;
            default:
                return false;
        }
    }

    // The arrows, Home and the F keys reach the commands then too: see IsInputEnabled
    bool IsTypingChat() const
    {
        return m_pconsoleImage != NULL && m_pconsoleImage->IsComposing();
    }

    bool IsInputEnabled(int vk)
    {
        return (m_screen != ScreenIDCombat) || IsProbablyNotForChat (vk) || !m_pconsoleImage->IsComposing ();
    }

	// Plays a film in a thread of its own. Microsoft's logo film was here too and is out of the game.
	HANDLE PlayMovieClip(bool playMovies, bool isWindowed, ZString moviePath)
	{
		HANDLE hDDVidThread = 0;

		if (!g_bQuickstart && playMovies && !g_bReloaded &&
			::GetFileAttributes(moviePath) != INVALID_FILE_ATTRIBUTES &&
			!CD3DDevice9::Get()->GetDeviceSetupParams()->iAdapterID) {
			//Imago only check for these if we have to 8/16/09
			HMODULE hVidTest = ::LoadLibraryA("WMVDECOD.dll");
			HMODULE hAudTest = ::LoadLibraryA("wmadmod.dll");
			bool bWMP = (hVidTest && hAudTest) ? true : false;
			::FreeLibrary(hVidTest); ::FreeLibrary(hAudTest);
			if (bWMP) {
				if (!CD3DDevice9::Get()->IsWindowed()) {
					::ShowWindow(GetHWND(), SW_HIDE);
				}

				//#112 windowed 7/10 Imago
				PlayVideoInfo * pData = new PlayVideoInfo;
				pData->pathStr = moviePath;
				pData->bWindowed = CD3DDevice9::Get()->IsWindowed();

				hDDVidThread = CreateThread(NULL, 0, DDVidCreateThreadProc, (void *)pData, THREAD_PRIORITY_HIGHEST, 0);
			}
		}

		return hDDVidThread;
	}

	TrekWindowImpl(
		EffectApp*     papp,
		const ZString& strCommandLine,
		// BUILD_DX9
		const ZString& strArtPath,
		// BUILD_DX9
		bool           bMovies
	) :
		TrekWindow(
			papp,
			strCommandLine,
			false, // BT - 10/17 - Set to always start windowed, then go full screen after game is initialized. Trying to find the source of the mystery "crash on launch" issues.
			WinRect(0 + CD3DDevice9::Get()->GetDeviceSetupParams()->iWindowOffsetX,
				0 + CD3DDevice9::Get()->GetDeviceSetupParams()->iWindowOffsetY,
				CD3DDevice9::Get()->GetCurrentMode()->mode.Width +
				CD3DDevice9::Get()->GetDeviceSetupParams()->iWindowOffsetX,
				CD3DDevice9::Get()->GetCurrentMode()->mode.Height +
				CD3DDevice9::Get()->GetDeviceSetupParams()->iWindowOffsetY),
			WinPoint(800, 600)
		),

		m_screen(ScreenIDSplashScreen),
		m_bShowMeteors(true),
		m_bShowStations(true),
		m_bShowProjectiles(true),
		m_bShowAlephs(true),
		m_bShowShips(true),
		m_bBidirectionalLighting(true),
		m_color(Color::White()),
		m_colorAlt(Color::White()),
		m_ambientLevel(0),
		m_ambientLevelBidirectional(0),
		m_frameID(0),
		m_timeLastFrame(Time::Now()),
		m_timeLastDamage(Time::Now()),
		m_cm(cmCockpit),
		m_cmOld(cmCockpit),
		m_timeRejectQueuedCommand(0),
		m_cmPreviousCommand(cmExternalCommandView34),
		m_bPreferChaseView(false),
		m_distanceExternalCamera(s_fExteralViewDistanceDefault),
		m_distanceCommandCamera(s_fCommandViewDistanceDefault),
		m_rollCommandCamera(0.0f),
		m_bEnableDisplacementCommandView(true),
		m_suicideCount(0),
		m_bLensFlare(true),
		m_bRoundRadar(false),
		m_bLinearControls(true),
		m_bMusic(false),
		m_bCommandGrid(false),
		m_radarCockpit(RadarImage::c_rlDefault),
		m_radarCommand(RadarImage::c_rlAll),
		m_viewmode(vmUI),
		m_bOverlaysChanged(false),
		m_pszCursor(AWF_CURSOR_DEFAULT),
		m_nLastCountdown(c_nCountdownMax),
		m_ctLobbyChat(CHAT_EVERYONE),
		m_bTrackCommandView(false),
		m_bQuitComposing(true),
		m_bEnableVirtualJoystick(false),
		m_bFreeLook(false),
		m_bLookMoved(false),
		m_bLookSteering(false),
		m_bLookEngineMouse(false),
		m_pointLookStart(0, 0),
		m_pointLookFrom(0, 0),
		m_yawLook(0.0f),
		m_pitchLook(0.0f),
		m_secondsLookGlide(0.0f),
		m_yawLookReleased(0.0f),
		m_pitchLookReleased(0.0f),
		m_bFlipY(false),
		m_bEnableFeedback(true),
		m_aabmInvest(0),
		m_aabmCommand(0),
		//Imago 7/10
		m_bFFAutoCenter(false),
		m_iMouseAccel(0), //#215
		m_bShowInventoryPane(true), // BT - 10/17 - Map and Sector Panes are now shown on launch and remember the pilots settings on last dock. 
		m_bShowSectorMapPane(true),  // BT - 10/17 - Map and Sector Panes are now shown on launch and remember the pilots settings on last dock. 
        m_pUseOldUi(nullptr),
        m_bOldHomeMade(true),
        m_bHomeChangeAsked(false),
        m_bMakingHomeAgain(false),
        m_pUseOldBaseUi(nullptr),
        m_bNewHangar(false),
        m_bNewLoadout(false),
        m_pContributeLoot(nullptr),
        m_pLootSettingInHangar(nullptr),
        m_pModernSectorMap(nullptr),
        m_pModernChatAndMap(nullptr),
        m_pModernMarkerColors(nullptr),
        m_pModernPartPictures(nullptr),
        m_pModernShipList(nullptr),
        m_pModernBuyButton(nullptr),
        m_pModernTeamButtons(nullptr),
        m_pOriginalColors(nullptr),
        m_pClassicEscapeMenu(nullptr),
        m_pLiveBase(nullptr),
        m_bLiveBase(false),
        m_bHangarInLiveBase(false),
        m_bLiveBaseFailed(false),
        m_bDropView(false),
        m_idStationInCommand(NA),
        m_bColorsChanged(false),
        m_bShowJoystickIndicator(true)
    {
        HRESULT hr;

		debugf("Setting up TrekWindow\n");
		LogStartupStep("Steam groups asked for");

		// DXHACKS - Could cause issues...
		// Move this call here, so that engine initialisation is performed *AFTER* we have a valid HWND.
		papp->Initialize(strCommandLine, GetHWND());
		
		m_pengine = papp->GetEngine();
		m_pmodeler = papp->GetModeler();

		debugf("Setting art path to: %s\n", (PCC) strArtPath);
		LogStartupStep("engine created");


        std::vector<ZString> vArtPaths;
        {
            //Go through the mod directory and add each directory in there

            std::string search_path = "./Mods/*";
            WIN32_FIND_DATA fd;
            HANDLE hFind = ::FindFirstFile(search_path.c_str(), &fd);
            if (hFind != INVALID_HANDLE_VALUE) {
                do {
                    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.') {
                        vArtPaths.push_back(ZString("./Mods/") + fd.cFileName);
                    }
                } while (::FindNextFile(hFind, &fd));
                ::FindClose(hFind);
            }
        }

        //old and deprecated highres directory
        vArtPaths.push_back(strArtPath + "/Textures");

        //main artwork directory
        vArtPaths.push_back(strArtPath);

        // Now set the art path, performed after initialise, else Modeler isn't valid.
        auto pFileLoader = CreateSecureFileLoader(
            vArtPaths,
            strArtPath
        );
        GetModeler()->SetFileLoader(pFileLoader);

        GetModeler()->SetArtPath(strArtPath); //some functionality relies on the artpath

        UiEngine::SetGlobalFileLoader(pFileLoader);

        if (g_bLuaDebug) {
            UiEngine::m_stringLogPath = (std::string)"lua.log";
        }

		debugf("Reading FFGain, MouseSensitivity\n");

		m_pnumFFGain = new ModifiableNumber((float)LoadPreference("FFGain", 10000)); //Imago #187 
		m_pnumMouseSens = new ModifiableNumber(atof(LoadPreference("MouseSensitivity", "0.6")));

        m_pinputEngine->GetMouse()->SetSensitivity(m_pnumMouseSens->GetValue());

		debugf("TrekResources::Initialize() - Loading fonts.\n");

		// load the fonts
		TrekResources::Initialize(GetModeler());

		debugf("performing PostWindowCreationInit.\n");
		LogStartupStep("fonts loaded");

		// Perform post window creation initialisation. Initialise the time value.
		PostWindowCreationInit( );
		InitialiseTime();

        if (!IsValid()) {
            return;
        }

		debugf("Setting up effects window.\n");

        SetEffectWindow(this);

		debugf("Setting up modeler site.\n");

        GetModeler()->SetSite(this);

        //  , global pointer to the one and only window
        //             should eventually be able to get rid of this

        ZAssert(g_ptrekWindow == NULL);
        g_ptrekWindow = this;

        //
        // App Icon
        //

        //SetIcon(LoadIcon(NULL, MAKEINTRESOURCE(0)));

        LPCTSTR pszRes = MAKEINTRESOURCE(10);
        HICON hIcon = (HICON)::LoadImage(GetModuleHandle(NULL), pszRes, IMAGE_ICON, ::GetSystemMetrics(SM_CXICON), ::GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
        SendMessage(WM_SETICON, (WPARAM)ICON_BIG, (LPARAM)hIcon);

        HICON hIconSmall = (HICON)::LoadImage(GetModuleHandle(NULL), pszRes, IMAGE_ICON, ::GetSystemMetrics(SM_CXSMICON), ::GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
        SendMessage(WM_SETICON, (WPARAM)ICON_SMALL, (LPARAM)hIconSmall);

        //
        // Event sink delegates
        //

		debugf("Creating event sinks. \n");

        m_pClientEventSink  = IClientEventSink::CreateDelegate(this);
        m_pintegerEventSink = IIntegerEventSink::CreateDelegate(this);
        m_pmenuCommandSink  = IMenuCommandSink::CreateDelegate(this);
        m_psubmenuEventSink = ISubmenuEventSink::CreateDelegate(this);

        //
        // advise us of client notifications
        //

		debugf("Getting event sources. \n");

        m_pClientEventSource = trekClient.GetClientEventSource();
        m_pClientEventSource->AddSink(m_pClientEventSink);

		debugf("Creating sound mutexes. \n");

        //
        // Initialize some of the basic sound stuff
        //

        ZSucceeded(CreateSoundMutex(m_psoundmutexSal));
        ZSucceeded(CreateSoundMutex(m_psoundmutexVO));

        //
        // Load our custom controls for .MDL screens
        //

        TRef<INameSpace> pnsSound = CreateSoundNameSpace(GetModeler(), GetModeler()->GetNameSpace("effect"));

        TRef<INameSpace> pnsGamePanes =
            GetModeler()->CreateNameSpace(
                "gamepanes",
                pnsSound
            );

        ::ExportPaneFactories(pnsGamePanes);
        pnsGamePanes->AddMember("ShowChatHistoryHUD", m_pboolChatHistoryHUD = new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowCenterHUD", m_pboolCenterHUD = new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowTargetHUD", m_pboolTargetHUD = new ModifiableBoolean(true));
        // Each is false only while the Modern style's own panel shows instead (flyingpanels.cpp)
        pnsGamePanes->AddMember("ShowOldTarget", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldTips", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldNews", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldVote", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldOrders", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldLives", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldGauges", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldWeapons", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldChat", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldTyping", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldMap", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldLocation", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldShip", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldVersion", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldBar", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldBack", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldScores", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldState", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldTurretOf", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldInvestments", new ModifiableBoolean(true));
        pnsGamePanes->AddMember("ShowOldTeams", new ModifiableBoolean(true));
        TRef<ModifiableBoolean> pboolShowOldWaitingRoom = new ModifiableBoolean(true);  // not in dialog.mdl: see CreateWaitingRoomImage
        pnsGamePanes->AddMember("ShowOldWaitingRoom", pboolShowOldWaitingRoom);
        // How much lower the pilot's name for a gunner is, to be under the Modern style's map (flyingpanels.cpp)
        pnsGamePanes->AddMember("TurretOfDrop", new ModifiableNumber(0));
        // The same for the parts of an older style that the player has inside that one (MoveOldPanels in flyingpanels.cpp)
        for (const char* szMove : { "ChatDrop", "MessagesDrop", "TipsRise", "TypingRise", "TargetDrop", "WeaponsRise" })
            pnsGamePanes->AddMember(szMove, new ModifiableNumber(0));
        // Where the old waiting-room text starts, also in the older styles
        TRef<ModifiableNumber> pnumberOldRoomTop = new ModifiableNumber(c_oldRoomTop);
        pnsGamePanes->AddMember("OldRoomTop", pnumberOldRoomTop);

        pnsGamePanes->AddMember(
            "StyleHUD",
            m_pwrapNumberStyleHUD = new WrapNumber(
                m_pnumberStyleHUD = new ModifiableNumber(atof(LoadPreference(c_szHudStyleSetting, HudStyleSetting(c_hudStyleAtFirst))))
            )
        );
        m_bStartedModernHUD = m_pnumberStyleHUD->GetValue() == float(hudModern);
        for (int i = 0; i < (int)HudStylePart::Count; ++i)
        {
            const HudPartLooks& part = c_hudPartLooks[i];
            m_vpartLook[i] = ReadPartLook((HudStylePart)i, int(atof(LoadPreference(part.szSetting, HudStyleSetting(hudModern)))));
            if (part.szMember)
                pnsGamePanes->AddMember(part.szMember, m_vpnumberPartStyle[i] = new ModifiableNumber(m_pnumberStyleHUD->GetValue()));
        }
        m_shipView = CleanShipView((int)LoadPreference("ShipView", c_shipViewAtFirst));
        m_bShipViews = LoadPreference("Debug.ShipViews", c_shipViewsAtFirst) != 0;
        m_lookSharingAway = std::max(lookKeysFly, CleanLookSharing((int)LoadPreference("LookControls", lookKeysFly)));
        m_lookSharing = CleanLookSharing((int)LoadPreference("Debug.LookControls", lookAsToday));
        m_bLookInOwnSector = LoadPreference("Debug.LookInOwnSector", 0) != 0;
        pnsGamePanes->AddMember("RoundBarsSize", (Number*)GetHudMiddleSizeValue(HudMiddle::RoundBars));

		// #294 - Turkey 
		m_pnumberChatLinesDesired = new ModifiableNumber(0);
		pnsGamePanes->AddMember("NumChatLines", m_pwrapNumberChatLines = new WrapNumber(m_pnumberChatLines = new ModifiableNumber(0)));
       
        pnsGamePanes->AddMember("ChatFontSize", m_pwrapChatSize = new WrapNumber(m_pchatSize = new ModifiableNumber(LoadPreference("ChatFontSize", 2))));

        //Student 12/30/25 unmodified chat width, only used for display chat width
        pnsGamePanes->AddMember("ChatWidth", m_pwrapChatWidth = new WrapNumber(m_pchatWidth = new ModifiableNumber((float) LoadPreference("ChatWidth", 355))));

        pnsGamePanes->AddMember("Flash", m_pnumberFlash = new ModifiableNumber(0));
        pnsGamePanes->AddMember("TeamPaneCollapsed", m_pnumberTeamPaneCollapsed = new ModifiableNumber(0));
        pnsGamePanes->AddMember("IsGhost", m_pnumberIsGhost = new ModifiableNumber(0));

        pnsGamePanes->AddMember("playerThrottle", m_pplayerThrottle = new ModifiableNumber(0));
        pnsGamePanes->AddMember("hudColor",       m_pcolorHUD       = new ModifiableColorValue(Color::Black()));
        pnsGamePanes->AddMember("hudColorshadows",m_pcolorHUDshadows       = new ModifiableColorValue(Color::Black()));
        pnsGamePanes->AddMember("targetHudColor", m_pcolorTargetHUD = new ModifiableColorValue(Color::Black()));

        int gainEffects = LoadPreference("SFXGain", c_gainEffectsStart);
        if (!LoadPreference("EffectsStartLowered", 0))
        {
            // once, so that whoever chooses that level later keeps it
            const int gainSaved = gainEffects;
            gainEffects = GetFirstEffectsGain(gainSaved);
            if (gainEffects != gainSaved)
                SavePreference("SFXGain", (DWORD)gainEffects);
            SavePreference("EffectsStartLowered", (DWORD)1);
            debugf("Sound: the effects start at -%d dB, and -%d dB was saved\n", gainEffects, gainSaved);
        }
        pnsGamePanes->AddMember("SFXGain", m_pnumSFXGain = new ModifiableNumber(-(float)gainEffects));
        pnsGamePanes->AddMember("VoiceOverGain", m_pnumVoiceOverGain =
            new ModifiableNumber(-(float)LoadPreference("VoiceOverGain", 20)));  // it was 13
        pnsGamePanes->AddMember("MutexSal", m_psoundmutexSal);
        pnsGamePanes->AddMember("MutexVO", m_psoundmutexVO);

        SoundInit::AddMembers(pnsGamePanes);

        //
        // Target Image
        //

        m_cameraControl.m_pcameraTarget  = new Camera();
        m_cameraControl.m_pgeoTarget     = Geo::GetEmpty();
        m_cameraControl.m_pwrapGeoTarget = new WrapGeo(m_cameraControl.m_pgeoTarget),
        m_cameraControl.m_porientTransformTarget = new MatrixTransform(Matrix::GetIdentity());

        // initialize for chase view
        m_turnRateSampleIndex = 0;
        for (TurnRateSample& sample : m_turnRateSamples)
            sample = { { 0.0f, 0.0f, 0.0f }, Time(0) };

        pnsGamePanes->AddMember(
            "targetGeo",
            new TransformGeo(
                m_cameraControl.m_pwrapGeoTarget,
                m_cameraControl.m_porientTransformTarget
            )
        );
        pnsGamePanes->AddMember("targetCamera", m_cameraControl.m_pcameraTarget);

        //
        // Keyboard input
        //

        m_psuperKeyboardInputFilter = new SuperKeyboardInputFilter(this);
        AddKeyboardInputFilter(m_psuperKeyboardInputFilter);

        //
        // Popup keyboard input
        //

        AddKeyboardInputFilter(GetPopupContainer());
        m_pkeyboardInput = IKeyboardInput::CreateDelegate(this);
        SetFocus(m_pkeyboardInput);

        //
        // Filter the keyboard input
        //

        m_pkeyboardInputFilter = new KeyboardInputFilter(this);
        AddKeyboardInputFilter(m_pkeyboardInputFilter);

        //
        // Create the virtual joystick image
        //

        m_pjoystickImage = CreateJoystickImage(1.0f / 512.0f);

        //
        // Initialize what's needed to show the splash screen
        //

        InitializeImages();
        // display load preferences
        GetEngine()->SetAA(uint32_t(LoadPreference("UseAntialiasing", uint32_t(0)))); // Student 8/11/2022 load anti-aliasing preference

        GetEngine()->SetVSync(bool(LoadPreference("UseVSync", bool(false)))); // Student 8/12/2022 load VSync preferebce


        //
        // initialize the sound engine (for the intro music if nothingB else)
        //

        DWORD dwSoundInitStartTime = timeGetTime();
        LogStartupStep("cursor and panes set up");

		m_bUseDSound8 = LoadPreference("UseDSound8", true);

        if (g_bEnableSound) {
            assert (m_pSoundEngine == NULL);
            hr = CreateSoundEngine(m_pSoundEngine, GetHWND(), m_bUseDSound8);
        }

        if (FAILED(hr) || !g_bEnableSound)
        {
            hr = CreateDummySoundEngine(m_pSoundEngine);
            ZAssert(SUCCEEDED(hr));
        }
        m_soundquality = (ISoundEngine::Quality)LoadPreference("SoundQuality",
            ISoundEngine::midQuality);
        ZSucceeded(m_pSoundEngine->SetQuality(m_soundquality));

        m_bEnableSoundHardware = LoadPreference("SoundHardwareAcceleration", false) != FALSE;
        ZSucceeded(m_pSoundEngine->EnableHardware(m_bEnableSoundHardware));

        ZSucceeded(m_pSoundEngine->SetListener(new CameraListener(m_cameraControl)));

        LogStartupStep("sound engine created");

        UiEngine::SetSoundGain(m_pnumSFXGain);
        m_pUiEngine = UiEngine::Create(this, m_pengine, m_pSoundEngine, [this](std::string strWebsite) {
            this->ShowWebPage(strWebsite.c_str());
        });

        // Reading the sounds takes most of a first start, so this is the last moment before a long wait
        ShowStartPicture();

        InitializeSoundTemplates();
        LogStartupStep("sounds read");

        //
        // Load the Quick Chat Info
        //

        InitializeQuickChatMenu();

        debugf("Time initializing sound: %d ms\n", timeGetTime() - dwSoundInitStartTime);
        LogStartupStep("quick chat loaded");

        //
        // Load Input toggles
        //

        m_bEnableVirtualJoystick = (LoadPreference("EnableVirtualJoystick", 0) != 0);
        m_bFlipY                 = (LoadPreference("FlipY",                 0) != 0);
        m_bEnableFeedback        = (LoadPreference("EnableFeedback",        1) != 0);
        m_bFFAutoCenter			 = (LoadPreference("FFAutoCenter",			0) != 0); //Imago #187
		m_iMouseAccel			 = LoadPreference("MouseAcceleration",     0) % 3; // Imago #215 //#282 bugfix
		m_iWheelDelay			 = LoadPreference("WheelDelay",            2) % 5; //Spunky #282

        m_pUseOldUi = m_pConfiguration->GetBool(c_szClassicHomeSetting, false);
        m_pUseOldBaseUi = m_pConfiguration->GetBool("Ui.UseOldBaseUi", false);
        m_pContributeLoot = m_pConfiguration->GetBool("Game.ContributeLoot", true);
        m_pLootSettingInHangar = m_pConfiguration->GetBool("Ui.LootSettingInHangar", true);
        m_pModernSectorMap = m_pConfiguration->GetBool("Ui.ModernSectorMap", true);
        m_pModernChatAndMap = m_pConfiguration->GetBool("Ui.ModernChatAndMap", true);
        m_pModernMarkerColors = m_pConfiguration->GetBool("Ui.ModernMarkerColors", false);
        m_pModernPartPictures = m_pConfiguration->GetBool("Ui.ModernPartPictures", false);
        m_pModernShipList = m_pConfiguration->GetBool("Ui.ModernShipList", true);
        m_pModernBuyButton = m_pConfiguration->GetBool("Ui.ModernBuyButton", true);
        m_pModernTeamButtons = m_pConfiguration->GetBool("Ui.ModernTeamButtons", true);
        m_pOriginalColors = m_pConfiguration->GetBool("Ui.OriginalColors", true);
        m_pLiveBase = m_pConfiguration->GetBool("Ui.LiveBase", true);
        // the Modern map was always open there before it was a choice of its own
        m_pHangarPlace = m_pConfiguration->GetString("Ui.HangarPlace",
            GetHangarPlace(m_pModernSectorMap->GetValue() ? HangarView::SectorMap : HangarView::Ship));
        m_pOtherSectors = m_pConfiguration->GetBool("Ui.OtherSectors", true);
        m_pRadarIn3D = m_pConfiguration->GetBool("Ui.RadarIn3D", true);
        // Once, everyone gets the live sector behind the new hangar, also those who had chosen the ship before the orders were there. It
        // changes nothing for the classic hangar.
        TRef<SimpleModifiableValue<bool>> pLiveSectorShown = m_pConfiguration->GetBool("Ui.LiveSectorShown", false);
        if (!pLiveSectorShown->GetValue()) {
            pLiveSectorShown->SetValue(true);
            m_pLiveBase->SetValue(true);
        }
        m_pClassicEscapeMenu = m_pConfiguration->GetBool("Ui.ClassicEscapeMenu", false);
        UiEngine::SetOriginalColors(m_pOriginalColors->GetValue());

        m_bShowJoystickIndicator = (LoadPreference("ShowJoystickIndicator", 1) != 0);


        GetInputEngine()->GetMouse()->SetAccel(m_iMouseAccel);

// BUILD_DX9

        //
        // Create the combat camera
        //

        m_pcamera        = new Camera();
        m_pcameraPosters = new Camera();
        //m_pcameraTurret  = new Camera();

        m_cameraControl.SetCameras(
            m_pcamera,
            m_pcameraPosters/*,
            m_pcameraTurret*/
        );

        m_orientationExternalCamera.Reset();

        //
        // The viewports
        //

        m_pviewport        = new Viewport(m_pcamera,        GetRenderRectValue());
        m_pviewportPosters = new Viewport(m_pcameraPosters, GetRenderRectValue());
        m_pviewportStars   = new Viewport(m_pcameraPosters, GetRenderRectValue()); // the same, see SetViewPlace
        //m_pviewportTurret  = new Viewport(m_pcameraTurret,  GetRenderRectValue());

        //
        // put some Debris into the scene
        //
		m_debrisDensity = new ModifiableNumber(atof(LoadPreference("Debris", "1.0"))); //variable debris - LANS
        m_pgeoDebris = CreateDebrisGeo(GetModeler(), GetTime(), m_pviewport, m_debrisDensity);

        //
        // Command View
        //
        m_pCommandGeo = new CommandGeo(c_fCommandGridRadius, 0.0f, 40); //Student, shipping without attempts to load image in grid GetModeler()->LoadSurface("toparrowbmp", true

        m_pCommandVisibleGeo = new VisibleGeo(m_pCommandGeo); 
        m_pCommandVisibleGeo->SetVisible(false);

        //
        // The 3D Scene
        //

        m_pgeoScene = new WrapGeo(Geo::GetEmpty());
        m_pimageScene =
            new GeoImage(
                GroupGeo::Create(
                    m_pwrapGeoDebris = new WrapGeo(m_pgeoDebris),
                    m_pgeoScene,
                    m_pCommandVisibleGeo
                ),
                m_pviewport,
                true
            );

		//LANS - zero out debris if option is off
		if (m_debrisDensity->GetValue() == 0.0f) {
			m_pwrapGeoDebris->SetGeo(Geo::GetEmpty());
		}

        UpdateBidirectionalLighting();

        //
        // The cockpit around the pilot. It has its own camera, as it is far closer than anything the scene shows. The
        // light is fixed to the ship, so that the frame can be seen wherever the sun is.
        //

        m_pcameraCockpit = new Camera();
        m_pcameraCockpit->SetZClip(0.05f, 20.0f);
        m_pcameraCockpit->SetFOV(s_fDefaultFOV);
        m_pimageCockpit =
            new GeoImage(
                m_pwrapGeoCockpit = new WrapGeo(Geo::GetEmpty()),
                new Viewport(m_pcameraCockpit, GetRenderRectValue()),
                true
            );
        m_pimageCockpit->SetLightDirection(Vector(0.3f, 1.0f, 0.6f));
        m_pimageCockpit->SetLight(Color(0.5f, 0.5f, 0.5f), Color(0.2f, 0.2f, 0.25f));
        m_pimageCockpit->SetAmbientLevel(0.25f);
        m_pwrapImageCockpit = new WrapImage(Image::GetEmpty());

        //
        // The environment sphere
        //

        m_pimageEnvironment = new GeoImage(Geo::GetEmpty(), m_pviewportPosters, false);

        //
        // A solid black image
        //

        m_pimageBlack = CreateColorImage(new ColorValue(Color::Black()));

        //
        // Turret
        //

        //m_pgeoTurret = Geo::GetEmpty();
        //m_pmtTurret = new MatrixTransform(Matrix::GetIdentity());

        //m_pimageTurret = new GeoImage(m_pgeoTurret, m_pviewportTurret, false);

        //
        // The background stars
        //

        m_pimageStars = StarImage::Create(m_pviewportStars, 500);

        //
        // The Lens Flare
        //

        m_pimageLensFlare = CreateLensFlareImage(GetModeler(), m_pviewportPosters);

        //
        // The muzzle flare
        //

        m_pmuzzleFlareImage = CreateMuzzleFlareImage(GetModeler(), GetTime());

        //
        // The HUD
        //

        m_pradarImage = RadarImage::Create(GetModeler(), m_pviewport);

        m_pgroupImageHUD = new GroupImage();

        m_pgroupImageHUD->AddImage(CreateLookHereImage(m_pviewport));
        m_pgroupImageHUD->AddImage(CreateIndicatorImage(GetModeler(), m_pviewport, GetTime()));
        m_pgroupImageHUD->AddImage(m_pwrapImageRadar   = new WrapImage(m_pradarImage));
        //m_pgroupImageHUD->AddImage(m_pwrapImageTurret = new WrapImage(Image::GetEmpty()));

        //
        // Create an LODScrollBar
        //

        TRef<Pane> ppane = CreateScrollPane(WinPoint(128, 10), 100, 10, 1, 90, m_pscrollPane, m_peventLOD);
        m_peventLOD->AddSink(m_pintegerEventSink);

        m_pimageLOD =
            CreatePaneImage(
                GetEngine(),
                false,
                ppane
            );

        //
        // Wrap up the images that can be toggled
        //

        m_pwrapImageHudGroup    = new WrapImage(m_pgroupImageHUD);
        m_pwrapImageLensFlare   = new WrapImage(m_pimageLensFlare);
        m_pwrapImageScene       = new WrapImage(m_pimageScene);
        m_pwrapImageStars       = new WrapImage(m_pimageStars);
        m_pwrapImageEnvironment = new WrapImage(m_pimageEnvironment);
        m_pwrapImagePosters =
            new WrapImage(
                m_pwrapImagePostersInside = new WrapImage(
                    Image::GetEmpty()
                )
            );

        //
        // Group all of the image layers together, starting from the front.
        //

        m_pgroupImage3D = new GroupImage();

        m_pgroupImage3D->AddImage(m_pwrapImageHudGroup   );
        m_pgroupImage3D->AddImage(m_pwrapImageCockpit    );
        m_pgroupImage3D->AddImage(m_pmuzzleFlareImage    );
		//m_pgroupImage3D->AddImage(m_pwrapImageLensFlare  ); // Your_Persona: this line was moved down one line to move it up in the draw order.
        m_pgroupImage3D->AddImage(m_pwrapImageScene      );
		m_pgroupImage3D->AddImage(m_pwrapImageLensFlare  );// moved to here
        m_pgroupImage3D->AddImage(m_pwrapImagePosters    );
        m_pgroupImage3D->AddImage(m_pwrapImageStars      );

        m_pgroupImage3D->AddImage(m_pwrapImageEnvironment);

        // The same without the ship and its display, for the hangar
        TRef<GroupImage> pgroupSector = new GroupImage();
        pgroupSector->AddImage(m_pwrapImageScene);
        pgroupSector->AddImage(m_pwrapImageLensFlare);
        pgroupSector->AddImage(m_pwrapImagePosters);
        pgroupSector->AddImage(m_pwrapImageStars);
        pgroupSector->AddImage(m_pwrapImageEnvironment);
        m_pliveWindow = new LiveWindow(pgroupSector);

        m_pwrapImageConsole     = new WrapImage(Image::GetEmpty());
        m_pwrapImageBackdrop    = new WrapImage(m_pgroupImage3D);

        m_pgroupImageGame = new GroupImage();

        m_pgroupImageGame->AddImage(m_pwrapImageConsole);
        m_pgroupImageGame->AddImage(CreateWaitingRoomImage(m_pviewport, GetTime(), pboolShowOldWaitingRoom, pnumberOldRoomTop));
        m_psecondView = SecondView::Create(GetModeler(), GetTime(), m_debrisDensity);
        m_pgroupImageGame->AddImage(m_psecondView->GetImage());
        m_pgroupImageGame->AddImage(m_pwrapImageLarge = new WrapImage(m_pwrapImageBackdrop));
        m_pgroupImageGame->AddImage(m_pimageBlack       );


        //
        // Initialize IGC
        //

        LogStartupStep("3D scene set up");
        trekClient.Initialize(Time::Now());

        //
        // Load the sounds
        //

        m_ptrekInput = CreateTrekInput(GetModuleHandle(NULL), GetHWND(), GetInputEngine(), m_pjoystickImage);

        //
        // Initialize VT.
        //
        LogStartupStep("controls set up");

        m_cVTVersion = 0;
        m_hwndVTEdit = ::CreateWindow(TEXT("EDIT"),
                                        TEXT("VTEdit"),
                                        0,
                                        0,
                                        0,
                                        0,
                                        0,
                                        TrekWindow::GetHWND(),
                                        NULL,
                                        GetModuleHandle(NULL),
                                        NULL);

        //
        // Load saved settings
        //

        if (!LoadPreference("CensorChats", TRUE))
            ToggleCensorChats();
        if (LoadPreference ("PreferChaseView", FALSE))
            ToggleStickyChase ();
        if (!LoadPreference("FilterChatsToAll", TRUE))
            ToggleFilterChatsToAll();
        if (!LoadPreference("FilterQuickComms", TRUE))
            ToggleFilterQuickComms();
		if (!LoadPreference("FilterUnknownChats", TRUE))
            ToggleFilterUnknownChats(); //TheBored 30-JUL-07: Filter Unknown Chat patch
		if (!LoadPreference("LinearControlResponse", FALSE)) // BT - 8/17 Set to quadratic by default.
            ToggleLinearControls();
        if (!LoadPreference("Environment", TRUE) || IsWine())  //imago 9/19/09 force env in wine 8/16/09
            ToggleEnvironment();
        if (!LoadPreference("Posters", TRUE))
            TogglePosters();
        if (!LoadPreference("Stars", TRUE))
            ToggleStars();
        if (!LoadPreference("Strobes", TRUE))
            ToggleStrobes();
        if (!LoadPreference("Trails", TRUE))
            ToggleTrails();
        if (!LoadPreference("Bounds", TRUE))
            ToggleBounds();
        if (!LoadPreference("TransparentObjects", TRUE))
            ToggleTransparentObjects();
        SetSmoke (LoadPreference ("SmokeEffects", 3));
        if (!LoadPreference("Lens Flare", TRUE))
            ToggleLensFlare();
        if (!LoadPreference("BidirectionalLighting", TRUE))
            ToggleBidirectionalLighting();
        if (!LoadPreference("ChatHistory", TRUE))
            ToggleChatHistoryHUD();
        if (!LoadPreference("CenterHUD", TRUE))
            ToggleCenterHUD();
        if (!LoadPreference("TargetHUD", TRUE))
            ToggleTargetHUD();
        //if (LoadPreference("SoftwareHUD", FALSE))  //All we need with two styles //Student 7/28/2022 loading preference elsewhere
        //    CycleStyleHUD();
		SetDeadzone(LoadPreference("DeadZone", 5)); //ToggleLargeDeadZone(); //Imago updated 7/8/09 // BT 8/17 - Small deadzone default.
		SetRadarLOD(LoadPreference("RadarLOD", 0)); //Imago updated 7/8/09 #24 (Gamma, VirtualJoystick, RadarLOD, ShowGrid)
		if (LoadPreference("ShowGrid", FALSE))
			ToggleShowGrid();
		SetGamma(LoadPreference("Gamma", "1.13"));
	    if (LoadPreference("VirtualJoystick", TRUE)) // BT - 10/17 - Enable virtual JS by default, not many people have joysticks now-a-days.
			ToggleVirtualJoystick();

		ToggleFilterLobbyChats(LoadPreference("FilterLobbyChats", 0)); //TheBored 25-JUN-07: Mute lobby chat patch // mmf 04/08 default this to 0

		// #294 - Turkey
		SetChatLines(LoadPreference("ChatLines", c_cChatLinesStart));

        SetChatFontSize(LoadPreference("ChatSize", 2));

		/* pkk May 6th: Disabled bandwidth patch
		ToggleBandwidth(LoadPreference("Bandwidth",32)); // w0dk4 June 2007: Bandwith Patch - Increase default to max Imago 8/10*/

        //
        // Help
        //

        InitializeHelp();

        // initialize the bad words filters
        LoadBadWords ();
        LogStartupStep("settings and help loaded");

        m_pmissileLast = 0;

        //
        // intro.avi video moved up
        //
		TRef<Screen> introscr = CreateHomeScreen();
		SetUiScreen(introscr);
        LogStartupStep("home screen built");
        m_screen = ScreenIDIntroScreen;
        RestoreCursor();

        auto pShowIntroMovie = m_pConfiguration->GetBool("Ui.ShowStartupIntroMovie", false);
        if (pShowIntroMovie->GetValue()) {
            //only show on first run
            pShowIntroMovie->SetValue(false);

            ZString pathMovieStr = "";

            // To make a movie that is compatible with the movie player, use this ffmpeg command line: 
            // ffmpeg.exe -i original.avi -q:a 1 -q:v 1 -vcodec mpeg4 -acodec wmav2 intro_movie.avi
            pathMovieStr = GetModeler()->GetArtPath() + "/intro_movie.avi";

            HANDLE hDDVidThread = PlayMovieClip(bMovies, CD3DDevice9::Get()->IsWindowed(), pathMovieStr);

            if (hDDVidThread != NULL)
            {
                WaitForSingleObject(hDDVidThread, INFINITE);
                CloseHandle(hDDVidThread);
            }

            if (!CD3DDevice9::Get()->IsWindowed()) {
                ::ShowWindow(GetHWND(), SW_SHOWMAXIMIZED);
            }
        }
    }

    void InitializeImages()
    {
        m_pwrapImageTop = new WrapImage(Image::GetEmpty());
        m_pwrapImageLOD = new WrapImage(Image::GetEmpty());
		m_pwrapImageHelp = new WrapImage(Image::GetEmpty());

        m_pgroupImage = new GroupImage();
        m_pgroupImage->AddImage(m_pjoystickImage);
        m_pgroupImage->AddImage(m_pwrapImageLOD);
        m_pmatchCount = CreateMatchCount(GetScreenRectValue());
        m_pgroupImage->AddImage(m_pmatchCount->GetImage());
        m_pgroupImage->AddImage(GetPopupContainer()->GetImage());
        m_pgroupImage->AddImage(m_pwrapImageHelp);
        m_pgroupImage->AddImage(m_pwrapImageTop);
        SetImage(m_pgroupImage);
    }

    void SetCursor(const char* pszCursor)
    {
        if (m_pszCursor != pszCursor)       //Assume they are all static strings that are combined so pointers are all we need
        {
            m_pszCursor = pszCursor;

            if (GetCursorImage() != Image::GetEmpty())
                RestoreCursor();
        }
    }

    // With the newer home screen or the Modern style, so that the pointer doesn't change between screens
    bool WantsModernPointers()
    {
        return (m_pUseOldUi && !m_pUseOldUi->GetValue()) || IsModernHUD();
    }

    Image* GetPointerImage(const char* pszCursor)
    {
        TRef<Image>& pimage = m_pointers[pszCursor];
        if (!pimage)
        {
            TRef<Image> pimageOld;
            CastTo(pimageOld, (Value*)GetModeler()->GetNameSpace("cursor")->FindMember(pszCursor));
            assert(pimageOld);
            pimage = CreatePointerImage(pszCursor, pimageOld, [this]() { return WantsModernPointers(); });
        }
        return pimage;
    }

    void RestoreCursor()
    {
        SetCursorImage(GetPointerImage(m_pszCursor));
    }

    void SetWaitCursor()
    {
        SetCursorImage(GetPointerImage(AWF_CURSOR_WAIT));
    }

    void SavePreference(const ZString& szName, DWORD dwValue)
    {
        GetConfiguration()->SetIntValue(std::string(szName), (int)dwValue);
    }

    DWORD LoadPreference(const ZString& szName, DWORD dwDefault)
    {
        return (DWORD)GetConfiguration()->GetIntValue(std::string(szName), (int)dwDefault);
    }

    void SavePreference(const ZString& szName, const ZString& strValue)
    {
        GetConfiguration()->SetStringValue(std::string(szName), std::string(strValue));
    }

    ZString LoadPreference(const ZString& szName, const ZString& strDefault)
    {
        return GetConfiguration()->GetStringValue(std::string(szName), std::string(strDefault)).c_str();
    }

	bool IsWine() { //Imago 8/17/09
		HKEY hKey;
		if (ERROR_SUCCESS == ::RegOpenKeyEx(HKEY_LOCAL_MACHINE, "Software\\Wine", 0, KEY_READ, &hKey)) {
			::RegCloseKey(hKey);
			return true;
		}
		return false;
	}

    void Terminate()
    {
		SetGamma(ZString(GetEngine()->GetGammaLevel())); //imago 7/8/09 #24

        //
        // Terminate VT.
        //
        if (NULL != m_hwndVTEdit)
        {
            if (TRUE == ::DestroyWindow(m_hwndVTEdit))
                m_hwndVTEdit = NULL;
        }

        // close all popups (a potential circular reference)
        if (!GetPopupContainer()->IsEmpty())
            GetPopupContainer()->ClosePopup(NULL);
        m_pmessageBox = NULL;
        m_pmessageBoxLockdown= NULL;

        m_pClientEventSource->RemoveSink(m_pClientEventSink);

        RemoveKeyboardInputFilter(GetPopupContainer());
        RemoveKeyboardInputFilter(m_pkeyboardInputFilter);

        if (m_pscreen)
            m_pscreen->OnClose();

        trekClient.Terminate();
        trekClient.DisconnectLobby(); // still connected during a game, see LoginHelper::KeepLobbyForGame

		//imago removed for Visual Studio 2008 Express users (lacks ATL/COM) - we're not using TM7 anyways 6/22/09
        // clean up after the training mission if we need to
        //extern  void KillTrainingStandaloneGame (void);
        //KillTrainingStandaloneGame ();

        m_mapAnimatedImages.SetEmpty();

        TerminateGameStateContainer();
        DropGameSetup();
        m_pwrapImageTop->SetImage(Image::GetEmpty());
        m_pimageScreen     = NULL;
        m_pscreen          = NULL;
        SetCaption(NULL);

		// BT - 10/17 - Fixing 8982261	211206	allegiance.exe	allegiance.exe	tvector.h	362	13	0	Win32 StructuredException at 0058C1DA : UNKNOWN	2017-10-08 14:33:29	0x0018C1DA	10	UNKNOWN
		// Not sure why we need to set the image to empty when the window is closing down anyway. 
		// This causes a crash on some machines as the underlying TVector is already gone when this part of the code
		// is reached. 
		if (m_screen == ScreenIDCombat)
		{
			SetImage(Image::GetEmpty());
			m_pwrapImageConsole->SetImage(Image::GetEmpty());
			m_pwrapImageTop->SetImage(Image::GetEmpty());
		}

        m_pgeoScene          = NULL;
        m_pcamera            = NULL;
        m_pcameraPosters     = NULL;
        //m_pcameraTurret      = NULL;
        m_pimageScene        = NULL;
        m_pcameraCockpit     = NULL;
        m_pwrapGeoCockpit    = NULL;
        m_pimageCockpit      = NULL;
        m_pwrapImageCockpit  = NULL;
        m_pgeoCockpit        = NULL;
        m_pgeoDebris         = NULL;
        m_pimageStars        = NULL;
        m_pimageEnvironment  = NULL;
        m_pimageBlack        = NULL;
        //m_pimageTurret       = NULL;
        m_pimageLensFlare    = NULL;
        m_pwrapImageHudGroup = NULL;
        m_pwrapImageComm     = NULL;
        m_pwrapImageRadar    = NULL;
        m_pwrapImageConsole  = NULL;
        m_pgroupImageHUD     = NULL;
        m_pconsoleImage      = NULL;
        m_pradarImage        = NULL;
        m_pgroupImage        = NULL;
        m_pgroupImage3D      = NULL;
        m_pliveWindow        = NULL;
        DropLiveView();
        m_pconsoleImage = NULL;

        m_vSoundMap.SetEmpty();
        m_vsonicChats.SetEmpty();
        m_pqcmenuMain = NULL;
        m_psoundmutexSal->Reset();
        m_psoundmutexVO->Reset();

        m_pmatchCount = NULL;
        m_pUiEngine = NULL;
        UiEngine::SetSoundGain(NULL);
        m_pSoundEngine = NULL;
        m_ptrekInput = NULL;
    }

    void OnClose()
    {
        Terminate();
        EngineWindow::OnClose();
    }

    void CloseMessageBox ()
    {
        m_pmessageBox = NULL;
    }

    void DoClose()
    {
        PostMessage(WM_CLOSE);
    }

    TRef<IMessageBox> m_pmessageBox;

    void StartClose()
    {
		DoClose();
    }

    bool OnEvent(IIntegerEventSource* pevent, int value)
    {
        if (pevent == m_peventLOD) {
            ThingGeo::SetLODBias(((float)value) / 100);
        }
        return true;
    }

    void DoQuitMission()
    {
        if (Training::IsTraining ())
        {
            Training::EndMission ();
            Training::SetSkipPostSlideshow ();
        }
        else if (Slideshow::IsInSlideShow ())
        {
            screen (ScreenIDTrainScreen);
        }
        else
        {
            trekClient.QuitMission();

            SetWaitCursor();
            TRef<IMessageBox> pmsgBox = CreateMessageBox("Quitting team...", NULL, false, false, 1.0f);
            GetPopupContainer()->OpenPopup(pmsgBox, false);
        }
    }

    class QuitMissionSink : public IIntegerEventSink {
    public:
        TrekWindowImpl* m_pwindow;

        QuitMissionSink(TrekWindowImpl* pwindow) :
            m_pwindow(pwindow)
        {
        }

        bool OnEvent(IIntegerEventSource* pevent, int value)
        {
            if (value == IDOK) {
                m_pwindow->DoQuitMission();
            }
            return false;
        }
    };

    void StartQuitMission()
    {
        TRef<IMessageBox> pmessageBox;
        if (Training::IsTraining() || Slideshow::IsInSlideShow())
            pmessageBox = CreateMessageBox("Quit the Current Training Mission?", NULL, true, true);
        else
            pmessageBox = CreateMessageBox("Quit the Current Game?", NULL, true, true);
        pmessageBox->GetEventSource()->AddSink(new QuitMissionSink(this));
        GetPopupContainer()->OpenPopup(pmessageBox, false);
    }

    TrekInput*  GetInput(void)
    {
        return m_ptrekInput;
    }

    void SetLightDirection(const Vector& direction)
    {
        m_pimageLensFlare->SetLightDirection(direction);
        m_pimageScene->SetLightDirection(direction);
    }

    void SetCluster(IclusterIGC*   pcluster)
    {
        if (pcluster)
        {
            m_pCommandGeo->SetCluster(pcluster);
            m_pgeoScene->SetGeo(pcluster->GetClusterSite()->GetGroupScene());
            m_pwrapImagePostersInside->SetImage(pcluster->GetClusterSite()->GetPosterImage());
            m_pimageEnvironment->SetGeo(
                CreateCopyModeGeo(
                    pcluster->GetClusterSite()->GetEnvironmentGeo()
                )
            );
            m_pimageStars->SetCount(pcluster->GetStarSeed(), pcluster->GetNstars());

            m_color = pcluster->GetLightColor();
            m_colorAlt = pcluster->GetLightColorAlt();
            m_ambientLevel = pcluster->GetAmbientLevel();
            m_ambientLevelBidirectional = pcluster->GetBidirectionalAmbientLevel();

            SetLightDirection(pcluster->GetLightDirection());
            UpdateBidirectionalLighting();

            if (KeepsBaseScreen())
            {
                // the live base asked for this view, and nobody left the command view
            }
            else
            {
                // show the 3D view
                m_pwrapImageBackdrop->SetImage(m_pgroupImage3D);

                // if they switched away from command view before the cluster could be displayed...
                if (trekClient.GetViewCluster() && (m_viewmode == vmHangar || m_viewmode == vmLoadout))
                {
                    // put them back in command mode
                    SetViewMode(vmCommand);
                }
            }
        }
        else if (IsShowingLiveBase())
            ShowLiveView();

        m_pnumberIsGhost->SetValue(trekClient.GetShip()->IsGhost() ? 1.0f : 0.0f);
    }

    // The new hangar's screen in front of the sector that shows, if there is one. The screen stays where it is when that changes, so a
    // button that is held down isn't lost.
    void ShowLiveView()
    {
        if (!m_pimageScreen || !m_pconsoleImage)
            return; // another screen of the game is about to open
        if (!m_pwrapImageLiveSector)
            m_pwrapImageLiveSector = new WrapImage(Image::GetEmpty());
        m_pwrapImageLiveSector->SetImage(trekClient.GetCluster() ? (Image*)m_pgroupImage3D : Image::GetEmpty());
        if (!m_pimageLiveView || m_pimageInLiveView != m_pimageScreen)
        {
            // between the panels the mouse picks ships and gives orders, as in the command view
            m_pimageLiveView = new GroupImage(PanelAreas::CreateWatchedImage(m_pimageScreen), m_pconsoleImage->CreateSpacePick(),
                m_pwrapImageLiveSector);
            m_pimageInLiveView = m_pimageScreen;
        }
        if (m_pwrapImageBackdrop->GetImage() != m_pimageLiveView)
            m_pwrapImageBackdrop->SetImage(m_pimageLiveView);
    }

    void DropLiveView()
    {
        m_pwrapImageLiveSector = NULL;
        m_pimageLiveView = NULL;
        m_pimageInLiveView = NULL;
    }

    // For a sector that the server just started to show us. With the live base chosen, it can be the one that it asked for, and the player
    // can have opened the loadout or the hangar before that came. Then it goes away again, but not from inside this change.
    bool KeepsBaseScreen()
    {
        if (IsShowingNewLoadout() && HasShipSector(m_pscreen) && trekClient.GetViewCluster())
            return true; // it shows the sector in a window of its own
        const HangarView view = GetChosenHangarView();
        if ((view != HangarView::LiveSector && view != HangarView::LiveWindow) || m_pUseOldBaseUi->GetValue() || !m_pimageScreen
            || !trekClient.GetViewCluster())
            return false;
        if (IsShowingLiveWindow())
            return true; // it draws the sector itself
        if (IsShowingLiveBase())
            ShowLiveView();
        else if (m_viewmode == vmLoadout || IsShowingNewHangar())
            m_bDropView = true;
        else
            return false;
        return true;
    }

    void UpdateBackdropCentering()
    {
        if (m_pimageScreen)
            CenterScreen(m_pscreen, m_pMatrixTransformScreen);
        if (m_pscreenSetup)
            CenterScreen(m_pscreenSetup, m_pMatrixTransformSetup);
        if (m_pscreenLaunchCover)
            CenterScreen(m_pscreenLaunchCover, m_pMatrixTransformCover);
    }

    void CenterScreen(Screen* pscreen, MatrixTransform2* ptransform)
    {
        //kg- #226 - todo -factorize with above code
        {
            // center the pane on the screen
            const Rect& rectScreen = GetScreenRectValue()->GetValue();
            Point sizeScreenBeforeScaling;
            if (pscreen->GetPane())
            {
                const WinPoint& sizePane = pscreen->GetPane()->GetSize();
                sizeScreenBeforeScaling = Point(sizePane.X(), sizePane.Y());
            }
            else if (pscreen->GetImage()) {
                sizeScreenBeforeScaling = pscreen->GetImage()->GetBounds().GetRect().Size();
            }

			float scale;
			scale = std::min(rectScreen.XSize() / sizeScreenBeforeScaling.X(), rectScreen.YSize() / sizeScreenBeforeScaling.Y());

			Point pointTranslate;
			pointTranslate = Point(
				0.5 * (rectScreen.XSize() - sizeScreenBeforeScaling.X() * scale),
				0.5 * (rectScreen.YSize() - sizeScreenBeforeScaling.Y() * scale)
			);

			Matrix2 matrix = Matrix2::GetIdentity();
			matrix.SetScale(Point(scale, scale));
			matrix.Translate(pointTranslate);

			ptransform->SetValue(matrix);
		}
	}

	void contextAcceptPlayer()
	{
		if (IsWaitingToPlay())
		{
			AnswerPick(contextPlayerInfo, true);
			return;
		}
		trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmPosAck, C, POSITIONACK)
        END_PFM_CREATE
        pfmPosAck->shipID = contextPlayerInfo->ShipID();
        pfmPosAck->fAccepted = true;
        pfmPosAck->iSide = trekClient.GetSideID();
	}

	void contextRejectPlayer()
	{
		if (IsWaitingToPlay())
		{
			AnswerPick(contextPlayerInfo, false);
			return;
		}
		// if we are booting a player who is already on our team...
       if (contextPlayerInfo->SideID() == trekClient.GetSideID())
        {
            trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
            BEGIN_PFM_CREATE(trekClient.m_fm, pfmQuitSide, CS, QUIT_SIDE)
            END_PFM_CREATE
            pfmQuitSide->shipID = contextPlayerInfo->ShipID();
            pfmQuitSide->reason = QSR_LeaderBooted;
        }
        else
        {
            trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
            BEGIN_PFM_CREATE(trekClient.m_fm, pfmPosAck, C, POSITIONACK)
            END_PFM_CREATE
            pfmPosAck->shipID = contextPlayerInfo->ShipID();
            pfmPosAck->fAccepted = false;
            pfmPosAck->iSide = trekClient.GetSideID();
        }
	}

	void contextMakeLeader()
	{
		MakeLeader(contextPlayerInfo);
	}

    void MakeLeader(PlayerInfo* pplayer)
    {
        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmSetTeamLeader, CS, SET_TEAM_LEADER)
        END_PFM_CREATE
        pfmSetTeamLeader->sideID = trekClient.GetSideID();
        pfmSetTeamLeader->shipID = pplayer->ShipID();
    }

    bool IsOtherPlayer(PlayerInfo* pplayer)
    {
        return pplayer && trekClient.MyMission() && trekClient.MyPlayerInfo() && pplayer != trekClient.MyPlayerInfo() && pplayer->IsHuman();
    }

    bool CanHandOverCommand(PlayerInfo* pplayer)
    {
        return IsOtherPlayer(pplayer) && trekClient.MyMission()->GetCommandSide(trekClient.GetShipID()) != NA
            && pplayer->SideID() == trekClient.GetSideID();
    }

    bool CanMakeOwner(PlayerInfo* pplayer)
    {
        return IsOtherPlayer(pplayer) && trekClient.MyMission()->IsOwnedByPlayer() && trekClient.MyPlayerInfo()->IsMissionOwner();
    }

    void MakeOwner(PlayerInfo* pplayer)
    {
        if (!CanMakeOwner(pplayer))
            return;
        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmSetMissionOwner, CS, SET_MISSION_OWNER)
        END_PFM_CREATE
        pfmSetMissionOwner->sideID = pplayer->SideID();
        pfmSetMissionOwner->shipID = pplayer->ShipID();
    }

	void contextMute()
	{
		contextPlayerInfo->SetMute(!contextPlayerInfo->GetMute());
	}

	// BT - STEAM - Enable moderators to ban players by context menu.
	void contextKickPlayer()
	{
		char szMessageParam[CB_ZTS];
		lstrcpy(szMessageParam, "You have been moved to NOAT by an administrator.");
		trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
		BEGIN_PFM_CREATE(trekClient.m_fm, pfmQuitSide, CS, QUIT_SIDE)
			FM_VAR_PARM(szMessageParam, CB_ZTS)
			END_PFM_CREATE
			pfmQuitSide->shipID = contextPlayerInfo->ShipID();
		pfmQuitSide->reason = QSR_SwitchingSides;
	}

	// BT - STEAM - Enable moderators to ban players by context menu.
	void contextBanPlayer()
	{
		char szMessageParam[CB_ZTS];
		lstrcpy(szMessageParam, "You have been banned from this game by an administrator.");
		trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
		BEGIN_PFM_CREATE(trekClient.m_fm, pfmQuitSide, CS, QUIT_MISSION)
			FM_VAR_PARM(szMessageParam, CB_ZTS)
			END_PFM_CREATE
			pfmQuitSide->shipID = contextPlayerInfo->ShipID();
		pfmQuitSide->reason = QSR_AdminBooted;
	}
	
	void contextDockDrone() //Xynth #48 8/2010
	{
		//Spunky #250 #257
		bool docked=contextPlayerInfo->LastSeenState() == c_ssDocked; //GetStation() doesn't work here
		if (docked && !contextPlayerInfo->GetShip()->GetStayDocked() || !docked) 
			contextPlayerInfo->GetShip()->SetStayDocked(true);
 		else
			contextPlayerInfo->GetShip()->SetStayDocked(false);
	
		if (trekClient.m_fm.IsConnected())
		{
			trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
			BEGIN_PFM_CREATE(trekClient.m_fm, pfmOC, CS, ORDER_CHANGE)
			END_PFM_CREATE

			pfmOC->shipID = contextPlayerInfo->GetShip()->GetObjectID();			
			pfmOC->command = c_cmdAccepted;
			if (docked && contextPlayerInfo->GetShip()->GetStayDocked())
				pfmOC->commandID = c_cidDoNothing;
			else 
				pfmOC->commandID = c_cidGoto; 
			pfmOC->objectType = OT_invalid;
			pfmOC->objectID = NA;
		}
	}

	//Xynth #197 8/2010
	void contextChat()
	{
		GetWindow()->GetConsoleImage()->GetConsoleData()->PickShip(contextPlayerInfo->GetShip());
	}

    //////////////////////////////////////////////////////////////////////////////
    //
    // ModelerSite
    //
    //////////////////////////////////////////////////////////////////////////////

    void Error(const ZString& str)
    {
        SetFullscreen(false);
        MessageBox(str, "Error", MB_OK);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    Camera*          GetCamera()                    { return m_pcamera;                         }
    Orientation      GetCameraOrientation()         { return m_cameraControl.GetHeadOrientation() * m_cameraControl.GetOrientation();    }
    void             ResetCameraFOV()               { m_cameraControl.SetFOV(s_fDefaultFOV);    }
    Camera*          GetCameraPosters()             { return m_pcameraPosters;                  }
    ConsoleImage*    GetConsoleImage()              { return m_pconsoleImage;                   }
    Viewport*        GetViewport()                  { return m_pviewport;                       }
    Viewport*        GetPosterViewport()            { return m_pviewportPosters;                }
    int              GetRadarMode(void) const       { return int(m_pradarImage->GetRadarLOD()); }
    void             SetRadarMode(int radarMode)
    {
        m_pradarImage->SetRadarLOD (static_cast<RadarImage::RadarLOD> (radarMode));
        m_radarCockpit = radarMode;
    }

    void             SetCommandNames(int level)
    {
        m_radarCommand = level;
        if (GetViewMode() == vmCommand || IsShowingLiveBase())
            m_pradarImage->SetRadarLOD(static_cast<RadarImage::RadarLOD>(level));
        SavePreference("RadarLOD", (DWORD)level);
    }

    AsteroidAbilityBitMask  GetInvestAsteroid(void) const { return m_aabmInvest; }
    void                    SetInvestAsteroid(AsteroidAbilityBitMask aabm)  { m_aabmInvest = aabm; }

    AsteroidAbilityBitMask  GetCommandAsteroid(void) const { return m_aabmCommand; }
    void                    SetCommandAsteroid(AsteroidAbilityBitMask aabm)  { m_aabmCommand = aabm; }

    bool             GetRoundRadarMode(void) const  { return m_bRoundRadar;                     }
    CameraMode       GetCameraMode(void) const      { return m_cm;                              }

    bool             GetShowJoystickIndicator(void) const { return m_bShowJoystickIndicator; }

    /*
    void             TurretChange(void)
    {
        Mount   turret = trekClient.GetShip()->GetTurretID();

        if (turret == NA)
        {
            m_pwrapImageTurret->SetImage(Image::GetEmpty());
            m_pgeoTurret = Geo::GetEmpty();
        }
        else
        {
            IshipIGC*   pshipParent = trekClient.GetShip()->GetParentShip();
            assert (pshipParent);

            float   minDot = pshipParent->GetHullType()->GetHardpointData(turret).minDot;
            if (minDot < -0.75f)
            {
                m_pwrapImageTurret->SetImage(Image::GetEmpty());
                m_pgeoTurret = Geo::GetEmpty();
            }
            else
            {
                m_pgeoTurret = CreateWireSphereGeo(pshipParent->GetHullType()->GetHardpointData(turret).minDot, 32);
            }
        }
        m_pimageTurret =
            new GeoImage(new TransformGeo(m_pgeoTurret, m_pmtTurret),
                         m_pviewportTurret, false);
    }
    */

    bool IsValid()
    {
        return EngineWindow::IsValid();
    }

    void ShowWebPage(const char* szURL)
    {
		//
		// WLP - 2005 removed line below - this overrides all web pages to alleg.net for now
		//  the compare doesn't work anyway
		//   if (szURL[0] == '\0')
		if (szURL[0] == '\0')
			szURL = "https://www.freeallegiance.org/forums"; // BT - 9/17 updated dead link to point to forums instead.

        ShellExecute(NULL, NULL, szURL, NULL, NULL, SW_SHOWNORMAL);
    }

    #define idmConfigure         3
    #define idmView              5
    #define idmOptions           6
    #define idmHelp              7
    #define idmExitGame          8
    #define idmEngineOptions     9
    #define idmSoundOptions      10
    #define idmGameOptions       11
    #define idmExitApp           12
    #define idmGameDetails       13
	#define idmVersion           14 // TE: Added Version menu
	#define idmTags				 15 // BT - STEAM - Let the user select thier group tag.

    #define idmChannelN          101
    #define idmChannelShow       102
    #define idmChannelHide       103
    #define idmChannelRename     104

    #define idmCommSend          201
    #define idmCommMuzzle        202
    #define idmCommUnMuzzle      203

    #define idmEquipmentN        301
    #define idmEquipmentMount    302
    #define idmEquipmentDismount 303
    #define idmEquipmentDrop     304

    #define idmWeaponN           401
    #define idmWeaponMount       402
    #define idmWeaponDismount    403
    #define idmWeaponDrop        404

    #define idmCMGameState       501
    #define idmCMCombat          502
    #define idmCMCommand         503
    #define idmCMSector          504
    #define idmCMLoadout         505
    #define idmCMTeamPane        506

    #define idmSound                       601
    #define idmTogglePosters               602
    #define idmToggleDebris                603
    #define idmToggleStars                 604
    #define idmToggleStrobes               605
    #define idmToggleLensFlare             606
    #define idmToggleTrails                609
    #define idmToggleEnvironment           611
    #define idmToggleBidirectionalLighting 612
    #define idmToggleChatHistoryHUD        614
    #define idmToggleCenterHUD             615
    #define idmToggleTargetHUD             616
    #define idmStyleHUD                    618
    #define idmToggleCensorChats           619
    #define idmToggleLinearControls        620
    #define idmToggleSmoke                 621
    #define idmToggleBounds                622
    #define idmToggleTransparentObjects    623
    #define idmFilterChatsToAll            624
    #define idmFilterQuickComms            625
    #define idmFilterLobbyChats            626
    #define idmToggleLargeDeadZone         627
    #define idmToggleVirtualJoystick       628
    #define idmToggleFlipY                 629
    #define idmToggleStickyChase           630
    #define idmToggleEnableFeedback        631
    #define idmMaxTextureSize              632 // yp Your_Persona August 2 2006 : MaxTextureSize Patch
    #define idmPings                       633 // w0dk4 player-pings feature
    #define idmHangar                      634 // back to base in a waiting room
    #define idmToggleContributeLoot        643 // whether docked cash goes to the commander
    #define idmStartMatch                  650 // ends a waiting room and starts its match
    #define idmGameSetup                   651 // the classic setup screens over a waiting room
    #define idmVolunteer                   652 // to command a team in the match after a waiting room
    #define idmDecline                     653
    #define idmYourTeam                    654 // these three are submenus
    #define idmJoinFriend                  655
    #define idmTeamPlayers                 656
    #define idmPickAutoAccept              657
    #define idmReady                       658 // for the match after a waiting room
    #define idmLeaveGameSetup              659 // from those screens back to the waiting room
    /* pkk May 6th: Disabled bandwidth patch
    #define idmBandwidth		       634 // w0dk4 June 2007: Bandwith Patch */
    #define	idmMuteFilterOptions		 635 //TheBored 30-JUL-07: Filter Unknown Chat patch
    #define idmFilterUnknownChats		 636 //TheBored 30-JUL-07: Filter Unknown Chat patch
	#define idmScrollbar				 637 // #294 - Turkey
	#define idmIncreaseChatLines		 638 // #294 - Turkey
	#define idmReduceChatLines			 639 // #294 - Turkey
	#define idmCycleTimestamp			 640 // #294 - Turkey
    #define idmCycleChatSize      642 //Student - Add adjustable chat size

    #define idmResetSound           701
    #define idmSoundQuality         702
    #define idmSoundHardware        703
    #define idmToggleMusic          704
    #define idmMusicVolumeUp        705
    #define idmMusicVolumeDown      706
    #define idmSFXVolumeUp          707
    #define idmSFXVolumeDown        708
    #define idmVoiceOverVolumeUp    709
    #define idmVoiceOverVolumeDown  710
	#define idmUseDSound8           711

	#define idmContextAcceptPlayer	801
	#define idmContextRejectPlayer	802
	#define idmContextMakeLeader	803
	#define idmContextMutePlayer	804

	//imago 6/30/09
	#define idmDeviceOptions		805
	#define idmAA					806
	#define idmMip					807
	#define idmPack					808
	#define idmVsync				810
	
    //Imago 7/10
    #define idmFFOptions            811
    #define idmFFGainUp             812
    #define idmFFGainDown           813
    #define idmFFAutoCenter         814

	
	//Xynth #48 8/2010
	#define idmContextDockDrone		815
	//Xynth #197 8/2010
	#define idmContextChat			816
	#define idmContextMakeOwner		831 // of a waiting-room game
	#define idmContextJoinFriend	832 // in a waiting room

	// one for each team or player in those submenus
	#define idmPickAnyTeam		1100
	#define idmPickTeam0		1101
	#define idmJoinFriend0		1200
	#define idmAcceptPick0		1300
	#define idmRejectPick0		1400
	#define idmPicksEnd			1500

	//Imago 8/10 #215
	#define idmMouseOptions		817
	#define idmMouseSensUp		818
	#define idmMouseSensDown	819
	#define idmMouseAccel		820
	#define idmWheelDelay		821 //Spunky #282

    #define idmOldUi	        823

    #define idmShowJoystickIndicator 824

    #define idmNewBaseUi	    825
    #define idmLootSettingPlace 826 // whether the new hangar has the loot setting too
    #define idmModernMap        827 // the sector map of the new hangar
    #define idmModernParts      828 // the part pictures of the new loadout
    #define idmModernShips      829 // its list of ships
    #define idmModernBuy        830 // its Buy button
    #define idmModernTeams      833 // the balance buttons of the team screen
    #define idmModernChatAndMap 834 // where the Modern flying screen has its chat and map
    #define idmModernMarkerColors 835 // the colors of the radar's markers
    #define idmShipView         842 // how your ship shows while you look at a sector
    #define idmLookControls     843 // who has the mouse and the keys then, until one of the ways is chosen
    #define idmEscapeMenu       840 // which menu the Escape key opens
    #define idmOriginalColors   836 // the colors of the new screens
    #define idmLiveBase         837 // whether the new hangar shows the sector outside
    #define idmOtherSectors     848 // whether F3 shows other sectors in flight
    #define idmRadarIn3D        849 // whether F3 shows the space that our radar covers as a body

	// BT - STEAM
	#define idmCallsignTag0		900
	#define idmCallsignTag1		901
	#define idmCallsignTag2		902
	#define idmCallsignTag3		903
	#define idmCallsignTag4		904
	#define idmCallsignTag5		905
	#define idmCallsignTag6		906
	#define idmCallsignTag7		907
	#define idmCallsignTag8		908
	#define idmCallsignTag9		909
	#define idmCallsignTagNone	910 
	
	// BT - STEAM
	#define idmToken0			920
	#define idmToken1			921
	#define idmToken2			922
	#define idmToken3			923
	#define idmToken4			924

	// BT - STEAM - New player context menu options
	#define idmContextKickPlayer	1000
	#define idmContextBanPlayer		1001
	
	/* SR: TakeScreenShot() grabs an image of the screen and saves it as a 24-bit
	 * bitmap. Filename is determined by the user's local time.
	 * Author: Stain_Rat
	 */
	void TakeScreenShot()
	{
		// BT - STEAM - When the user attempts to take a screen shot inside of Alleg, trigger the steam overlay to do it instead.
		SteamScreenshots()->TriggerScreenshot();
		return; 

		////capturing screen size this way (instead of using a native GDI call) will create
		////windowed screen shots which look like they were taken with the game running
		////in full screen mode.
		//Point currentResolution = GetRenderRectValue()->GetValue().Size();
		//int screenX = currentResolution.X();
		//int screenY = currentResolution.Y();

		//HDC hDesktopDC = GetDC();
		//HDC hCaptureDC = CreateCompatibleDC(hDesktopDC);
		//void* DIBBitValues;
		//BITMAPINFO bmpInfo = {0};

		////build up the BITMAPINFOHEADER
		//bmpInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		//bmpInfo.bmiHeader.biWidth = screenX;
		//bmpInfo.bmiHeader.biHeight = screenY;
		//bmpInfo.bmiHeader.biPlanes = 1;
		//bmpInfo.bmiHeader.biBitCount = 24;
		//bmpInfo.bmiHeader.biCompression = BI_RGB;

		//HBITMAP hCaptureBitmap = CreateDIBSection(hDesktopDC, &bmpInfo, DIB_RGB_COLORS, &DIBBitValues, NULL, NULL);
		//SelectObject(hCaptureDC, hCaptureBitmap);
		//BitBlt(hCaptureDC, 0, 0, screenX, screenY, hDesktopDC, 0, 0, SRCCOPY);

		////populates bmpInfo.bmiHeader.biSizeImage with the actual size
		//GetDIBits(hDesktopDC, hCaptureBitmap, 0, 0, NULL, &bmpInfo, DIB_RGB_COLORS);

		////build up the BITMAPFILEHEADER
		//BITMAPFILEHEADER bmpFileHeader = {0};
		//bmpFileHeader.bfType = 'MB';
		//bmpFileHeader.bfSize = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + bmpInfo.bmiHeader.biSizeImage;
		//bmpFileHeader.bfReserved1 = 0;
		//bmpFileHeader.bfReserved2 = 0;
		//bmpFileHeader.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);

		////create a filename for our screenshot using the local time
		//SYSTEMTIME sysTimeForName;
		//GetLocalTime(&sysTimeForName);
		//ZString scrnShotName = sysTimeForName.wYear;
		//scrnShotName += "-";
		//scrnShotName += sysTimeForName.wMonth;
		//scrnShotName += "-";
		//scrnShotName += sysTimeForName.wDay;
		//scrnShotName += "_";
		//scrnShotName += sysTimeForName.wHour;
		//scrnShotName += ".";
		//scrnShotName += sysTimeForName.wMinute;
		//scrnShotName += ".";
		//scrnShotName += sysTimeForName.wSecond;
		//scrnShotName += ".";
		//scrnShotName += sysTimeForName.wMilliseconds;
		//scrnShotName += ".bmp";

		//FILE* outputFile;
		//outputFile = fopen(scrnShotName,"wb");
		////write the BITMAPFILEHEADER, BITMAPINFOHEADER, and bimap bit values to create the *.bmp
		//fwrite(&bmpFileHeader, sizeof(BITMAPFILEHEADER), 1, outputFile);
		//fwrite(&bmpInfo.bmiHeader, sizeof(BITMAPINFOHEADER), 1, outputFile);
		//fwrite(DIBBitValues, bmpInfo.bmiHeader.biSizeImage, 1, outputFile);
		//fclose(outputFile);

		//ReleaseDC(hDesktopDC);
		//DeleteDC(hCaptureDC);
		//DeleteObject(hCaptureBitmap);
	}

	// BT - STEAM - TODO Move these to where the other globals are hiding?
	CallsignTagInfo m_currentCallsignTag;
#ifdef STEAM_APP_ID
	SteamClans m_availableSteamClans;
#endif

    bool IsSteamGroupLoading()
    {
#ifdef STEAM_APP_ID
        return m_availableSteamClans.IsLoading(m_currentCallsignTag.m_steamGroupID);
#else
        return false;
#endif
    }

    void WaitForSteamGroup()
    {
#ifdef STEAM_APP_ID
        m_availableSteamClans.WaitFor(m_currentCallsignTag.m_steamGroupID);
#endif
    }

    // Flying in a waiting room, and not as a gunner in someone else's ship.
    bool CanReturnToHangar()
    {
        return trekClient.MyMission() && trekClient.MyMission()->IsWaitingRoom() && trekClient.IsInGame()
            && trekClient.GetShip()->GetCluster() && !trekClient.GetShip()->GetParentShip();
    }

    void ReturnToHangar()
    {
        if (!CanReturnToHangar())
            return;

        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmHangarReq, C, HANGAR_REQ)
        END_PFM_CREATE
    }

    bool CanStartMatch()
    {
        return trekClient.MyMission() && trekClient.MyMission()->IsWaitingRoom() && trekClient.IsInGame()
            && trekClient.MyPlayerInfo() && trekClient.MyPlayerInfo()->IsMissionOwner();
    }

    void StartMatch()
    {
        if (!CanStartMatch())
            return;
        if (m_pscreenSetup && m_pscreenSetup->SavesBeforeStart())
            return; // it calls this again once the server has what was changed

        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmStartGame, C, START_GAME)
        END_PFM_CREATE
        debugf("Waiting room: asking the server to start the match\n");
        LocalTest::OnStartAsked();
    }

    // The countdown and the ready check can start the match while the owner is changing something. So the server knows while there is something
    // that isn't saved, and asks for it before the start (bAsked).
    void TellUnsavedSetup(bool bAsked = false)
    {
        if (!CanStartMatch())
        {
            m_bUnsavedTold = false; // the server forgets it too
            return;
        }
        const bool bUnsaved = m_pscreenSetup && m_pscreenSetup->HasUnsavedSetup();
        if (bAsked && bUnsaved)
        {
            debugf("Game setup: the match is about to start, so the changes are saved\n");
            m_pscreenSetup->SaveSetup();
        }
        else if (bAsked || bUnsaved != m_bUnsavedTold)
        {
            trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
            BEGIN_PFM_CREATE(trekClient.m_fm, pfmUnsaved, CS, SETUP_UNSAVED)
            END_PFM_CREATE
            pfmUnsaved->bUnsaved = m_bUnsavedTold = bUnsaved;
        }
    }

    bool ReturnsToWaitingRoom()
    {
        // The home screen we came from decides, and not the setting: that can change during the match, and then it only counts
        // for the next home screen.
        return trekClient.IsWaitingRoomNext() && !m_bOldHomeMade && trekClient.MyMission() && trekClient.MyPlayerInfo();
    }

    bool AskForWaitingRoom()
    {
        // the server takes everyone off their team first
        if (!ReturnsToWaitingRoom() || trekClient.GetSideID() != SIDE_TEAMLOBBY)
            return false;

        // as the home screen does (LoginHelper::AskForPlacement)
        const int wing = trekClient.GetSavedWingAssignment();
        trekClient.SetWing(wing == NA ? 1 : wing);

        debugf("Next waiting room: asking the server to let us in\n");
        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmPlacementReq, C, PLACEMENT_REQ)
        END_PFM_CREATE
        return true;
    }

    bool IsWaitingToPlay()
    {
        return trekClient.MyMission() && trekClient.MyMission()->IsWaitingRoom() && trekClient.IsInGame() && trekClient.MyPlayerInfo();
    }

    bool CanConfirmReady()
    {
        if (!IsWaitingToPlay())
            return false;
        MissionInfo* pmission = trekClient.MyMission();
        return pmission->IsReadyCheckRunning() ? !pmission->IsReadyForMatch(trekClient.GetShipID()) : pmission->HasMissedReadyCheck();
    }

    void ConfirmReady()
    {
        if (!CanConfirmReady())
            return;

        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmReadyConfirm, CS, READY_CONFIRM)
        END_PFM_CREATE
        pfmReadyConfirm->shipID = trekClient.GetShipID();
    }

    bool CanVolunteer()
    {
        return IsWaitingToPlay() && !trekClient.MyMission()->HasVolunteered(trekClient.GetShipID());
    }

    void SetCommandWish(bool bCommand)
    {
        if (!IsWaitingToPlay())
            return;

        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmCommandWish, C, COMMAND_WISH)
        END_PFM_CREATE
        pfmCommandWish->bCommand = bCommand;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Picking a team of the match in a waiting room
    //
    //////////////////////////////////////////////////////////////////////////////

    enum { c_cMenuPlayers = 25 };           // more don't fit on a small screen. The chat commands have no limit
    std::vector<ShipID> m_menuPlayers;      // who the items of the open submenu are for

    ZString GetMatchTeamName(SideID sideID)
    {
        const GameSetup* psetup = trekClient.MyMission()->GetSetup();
        return psetup && sideID >= 0 && sideID < c_cSidesMax ? CensorBadWords(ZString(psetup->rgszName[sideID])) : ZString("any team");
    }

    void SendTeamPick(SideID sideID, ShipID shipidFriend)
    {
        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmTeamPick, C, TEAM_PICK)
        END_PFM_CREATE
        pfmTeamPick->sideID = sideID;
        pfmTeamPick->shipidFriend = shipidFriend;
    }

    void PickTeam(SideID sideID)
    {
        if (IsWaitingToPlay())
            SendTeamPick(sideID, NA);
    }

    bool CanJoinFriend(PlayerInfo* pplayer)
    {
        return IsWaitingToPlay() && IsOtherPlayer(pplayer) && pplayer->SideID() == trekClient.GetSideID()
            && !trekClient.MyMission()->HasVolunteered(trekClient.GetShipID());
    }

    void JoinFriend(PlayerInfo* pplayer)
    {
        if (CanJoinFriend(pplayer))
            SendTeamPick(NA, pplayer->ShipID());
    }

    // The team we decide about for this player, or NA.
    SideID GetAnswerSide(PlayerInfo* pplayer)
    {
        return IsWaitingToPlay() && IsOtherPlayer(pplayer) && pplayer->SideID() == trekClient.GetSideID()
            ? trekClient.MyMission()->GetCommandSide(trekClient.GetShipID()) : NA;
    }

    bool CanAcceptPick(PlayerInfo* pplayer)
    {
        const SideID sideID = GetAnswerSide(pplayer);
        if (sideID == NA)
            return false;
        const MissionInfo::TeamPick pick = trekClient.MyMission()->GetTeamPick(pplayer->ShipID());
        return pick.IsRefused(sideID) || (pick.sideID == sideID && !pick.bAccepted);
    }

    bool CanRejectPick(PlayerInfo* pplayer)
    {
        const SideID sideID = GetAnswerSide(pplayer);
        return sideID != NA && !trekClient.MyMission()->GetTeamPick(pplayer->ShipID()).IsRefused(sideID);
    }

    // What rejecting this player is called: they ask for our team, have a place on it, or could get one.
    ZString GetRejectText(PlayerInfo* pplayer)
    {
        const MissionInfo::TeamPick pick = trekClient.MyMission()->GetTeamPick(pplayer->ShipID());
        return pick.sideID != GetAnswerSide(pplayer) ? "Keep off our team" : pick.bAccepted ? "Remove from our team" : "Reject";
    }

    void AnswerPick(PlayerInfo* pplayer, bool bAccept)
    {
        const SideID sideID = GetAnswerSide(pplayer);
        if (sideID == NA)
            return;

        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmPosAck, C, POSITIONACK)
        END_PFM_CREATE
        pfmPosAck->shipID = pplayer->ShipID();
        pfmPosAck->fAccepted = bAccept;
        pfmPosAck->iSide = sideID;
    }

    void SetPickAutoAccept(bool bAccept)
    {
        const SideID sideID = IsWaitingToPlay() ? trekClient.MyMission()->GetCommandSide(trekClient.GetShipID()) : NA;
        if (sideID == NA)
            return;

        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmAutoAccept, CS, AUTO_ACCEPT)
        END_PFM_CREATE
        pfmAutoAccept->iSide = sideID;
        pfmAutoAccept->fAutoAccept = bAccept;
    }

    ZString GetPickText(const MissionInfo::TeamPick& pick)
    {
        if (pick.sideID != NA)
            return GetMatchTeamName(pick.sideID) + (pick.bAccepted ? "" : ", asked");
        PlayerInfo* pfriend = trekClient.FindPlayer(pick.shipidFriend);
        return pfriend ? ZString("with ") + pfriend->CharacterName() : ZString("any team");
    }

    void AddTeamItems(IMenu* pmenu)
    {
        pmenu->AddMenuItem(idmYourTeam, "Your team: " + GetPickText(trekClient.MyMission()->GetTeamPick(trekClient.GetShipID())), 'T', m_psubmenuEventSink);
        pmenu->AddMenuItem(idmJoinFriend, "Join a friend's team", 'J', m_psubmenuEventSink);
        const SideID sideCommand = trekClient.MyMission()->GetCommandSide(trekClient.GetShipID());
        if (sideCommand != NA)
        {
            const int cAsking = trekClient.MyMission()->CountPickRequests(sideCommand);
            pmenu->AddMenuItem(idmTeamPlayers, "Who plays on " + GetMatchTeamName(sideCommand)
                + (cAsking > 0 ? ZString(" (") + ZString(cAsking) + " asking)" : ZString()), 'C', m_psubmenuEventSink);
        }
    }

    void AddPickItems(IMenu* pmenu, int idm)
    {
        MissionInfo* pmission = trekClient.MyMission();
        const GameSetup* psetup = IsWaitingToPlay() ? pmission->GetSetup() : nullptr;
        m_menuPlayers.clear();
        if (!psetup)
            return; // it just ended

        const MissionInfo::TeamPick pickOurs = pmission->GetTeamPick(trekClient.GetShipID());
        if (idm == idmYourTeam)
        {
            pmenu->AddMenuItem(idmPickAnyTeam, "Any team", '0');
            for (SideID sideID = 0; sideID < psetup->misparms.nTeams; sideID++)
            {
                if (psetup->rgfActive[sideID])
                    pmenu->AddMenuItem(idmPickTeam0 + sideID, GetMatchTeamName(sideID) + (pickOurs.IsRefused(sideID) ? " (refused you)" : ""), '1' + sideID);
            }
            return;
        }

        if (idm == idmTeamPlayers)
            pmenu->AddMenuItem(idmPickAutoAccept, pmission->IsPickAutoAccept(pmission->GetCommandSide(trekClient.GetShipID()))
                ? "Auto accept: on" : "Auto accept: off", 'O');

        // who asks for our team comes first
        for (const bool bAsking : { true, false })
        {
            for (PlayerLink* ppl = trekClient.GetPlayerList()->first(); ppl && m_menuPlayers.size() < c_cMenuPlayers; ppl = ppl->next())
            {
                PlayerInfo* pplayer = &ppl->data();
                const MissionInfo::TeamPick pick = pmission->GetTeamPick(pplayer->ShipID());
                const bool bAsks = idm == idmTeamPlayers && pick.sideID == GetAnswerSide(pplayer) && pick.sideID != NA && !pick.bAccepted;
                if (bAsks != bAsking || (idm == idmJoinFriend ? !CanJoinFriend(pplayer) : !CanAcceptPick(pplayer) && !CanRejectPick(pplayer)))
                    continue;

                const int i = (int)m_menuPlayers.size();
                const ZString strName = pplayer->CharacterName();
                m_menuPlayers.push_back(pplayer->ShipID());
                if (idm == idmJoinFriend)
                {
                    pmenu->AddMenuItem(idmJoinFriend0 + i, strName + " (" + GetPickText(pick) + ")", i < 9 ? '1' + i : 0);
                    continue;
                }
                if (CanAcceptPick(pplayer))
                    pmenu->AddMenuItem(idmAcceptPick0 + i, "Accept: " + strName, i == 0 ? 'A' : 0);
                if (CanRejectPick(pplayer))
                    pmenu->AddMenuItem(idmRejectPick0 + i, GetRejectText(pplayer) + ": " + strName, i == 0 ? 'R' : 0);
            }
        }
        if (m_menuPlayers.empty())
            pmenu->AddMenuItem(0, idm == idmJoinFriend && pmission->HasVolunteered(trekClient.GetShipID()) ? "You command a team" : "No other players here");
    }

    // Returns false if it isn't an item of those submenus.
    bool OnPickItem(int idm)
    {
        if (idm == idmPickAutoAccept)
        {
            CloseMenu();
            if (IsWaitingToPlay())
                SetPickAutoAccept(!trekClient.MyMission()->IsPickAutoAccept(trekClient.MyMission()->GetCommandSide(trekClient.GetShipID())));
            return true;
        }
        if (idm < idmPickAnyTeam || idm >= idmPicksEnd)
            return false;

        CloseMenu();
        if (idm < idmJoinFriend0)
        {
            PickTeam(idm == idmPickAnyTeam ? NA : SideID(idm - idmPickTeam0));
            return true;
        }
        const size_t i = idm % 100;
        PlayerInfo* pplayer = i < m_menuPlayers.size() ? trekClient.FindPlayer(m_menuPlayers[i]) : nullptr;
        if (!pplayer)
            return true; // they left
        if (idm < idmAcceptPick0)
            JoinFriend(pplayer);
        else
            AnswerPick(pplayer, idm < idmRejectPick0);
        return true;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Game setup
    //
    //////////////////////////////////////////////////////////////////////////////

    // Over the whole window. The panel in the hangar leaves the game its keys, its mouse and its chat, so it doesn't count here
    bool IsGameSetupOpen() const
    {
        return IsGameSetupShown() && !m_bSetupInHangar;
    }

    bool IsGameSetupShown() const
    {
        return m_pscreenSetup != NULL;
    }

    // Whatever closes the other panels of the hangar closes this one too
    bool WantsSetupInHangar() const override
    {
        return IsShowingNewHangar() && (GetOverlayFlags() & ofGameSetup) != 0;
    }

    // The name or the password of the game has the keys. A box on top has them for itself
    bool IsTypingInSetup()
    {
        return m_bSetupInHangar && GetFocus() != m_pkeyboardInput && GetPopupContainer()->IsEmpty();
    }

    void StopTypingInSetup() override
    {
        if (IsTypingInSetup())
            SetFocus(m_pkeyboardInput);
    }

    ScreenID GetGameSetupScreen() const
    {
        return m_screenSetup;
    }

    bool CanOpenGameSetup()
    {
        return m_screen == ScreenIDCombat && trekClient.IsInGame() && trekClient.MyPlayerInfo()
            && trekClient.MyMission() && trekClient.MyMission()->GetSetup();
    }

    void OpenGameSetup()
    {
        if (!CanOpenGameSetup() || IsGameSetupShown())
            return;
        if (IsShowingNewHangar())
        {
            TurnOffOverlayFlags(c_omBanishablePanes & ~ofGameSetup);
            TurnOnOverlayFlags(ofGameSetup);
        }
        m_screenSetupNext = ScreenIDTeamScreen;
    }

    void ShowGameSetup(ScreenID s)
    {
        assert(s == ScreenIDTeamScreen || s == ScreenIDCreateMission);
        if (IsGameSetupShown())
            m_screenSetupNext = s;
    }

    void CloseGameSetup()
    {
        m_bCloseSetup = true;
    }

    // Escape leaves the game setup, whichever key opens the main menu. Boxes, lists and menus on top have had the key already, as
    // the popups come before this in the keyboard filters, and the screen keeps it while chat is being typed there. With Shift it
    // goes on to the main menu, which has a way back too.
    bool OnGameSetupKey(const KeyState& ks)
    {
        if (m_bSetupInHangar && m_pconsoleImage && m_pconsoleImage->IsComposing())
            return false; // the hangar's chat is being typed
        if (IsTypingInSetup() && EndsSetupTyping(ks.vk, ks.bDown))
        {
            StopTypingInSetup();
            return true;
        }
        if (!LeavesGameSetup(IsGameSetupShown(), ks.vk, ks.bDown, ks.bShift, ks.bControl, ks.bAlt))
            return false;
        if (!m_pscreenSetup->OnEscape())
            CloseGameSetup();
        return true;
    }

    void RefreshGameSetup()
    {
        MissionInfo* pmission = trekClient.MyMission();
        if (!IsGameSetupShown() || !pmission || !pmission->GetSetup())
            return;
        CopyGameSetup();
    }

    int CountMembers(MissionInfo* pmission)
    {
        int cMembers = pmission->GetSideInfo(SIDE_TEAMLOBBY)->GetMembers().GetCount();
        for (SideID sideID = 0; sideID < pmission->NumSides(); sideID++)
            cMembers += pmission->GetSideInfo(sideID)->GetMembers().GetCount();
        return cMembers;
    }

    void CopyGameSetup()
    {
        MissionInfo* pmission = trekClient.MyMission();
        if (!m_pmissionSetup)
            m_pmissionSetup = std::make_unique<MissionInfo>(pmission->GetCookie());
        m_pmissionSetup->CopySetup(*pmission);
        m_nSetupRevision = pmission->GetSetupRevision();
        m_nSetupMembers = CountMembers(pmission);
        m_defSetup = pmission->GetMissionDef();
    }

    // also when the owner, a commander or the players change, which aren't in the setup
    bool IsGameSetupOld()
    {
        MissionInfo* pmission = trekClient.MyMission();
        const FMD_S_MISSIONDEF& def = pmission->GetMissionDef();
        return m_nSetupRevision != pmission->GetSetupRevision()
            || m_nSetupMembers != CountMembers(pmission)
            || m_defSetup.iSideMissionOwner != def.iSideMissionOwner
            || memcmp(m_defSetup.rgShipIDLeaders, def.rgShipIDLeaders, sizeof(def.rgShipIDLeaders)) != 0
            || memcmp(m_defSetup.rgcPlayers, def.rgcPlayers, sizeof(def.rgcPlayers)) != 0;
    }

    // Takes the open screen away. Its destructor gives the keyboard back, so this comes before another one is made.
    void DropGameSetup(bool bKeepsPanel = false)
    {
        m_screenSetupNext = ScreenIDCombat;
        m_bCloseSetup = false;
        if (!bKeepsPanel && (GetOverlayFlags() & ofGameSetup))
            TurnOffOverlayFlags(ofGameSetup);
        if (!IsGameSetupShown())
            return;

        if (!GetPopupContainer()->IsEmpty())
            GetPopupContainer()->ClosePopup(NULL);
        m_pmessageBox = NULL;
        m_pmessageBoxLockdown = NULL;
        m_pwrapImageTop->RemoveCapture();
        m_pwrapImageTop->SetImage(m_pgroupImageGame);

        TRef<ChatListPane> pchatListPane = GetGameChatListPane(); // the screen clears the pane as it goes
        m_pimageSetup = NULL;
        m_pscreenSetup = NULL;
        m_pMatrixTransformSetup = NULL;
        m_screenSetup = ScreenIDCombat;
        m_bSetupInHangar = false;
        m_pchatListPane = pchatListPane;
        m_pchatListPaneBehindSetup = NULL;

        m_ptrekInput->ClearButtonStates();
        SetHideCursorTimer(m_screen == ScreenIDCombat);
        RestoreCursor();
    }

    // A screen over the whole window takes the keys and the mouse from the game
    void TakeInputForSetup()
    {
        if (GetConsoleImage())
            GetConsoleImage()->OnSwitchViewMode();
        m_ptrekInput->SetFocus(false);
        m_ptrekInput->ClearButtonStates();
        SetHideCursorTimer(false);
        RestoreCursor();
    }

    void MakeGameSetupScreen(ScreenID s)
    {
        const bool bWantsPanel = WantsSetupInHangar();
        DropGameSetup(bWantsPanel);

        // "Match starting" may still be up over the game
        DropLaunchCover();

        if (!GetPopupContainer()->IsEmpty())
            GetPopupContainer()->ClosePopup(NULL);
        m_pmessageBox = NULL;
        m_pmessageBoxLockdown = NULL;
        m_pwrapImageTop->RemoveCapture();
        if (!bWantsPanel)
            TakeInputForSetup();

        CopyGameSetup();
        m_pchatListPaneBehindSetup = m_pchatListPane;
        m_bMakingSetup = true;
        TRef<Screen> pscreen = s == ScreenIDCreateMission
            ? CreateNewGameScreen(GetModeler(), m_pmissionSetup.get())
            : CreateTeamScreen(GetModeler(), m_pmissionSetup.get());
        m_bMakingSetup = false;

        m_bSetupInHangar = bWantsPanel && pscreen->IsHangarPanel();
        if (m_bSetupInHangar)
        {
            SetFocus(m_pkeyboardInput); // it took the keys, as it does over the whole window
            m_pchatListPane = m_pchatListPaneBehindSetup;
            m_pchatListPaneBehindSetup = NULL;
        }
        else if (bWantsPanel)
        {
            // the classic one, which can't be a panel
            TurnOffOverlayFlags(ofGameSetup);
            TakeInputForSetup();
        }

        TRef<Image> pimage = pscreen->GetImage();
        if (!pimage)
            pimage = Image::GetEmpty();
        m_pMatrixTransformSetup = new MatrixTransform2(Matrix2::GetIdentity());
        m_pimageSetup = new TransformImage(
            new GroupImage(pscreen->GetPane() ? CreatePaneImage(GetEngine(), false, pscreen->GetPane()) : Image::GetEmpty(), pimage),
            m_pMatrixTransformSetup
        );
        m_pscreenSetup = pscreen;
        m_screenSetup = s;
        m_pwrapImageTop->SetImage(m_bSetupInHangar ? (Image*)new GroupImage(m_pimageSetup, m_pgroupImageGame) : (Image*)m_pimageSetup);
        UpdateBackdropCentering();
    }

    void UpdateGameSetup()
    {
        if (!IsGameSetupShown() && m_screenSetupNext == ScreenIDCombat)
        {
            m_bCloseSetup = false;
            return;
        }

        if (m_bSetupInHangar && !WantsSetupInHangar())
            m_bCloseSetup = true; // another panel opened, or we left the hangar

        if (m_bCloseSetup || !CanOpenGameSetup())
        {
            if (IsGameSetupShown())
                debugf(m_bCloseSetup ? "Game setup: closed, back to the waiting room\n" : "Game setup: closed, as the waiting room is over\n");
            DropGameSetup();
            return;
        }

        if (m_screenSetupNext != ScreenIDCombat)
        {
            ScreenID s = m_screenSetupNext;
            MakeGameSetupScreen(s);
            debugf("Game setup: opened the %s over the waiting room, for %s%s\n",
                s == ScreenIDCreateMission ? "settings screen" : "team screen",
                trekClient.MyPlayerInfo()->IsMissionOwner() ? "the owner" : "a player who isn't the owner",
                m_bSetupInHangar ? ", as a panel in the hangar" : "");
        }
        else if (IsGameSetupOld())
        {
            CopyGameSetup();
            m_pscreenSetup->OnSetupChanged();
        }

        if (IsTypingInSetup())
        {
            // the keys go there and nowhere else
            m_ptrekInput->SetFocus(false);
            if (m_pconsoleImage && m_pconsoleImage->IsComposing())
                m_pconsoleImage->QuitComposing();
        }

        if (m_pscreenSetup)
            m_pscreenSetup->OnFrame();
    }

    ZString GetBuildText()
    {
		// mmf format octal version (defined in SlmVer.h) to decimal YY.MM.DD
		int YY,MM,DD;
		ZString dR;
		{
			ZString dVer, dYY, dMM, dDD;
			dVer = ZVersionInfo().GetStringValue("FileVersion").Right(6);
			dR = ZVersionInfo().GetProductVersionString().Middle(3,1); //Imago good till R10
			dDD = dVer.Right(2);
			dMM = dVer.Middle(2,2);
			dYY = dVer.Middle(0,2);

			YY = atoi(dYY); 	
			YY = (YY/10)*8+(YY%10);
			
			MM = atoi(dMM); 	
			MM = (MM/10)*8+(MM%10);
			
			DD = atoi(dDD); 	
			DD = (DD/10)*8+(DD%10);
		}

		// TE: Add version menu, mmf changed format, zero pad YY, that will last us 3 more years and saves an if
		// TheBored 05-APR-2010: Removed leading 0 from year, hooray 2010!
		// mmf added zeros to pad MM and DD
		return "FAZ R" + dR + " Build # " + ZString(YY) + (MM < 10 ? ".0" : ".") + ZString(MM) + (DD < 10 ? ".0" : ".") + ZString(DD);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // The Escape menu of the new screens (escapemenu.cpp). It has everything that the old one below has.
    //
    //////////////////////////////////////////////////////////////////////////////

    // Takes the lines that a function would add to an old menu
    class MenuLines : public IMenu
    {
    public:
        std::vector<std::pair<int, std::string>> m_lines;

        TRef<IMenuItem> AddMenuItem(int id, const ZString& str, char chAccelerator, ISubmenuEventSink* psubmenuEventSink) override
        {
            m_lines.push_back({ id, std::string((PCC)str) });
            return NULL;
        }
        IMenuItem* FindMenuItem(int id) override { return NULL; }
        void SetMenuCommandSink(IMenuCommandSink* psink) override {}
        Pane* GetPane() override { return NULL; }
    };

    // A setting whose line in the old menu ends with what it is now
    GameOption MakeMenuChoice(const char* szSection, const char* szName, const char* szDescription, int idm, ZString (TrekWindowImpl::*pfnText)())
    {
        return MakeChoice(szSection, szName, szDescription, [this, pfnText]() { return TextAfterLabel(std::string((PCC)(this->*pfnText)())); }, [this, idm]() { DoMenuCommand(idm); });
    }

    GameOption MakeMenuSwitch(const char* szSection, const char* szName, const char* szDescription, int idm, std::function<bool()> fnIsOn)
    {
        return MakeSwitch(szSection, szName, szDescription, fnIsOn, [this, idm]() { DoMenuCommand(idm); });
    }

    GameOption MakeMenuButton(const char* szSection, const std::string& strName, const std::string& strDescription, const std::string& strLabel, int idm)
    {
        return MakeButton(szSection, strName, strDescription, strLabel, [this, idm]() { DoMenuCommand(idm); });
    }

    static GameOption MakeHeading(const char* szSection, const std::string& strName, const std::string& strDescription = "")
    {
        GameOption option;
        option.strSection = szSection;
        option.strName = strName;
        option.strDescription = strDescription;
        option.kind = OptionKind::Heading;
        return option;
    }

    // Of the mouse and the stick. They are in the menu and on the controls screen
    std::vector<GameOption> GetMouseOptions(const char* szSection)
    {
        std::vector<GameOption> options;
        options.push_back(MakeSlider(szSection, "Mouse speed", "How far the ship turns for a movement, in full screen",
            [this]() { return (m_pnumMouseSens->GetValue() - 0.1f) / 1.9f; },
            [this](float value) { AdjustMouseSens(0.1f + 1.9f * value - m_pnumMouseSens->GetValue()); }));
        options.push_back(MakeMenuSwitch(szSection, "Upside down", "Pushing the mouse or the stick up turns the nose down", idmToggleFlipY, [this]() { return m_bFlipY; }));
        options.push_back(MakeMenuChoice(szSection, "Mouse acceleration", "A fast movement turns further, in full screen", idmMouseAccel, &TrekWindowImpl::GetMouseAccelMenuString));
        options.push_back(MakeMenuSwitch(szSection, "Fly with the mouse", "The mouse works as a stick", idmToggleVirtualJoystick, [this]() { return m_bEnableVirtualJoystick; }));
        options.push_back(MakeMenuSwitch(szSection, "Show where the stick is", "A mark on the screen while you fly with the mouse", idmShowJoystickIndicator, [this]() { return m_bShowJoystickIndicator; }));
        if (HasLooks())
            options.push_back(MakeMenuChoice(szSection, "Mouse and keys on the map", "Who has them while you look at a sector", idmLookControls, &TrekWindowImpl::GetLookControlsMenuString));
        options.push_back(MakeMenuChoice(szSection, "Throttle delay", "Of the wheel and the keys", idmWheelDelay, &TrekWindowImpl::GetWheelDelayMenuString));
        options.push_back(MakeMenuSwitch(szSection, "Even stick response", "Off: small movements of a joystick are finer", idmToggleLinearControls, [this]() { return m_bLinearControls; }));
        options.push_back(MakeChoice(szSection, "Dead zone of a joystick", "How far it moves before the ship turns",
            [this]() { return std::to_string((int)(g_fJoystickDeadZone * 100 + 0.5f)) + "%"; }, [this]() { DoMenuCommand(idmToggleLargeDeadZone); }));
        options.push_back(MakeMenuSwitch(szSection, "Force feedback", "Of a joystick that has it", idmToggleEnableFeedback, [this]() { return m_bEnableFeedback; }));
        options.push_back(MakeSlider(szSection, "Force feedback strength", "",
            [this]() { return m_pnumFFGain->GetValue() / 10000; },
            [this](float value) { AdjustFFGain(value * 10000 - m_pnumFFGain->GetValue()); }));
        options.push_back(MakeMenuSwitch(szSection, "Stick returns to the middle", "With force feedback", idmFFAutoCenter, [this]() { return m_bFFAutoCenter; }));
        return options;
    }

    // The lines of an old menu as buttons under a heading
    void AddLines(std::vector<GameOption>& options, const char* szSection, const std::string& strHeading, const MenuLines& lines, const char* szLabel, const char* szHelp)
    {
        options.push_back(MakeHeading(szSection, strHeading));
        for (const auto& line : lines.m_lines) {
            if (line.first == 0)
                options.push_back(MakeHeading(szSection, "", line.second));
            else
                options.push_back(MakeMenuButton(szSection, line.second, szHelp, szLabel, line.first));
        }
    }

    #include "settingslists.inl"

    EscapeMenuContent GetEscapeMenuContent()
    {
        EscapeMenuContent content;
        std::vector<GameOption>& options = content.options;

        const bool bMission = trekClient.MyMission() != NULL;
        if (CanReturnToHangar() || CanStartMatch() || CanOpenGameSetup() || IsGameSetupOpen() || IsWaitingToPlay()) {
            content.sections.push_back("Waiting room");
            AddWaitingRoomOptions(options);
        }
        for (const char* szSection : { "Controls", "Sound", "Graphics", "Game and chat" })
            content.sections.push_back(szSection);
        if (bMission)
            content.sections.push_back("Match info");
        content.sections.push_back("Help");

        options.push_back(MakeMenuButton("Controls", "Keys and buttons", "See and change every key, the mouse and a joystick", "Open", idmConfigure));
        options.push_back(MakeButton("Controls", "Old Allegiance controls", "Bring over the keys of an older Allegiance on this PC", "Bring over", [this]() { OpenOldControls(false); }));
        for (const GameOption& option : GetMouseOptions("Controls"))
            options.push_back(option);

        options.push_back(MakeSlider("Sound", "Sound effects", "Volume of guns, engines and buttons",
            [this]() { return SliderFromGain(m_pnumSFXGain->GetValue(), c_nMinGain); },
            [this](float value) { AdjustSFXVolume(GainFromSlider(value, c_nMinGain) - m_pnumSFXGain->GetValue()); }));
        options.push_back(MakeSlider("Sound", "Voices", "Volume of the wing commander and quick chat",
            [this]() { return SliderFromGain(m_pnumVoiceOverGain->GetValue(), c_nMinGain); },
            [this](float value) { AdjustVoiceOverVolume(GainFromSlider(value, c_nMinGain) - m_pnumVoiceOverGain->GetValue()); }));
        options.push_back(MakeButton("Sound", "Test sound", "Plays a hit on a shield and a voice at these levels", "Play", []() {
            trekClient.PlaySoundEffect(myShieldHitSound);
            trekClient.PlaySoundEffect(salWelcomeHomeSound);
        }, false));
        options.push_back(MakeMenuChoice("Sound", "Sound quality", "", idmSoundQuality, &TrekWindowImpl::GetSoundQualityMenuString));
        options.push_back(MakeMenuSwitch("Sound", "Use the sound card's own mixing", "Rarely better on a newer PC", idmSoundHardware, [this]() { return m_bEnableSoundHardware; }));
        options.push_back(MakeMenuChoice("Sound", "Sound system", "Changes at the next start", idmUseDSound8, &TrekWindowImpl::GetDSound8EnabledString));

        AddGraphicsOptions(options);
        AddGameOptions(options);
        if (bMission) {
            options.push_back(MakeMenuButton("Match info", "Game details", "Map, rules and time", "Show", idmGameDetails));
            options.push_back(MakeMenuButton("Match info", "Everyone's connection", "Pings of all players", "Show", idmPings));
        }
        options.push_back(MakeMenuButton("Help", "Manual and quick reference", "", "Open", idmHelp));
        options.push_back(MakeMenuButton("Help", "All keys", "With your own keys filled in", "Open", idmConfigure));
        std::string strServer;
        if (trekClient.m_pMissionInfo) {
            const ZString strVersion = UTL::GetServerVersion(trekClient.m_pMissionInfo->GetCookie());
            if (!strVersion.IsEmpty())
                strServer = std::string("Server v") + (PCC)strVersion;
        }
        options.push_back(MakeHeading("Help", (PCC)GetBuildText(), strServer));
        options.push_back(MakeHeading("Help", (PCC)GetDeviceString(), std::string((PCC)GetResolutionString()) + ", " + (PCC)GetRenderingString() + ", " + (PCC)GetPixelFormatString()));

        AddOptionHelp(options);

        const bool bLearning = Training::IsTraining() || Slideshow::IsInSlideShow();
        content.strNote = bMission && !bLearning ? "The match goes on while this is open." : "";
        content.strLeave = bLearning ? "Leave the training" : bMission ? "Leave the match" : "";
        content.fnLeave = [this]() { DoMenuCommand(idmExitGame); };
        content.fnQuit = [this]() { DoMenuCommand(idmExitApp); };
        content.fnClassic = [this]() { ShowClassicMenu(); };
        content.fnReopen = [this](const std::string& strSection) { ShowEscapeMenu(strSection); };
        content.strSection = content.sections[0] == "Waiting room" ? content.sections[0] : "Sound";
        return content;
    }

    // False while the old look is in use, or if the script failed
    bool ShowEscapeMenu(const std::string& strSection = "")
    {
        UiEngine* puiEngine = GetMenuEngine();
        if (!puiEngine)
            return false;
        EscapeMenuContent content = GetEscapeMenuContent();
        if (!strSection.empty())
            content.strSection = strSection;
        TRef<IPopup> ppopup = CreateEscapeMenu(*puiEngine, content);
        if (ppopup)
            OpenPopup(ppopup, Point(0, 0));
        return ppopup != NULL;
    }

    void OpenTransparency()
    {
        UiEngine* puiEngine = GetMenuEngine();
        const bool bLiveHangar = !m_pUseOldBaseUi->GetValue() && GetChosenHangarView() == HangarView::LiveSector;
        TRef<IPopup> ppopup = puiEngine ? CreateTransparencyPopup(*puiEngine, IsModernHUD(), bLiveHangar) : NULL;
        if (ppopup)
            OpenPopup(ppopup, Point(0, 0));
    }

    bool OpenNewControls(bool bLookAtOld, const std::string& strOldFolder = "", bool bFromMenu = false)
    {
        UiEngine* puiEngine = GetMenuEngine();
        if (!puiEngine)
            return false;
        ControlsContent content;
        content.pinputEngine = GetInputEngine();
        content.ptrekInput = m_ptrekInput;
        content.options = GetMouseOptions("");
        content.fnMouseSpeed = [this]() { return m_pnumMouseSens->GetValue(); };
        content.fnFlipped = [this]() { return m_bFlipY; };
        content.fnBringOver = [this]() { OpenOldControls(false); };
        if (bFromMenu)
            content.fnAfter = [this]() { ShowEscapeMenu("Controls"); };
        content.bLookAtOld = bLookAtOld;
        content.strOldFolder = strOldFolder;
        TRef<IPopup> ppopup = CreateControlsPopup(*puiEngine, content);
        if (ppopup) {
            ++g_controlsOpened;
            OpenPopup(ppopup, Point(0, 0));
        }
        return ppopup != NULL;
    }

    // "Fly with your old Allegiance controls?"
    void OpenOldControls(bool bFirstStart)
    {
        UiEngine* puiEngine = GetMenuEngine();
        if (!puiEngine)
            return;
        OldControlsContent content;
        content.ptrekInput = m_ptrekInput;
        content.fnLook = [this](const std::string& strOldFolder) { OpenNewControls(true, strOldFolder); };
        content.fnSetVolume = [this](int effects, int voices) {
            AdjustSFXVolume(-(float)effects - m_pnumSFXGain->GetValue());
            AdjustVoiceOverVolume(-(float)voices - m_pnumVoiceOverGain->GetValue());
        };
        content.fnAnswered = [this]() { SavePreference("OldControlsAsked", (DWORD)1); };
        if (!bFirstStart)
            content.fnAfter = [this]() { OpenNewControls(false); };
        content.bFirstStart = bFirstStart;
        if (TRef<IPopup> ppopup = CreateOldControlsPopup(*puiEngine, content)) {
            ++g_controlsOpened;
            GetPopupContainer()->OpenPopup(ppopup, Point(0, 0), !bFirstStart); // at the first start, a click beside it does not close it
            m_ptrekInput->SetFocus(false);
        }
    }

    // At the first start, over the home screen: once, and only if there are older keys to bring
    void AskAboutOldControls()
    {
        if (m_bOldControlsLooked || m_screen != ScreenIDIntroScreen || !m_pscreen || !GetNewLook() || !GetPopupContainer()->IsEmpty() || LocalTest::IsOn())
            return;
        m_bOldControlsLooked = true;
        if (LoadPreference("OldControlsAsked", (DWORD)0) == 0 && HasOldControlsToBring())
            OpenOldControls(true);
    }

    void ShowMainMenu()
    {
        if (!ShowEscapeMenu())
            ShowClassicMenu();
    }

    void ShowClassicMenu()
    {
        m_pmenu =
            CreateMenu(
                GetModeler(),
                TrekResources::SmallFont(),
                m_pmenuCommandSink,
                GetMenuLook()
            );

		m_pmenu->AddMenuItem(0, GetBuildText());
		//#62 Imago 7/10
		if (trekClient.m_pMissionInfo) {
			ZString zVer = UTL::GetServerVersion(trekClient.m_pMissionInfo->GetCookie());
			if (zVer.IsEmpty() == false) {
				m_pmenu->AddMenuItem(0, PCC("Server v" + zVer));
			}
		}
		//AEM, redesigned ESC menu 7/6/07
		// mmf 10/07 swapped position of S and G
		m_pmenu->AddMenuItem(0               , "");
		m_pmenu->AddMenuItem(0				 , "HELP");
		m_pmenu->AddMenuItem(0               , "--------------------------");
		m_pmenu->AddMenuItem(idmHelp         , "Manual & Quick Reference"            , 'H'                     );
		m_pmenu->AddMenuItem(0               , "");
		m_pmenu->AddMenuItem(0               , "OPTIONS");
		m_pmenu->AddMenuItem(0               , "--------------------------");
        m_pmenu->AddMenuItem(idmEngineOptions, "Graphics Device" , 'D', m_psubmenuEventSink);
        m_pmenu->AddMenuItem(idmOptions      , "Graphics", 'O', m_psubmenuEventSink);
        m_pmenu->AddMenuItem(idmGameOptions  , "Game",     'G', m_psubmenuEventSink);
		m_pmenu->AddMenuItem(idmSoundOptions , "Sound"   , 'S', m_psubmenuEventSink);
        if (WouldOpenNewEscapeMenu(false))
            m_pmenu->AddMenuItem(idmEscapeMenu, GetEscapeMenuMenuString(), 'C');

		
		// BT - STEAM - Let the user select their steam call sign from a list of options.
#ifdef STEAM_APP_ID
		if (m_availableSteamClans.GetAvailableCallsignTags()->GetCount() > 0)
		{
			ZString menuOption = "Squad Tags";
			if (m_currentCallsignTag.m_steamGroupID > 0)
			{
				ZString currentName = trekClient.GetSavedCharacterName();
				ZString renderedName = m_currentCallsignTag.Render(currentName);
				menuOption = ZString("Squad Tags (") + renderedName + ")   ";
			}

			if (m_screen == ScreenIDSplashScreen || m_screen == ScreenIDIntroScreen || m_screen == ScreenIDZoneClubScreen)
			{

				m_pmenu->AddMenuItem(0, "");
				m_pmenu->AddMenuItem(0, "Only Available Before");
				m_pmenu->AddMenuItem(0, "Connecting to the Lobby");
				m_pmenu->AddMenuItem(0, "--------------------------");
				m_pmenu->AddMenuItem(idmTags, menuOption, 'T', m_psubmenuEventSink);

				
				ZString tokens = m_currentCallsignTag.GetAvailableTokens();
				if (tokens.GetLength() > 0)
				{
					for (int i = 0; i < tokens.GetLength(); i++)
					{
						if (tokens[i] == m_currentCallsignTag.m_callsignToken[0])
							continue;

						m_pmenu->AddMenuItem(idmToken0 + i, "Add Officer Token: ", tokens[i]);
					}
				}
			}
		}

		// BT - STEAM - END.
#endif

        if (trekClient.MyMission() != NULL) {
			m_pmenu->AddMenuItem(0               , "");
			m_pmenu->AddMenuItem(0               , "INFORMATION");
			m_pmenu->AddMenuItem(0               , "--------------------------");
            m_pmenu->AddMenuItem(idmGameDetails, "Game Details",   'I');
			m_pmenu->AddMenuItem(idmPings  ,     "Player Pings",   'P');	// w0dk4 player-pings feature
		}

        const bool bGameSetup = CanOpenGameSetup() || IsGameSetupOpen();
        if (CanReturnToHangar() || CanStartMatch() || bGameSetup || IsWaitingToPlay()) {
            m_pmenu->AddMenuItem(0           , "");
            m_pmenu->AddMenuItem(0           , "WAITING ROOM");
            m_pmenu->AddMenuItem(0           , "--------------------------");
            if (CanConfirmReady())
                m_pmenu->AddMenuItem(idmReady, "I'm ready", 'Y');
            if (CanStartMatch())
                m_pmenu->AddMenuItem(idmStartMatch, "Start the match", 'M');
            if (IsGameSetupOpen())
                m_pmenu->AddMenuItem(idmLeaveGameSetup, "Back to the waiting room", 'W');
            else if (bGameSetup)
                m_pmenu->AddMenuItem(idmGameSetup, "Game setup", 'E');
            if (IsWaitingToPlay())
                AddTeamItems(m_pmenu);
            if (CanVolunteer())
                m_pmenu->AddMenuItem(idmVolunteer, "I'll command", 'V');
            if (IsWaitingToPlay())
                m_pmenu->AddMenuItem(idmDecline, "I won't command", 'N');
            if (CanReturnToHangar())
                m_pmenu->AddMenuItem(idmHangar, "Pick another ship", 'B');
        }

        m_pmenu->AddMenuItem(0               , "");
		m_pmenu->AddMenuItem(0               , "QUIT");
		m_pmenu->AddMenuItem(0               , "--------------------------");
        if ((trekClient.MyMission() != NULL) || Slideshow::IsInSlideShow ())
            m_pmenu->AddMenuItem(idmExitGame , "Leave this game", 'Q'                 );
        m_pmenu->AddMenuItem(idmExitApp      , "Quit Helium Run", 'X'                     );

        OpenPopup(m_pmenu, Point(10, 10));
    }

	// BT - Steam
	bool IsPlayerSteamModerator()
	{
		// The MSAlleg Steam Group ID.
		CSteamID moderatorGroupID = ((uint64)103582791460031578);
		int clanCount = SteamFriends()->GetClanCount();
		bool isModerator = false;
		for (int i = 0; i < clanCount; i++)
		{
			if (SteamFriends()->GetClanByIndex(i) == moderatorGroupID)
			{
				isModerator = true;
				break;
			}
		}

		return isModerator;
	}

	// YP: Add this for the rightclick lobby patch
	void ShowPlayerContextMenu(PlayerInfo * playerInfo)
	{
		contextPlayerInfo = playerInfo;

		char str1[30];
		char str2[30];
		char str3[30];	sprintf(str3, "Make Leader  ",playerInfo->CharacterName());
		char str4[30];	sprintf(str4, playerInfo->GetMute() == false ?"Mute         " :"UnMute       ",playerInfo->CharacterName());

        bool bEnableAccept = false;
        bool bEnableReject = false;
        bool bEnableMakeLeader = false;
		bool bEnableMute = false;
			if (playerInfo->SideID() == trekClient.GetSideID())
			{
				if(trekClient.GetPlayerInfo()->IsTeamLeader())
				{
					sprintf(str2,"Boot       ",playerInfo->CharacterName());
					bEnableReject = playerInfo->ShipID() != trekClient.GetShipID()
						&& (!trekClient.MyMission()->GetMissionParams().bLockTeamSettings
							|| playerInfo->SideID() != trekClient.GetSideID());

					bEnableMakeLeader = playerInfo->SideID() == trekClient.GetSideID()
						&& playerInfo->ShipID() != trekClient.GetShipID();


				}
			}
			else
			{
				if(trekClient.GetPlayerInfo()->IsTeamLeader())
				{
					sprintf(str1,"Accept       ",playerInfo->CharacterName());
					bEnableAccept = trekClient.MyMission()->SideAvailablePositions(trekClient.GetSideID()) > 0
						&& trekClient.MyMission()->FindRequest(trekClient.GetSideID(), playerInfo->ShipID());

					sprintf(str2,"Reject       ",playerInfo->CharacterName());
					bEnableReject = playerInfo->ShipID() != trekClient.GetShipID()
							&& trekClient.MyMission()->FindRequest(trekClient.GetSideID(), playerInfo->ShipID())
							&& (!trekClient.MyMission()->GetMissionParams().bLockTeamSettings
								|| playerInfo->SideID() != trekClient.GetSideID());
				}
			}

			// whoever volunteered for another team waits on this one too
			if (trekClient.MyMission()->IsWaitingRoom())
			{
				bEnableMakeLeader = CanHandOverCommand(playerInfo);
				bEnableAccept = CanAcceptPick(playerInfo);
				strcpy(str1, "Accept       ");
				bEnableReject = CanRejectPick(playerInfo);
				if (bEnableReject)
					sprintf(str2, "%s", (PCC)GetRejectText(playerInfo));
			}

			// we always want to be able to mute :)
			bEnableMute = playerInfo != trekClient.GetPlayerInfo() ? true : false ;

		m_pmenu =
            CreateMenu(
                GetModeler(),
                TrekResources::SmallFont(),
                m_pmenuCommandSink,
                GetMenuLook()
            );


        if(bEnableAccept)		m_pmenu->AddMenuItem(idmContextAcceptPlayer , str1 , 'A');
        if(bEnableReject)		m_pmenu->AddMenuItem(idmContextRejectPlayer , str2 , 'R');
        if(CanJoinFriend(playerInfo))	m_pmenu->AddMenuItem(idmContextJoinFriend , "Join Their Team" , 'J');
        if(bEnableMakeLeader)	m_pmenu->AddMenuItem(idmContextMakeLeader , str3 , 'L');
        if(CanMakeOwner(playerInfo))	m_pmenu->AddMenuItem(idmContextMakeOwner , "Make Owner   " , 'O');
        if(bEnableMute)			m_pmenu->AddMenuItem(idmContextMutePlayer  , str4 , playerInfo->GetMute() == false ?'M' :'U');		

		// BT - STEAM - Enable moderators to ban players by context menu.
		if (IsPlayerSteamModerator() && playerInfo->IsHuman())
		{
			m_pmenu->AddMenuItem(idmContextKickPlayer, "Kick To NOAT", 'K');
			m_pmenu->AddMenuItem(idmContextBanPlayer, "Ban From Game", 'B');
		}
		
		Point popupPosition = GetMousePosition();


		TRef<Pane> ppane = m_pmenu->GetPane();
		ppane->UpdateLayout();
		Point p = Point::Cast(ppane->GetSize());

		popupPosition = KeepMenuInWindow(Point(popupPosition.X(), popupPosition.Y() - p.Y()), p);
        OpenPopup(m_pmenu,	popupPosition);
	}

	//Xynth #48 8/2010 Add for player pane right click (initially miner dock)
	void ShowPlayerPaneContextMenu(PlayerInfo * playerInfo)
	{
		contextPlayerInfo = playerInfo;

		char str1[30];
		char str2[30];
		char str3[30];
		char str4[30];
		
		//Xynth #48 8/2010 Add Dock menu item
		bool bEnableDock = false;
		bool bEnableChat = false;
		bool bEnableReject = false;
		bool bEnableAccept = false;

		if (playerInfo->SideID() == trekClient.GetSideID())
		{
			// pkk #211 08/05/2010 Allow all drones stay docked Xynth Only commander can staydock and launch
			if (playerInfo->GetShip()->GetPilotType() < c_ptPlayer && trekClient.GetPlayerInfo()->IsTeamLeader())
			{
				if (playerInfo->GetShip()->GetPilotType() != c_ptCarrier)
				{ 					 
					if ((playerInfo->LastSeenState() == c_ssDocked || playerInfo->LastSeenState() == NULL) && playerInfo->GetShip()->GetStayDocked()) //Spunky #250					
						sprintf(str1,"Launch  ");
					else
						sprintf(str1,"Dock    ");
					bEnableDock  = true;

				}				
				else  //carrier
				{					
					if (!(playerInfo->LastSeenState() == c_ssDocked || playerInfo->LastSeenState() == NULL))
					{
						sprintf(str1,"Dock/Flee ");  //if no shipyard, carriers go to nearest base players can launch from
						bEnableDock  = true;  //no launch, since carriers don't have a default command
					}
				}
				}
			}

		bEnableChat = (playerInfo->ShipID() != trekClient.GetShipID()) &&
					   (playerInfo->GetShip()->GetPilotType() == c_ptPlayer);
		sprintf(str2,"Chat       ");

		if (playerInfo->SideID() != trekClient.GetSideID())		
		{
			if(trekClient.GetPlayerInfo()->IsTeamLeader())
			{
				sprintf(str3,"Accept       ");
				bEnableAccept = trekClient.MyMission()->SideAvailablePositions(trekClient.GetSideID()) > 0
					&& trekClient.MyMission()->FindRequest(trekClient.GetSideID(), playerInfo->ShipID());

				sprintf(str4,"Reject       ");
				bEnableReject = playerInfo->ShipID() != trekClient.GetShipID()
					&& trekClient.MyMission()->FindRequest(trekClient.GetSideID(), playerInfo->ShipID())
					&& (!trekClient.MyMission()->GetMissionParams().bLockTeamSettings
					|| playerInfo->SideID() != trekClient.GetSideID());
			}
		}

		if (trekClient.MyMission()->IsWaitingRoom())
		{
			bEnableAccept = CanAcceptPick(playerInfo);
			strcpy(str3, "Accept       ");
			bEnableReject = CanRejectPick(playerInfo);
			if (bEnableReject)
				sprintf(str4, "%s", (PCC)GetRejectText(playerInfo));
		}

		bool bSteamModerator = IsPlayerSteamModerator();

		const bool bJoinFriend = CanJoinFriend(playerInfo);	// the same
		const bool bMakeLeader = CanHandOverCommand(playerInfo);	// only in a waiting room
		const bool bMakeOwner = CanMakeOwner(playerInfo);

		if (bEnableDock || bEnableChat ||bEnableReject || bEnableAccept || bSteamModerator || bJoinFriend || bMakeLeader || bMakeOwner)  //Xynth #205 8/2010 Will need || for any other menu options.  
						  //The point is don't create the menu if nothing is on it
		{

			m_pmenu =
				CreateMenu(
				GetModeler(),
				TrekResources::SmallFont(),
				m_pmenuCommandSink,
				GetMenuLook()
				);


			if(bEnableDock)			m_pmenu->AddMenuItem(idmContextDockDrone , str1 , 'D'); //Xynth #48 8/2010
			if(bEnableChat)			m_pmenu->AddMenuItem(idmContextChat , str2 , 'C'); //Xynth #197 8/2010
			if(bEnableAccept)		m_pmenu->AddMenuItem(idmContextAcceptPlayer , str3 , 'A');
			if(bEnableReject)		m_pmenu->AddMenuItem(idmContextRejectPlayer , str4 , 'R');
			if(bJoinFriend)			m_pmenu->AddMenuItem(idmContextJoinFriend , "Join Their Team" , 'J');
			if(bMakeLeader)			m_pmenu->AddMenuItem(idmContextMakeLeader , "Make Leader" , 'L');
			if(bMakeOwner)			m_pmenu->AddMenuItem(idmContextMakeOwner , "Make Owner" , 'O');

			// BT - STEAM - Enable moderators to ban players by context menu.
			if (bSteamModerator == true && bEnableDock == false && playerInfo->IsHuman())
			{
				m_pmenu->AddMenuItem(idmContextKickPlayer, "Kick To NOAT", 'K');
				m_pmenu->AddMenuItem(idmContextBanPlayer, "Ban From Game", 'B');
			}

			Point popupPosition = GetMousePosition();


			TRef<Pane> ppane = m_pmenu->GetPane();
			ppane->UpdateLayout();
			Point p = Point::Cast(ppane->GetSize());

			popupPosition = KeepMenuInWindow(Point(popupPosition.X(), popupPosition.Y() - p.Y()), p);
			OpenPopup(m_pmenu,	popupPosition);
		}
	}

    void ShowOptionsMenu()
    {
        if (ShowEscapeMenu())
            return;

        m_pmenu =
            CreateMenu(
                GetModeler(),
                TrekResources::SmallFont(),
                m_pmenuCommandSink,
                GetMenuLook()
            );

        m_pmenu->AddMenuItem(idmEngineOptions, "Graphics Device" , 'D', m_psubmenuEventSink);
        m_pmenu->AddMenuItem(idmOptions      , "Graphics Options", 'O', m_psubmenuEventSink);
        m_pmenu->AddMenuItem(idmSoundOptions , "Sound Options"   , 'S', m_psubmenuEventSink);
        m_pmenu->AddMenuItem(idmGameOptions  , "Game Options" ,    'G', m_psubmenuEventSink);

        if (AreNewScreensInUse()) {
            // just above the button that was clicked, which stays in view
            const float gap = 26 * GetScreenRectValue()->GetValue().YSize() / 768;
            const Point& pointMouse = GetMousePosition();
            OpenPopup(m_pmenu, KeepMenuInWindow(Point(pointMouse.X() - gap, pointMouse.Y() + gap), m_pmenu->GetRect().Size()));
            return;
        }

        OpenPopup(m_pmenu, Point(10, 10));
    }


	// BT - STEAM 
#ifdef STEAM_APP_ID
	void AddAvailablePlayerTagsToMenu(TRef<IMenu> pmenu)
	{
		pmenu->AddMenuItem(0, "Squad Tags");
		pmenu->AddMenuItem(0, "--------------------------");

		pmenu->AddMenuItem(idmCallsignTagNone, "<None>", 'X');

		// Allow up to 30 tags to be shown.
		// Backing this out for now, forgot to add additional idmCallsignTag* slots. 
		for (int i = 0; i < m_availableSteamClans.GetAvailableCallsignTags()->GetCount() && i < 10; i++)
		{
			CallsignTagInfo item = m_availableSteamClans.GetAvailableCallsignTags()->Get(i);
			pmenu->AddMenuItem(idmCallsignTag0 + i, item.m_callsignTag, 48 + item.m_index); // 48 = ASCII code for '0'.
		}
	}

	// BT - STEAM
	void SetPlayerCallsign(int playerCallsignIndex)
	{
		for (int i = 0; i < m_availableSteamClans.GetAvailableCallsignTags()->GetCount(); i++)
		{
			CallsignTagInfo callsignTagInfo = m_availableSteamClans.GetAvailableCallsignTags()->Get(i);

			if (callsignTagInfo.m_index == playerCallsignIndex - idmCallsignTag0)
			{
				m_currentCallsignTag.SetSteamGroupID(callsignTagInfo.m_steamGroupID, callsignTagInfo.m_callsignTag);
				break;
			}
		}
	}

	// BT - STEAM
	void UnsetPlayerCallsign()
	{
		m_currentCallsignTag.SetSteamGroupID(0, "");
	}

	// BT - STEAM
	void SetPlayerToken(int playerTokenIndex)
	{
		ZString tokens = m_currentCallsignTag.GetAvailableTokens();
		m_currentCallsignTag.SetToken(tokens.Middle(idmToken0 - playerTokenIndex, 1));
	}
#endif

    TRef<IPopup> GetSubMenu(IMenuItem* pitem)
    {
        TRef<IMenu> pmenu =
            CreateMenu(
                GetModeler(),
                TrekResources::SmallFont(),
                m_pmenuCommandSink,
                GetMenuLook()
            );

        switch (pitem->GetID()) {
            case idmEngineOptions:
                return GetEngineMenu(TrekResources::SmallFont(), GetMenuLook());

            case idmOptions:
                		       		 				 pmenu->AddMenuItem(idmDeviceOptions,					"Advanced Options",				  'A', m_psubmenuEventSink);
                m_pitemToggleEnvironment           = pmenu->AddMenuItem(idmToggleEnvironment,           GetEnvironmentMenuString()          , 'E');
                m_pitemTogglePosters               = pmenu->AddMenuItem(idmTogglePosters,               GetPostersMenuString()              , 'P');
                m_pitemToggleDebris                = pmenu->AddMenuItem(idmToggleDebris,                GetDebrisMenuString()               , 'D');
                m_pitemToggleStars                 = pmenu->AddMenuItem(idmToggleStars,                 GetStarsMenuString()                , 'S');
                m_pitemToggleStrobes               = pmenu->AddMenuItem(idmToggleStrobes,               GetStrobesMenuString()              , 'R');
                m_pitemToggleTrails                = pmenu->AddMenuItem(idmToggleTrails,                GetTrailsMenuString()               , 'T');
                #ifdef _DEBUG
                    m_pitemToggleBounds                = pmenu->AddMenuItem(idmToggleBounds,                GetBoundsMenuString()               , 'N');
                    m_pitemToggleTransparentObjects    = pmenu->AddMenuItem(idmToggleTransparentObjects,    GetTransparentObjectsMenuString()   , 'O');
                #endif
                m_pitemToggleSmoke                 = pmenu->AddMenuItem(idmToggleSmoke,                 GetSmokeMenuString()                ,	'L'); //was same as posters - Imago 8/8/09
                m_pitemToggleLensFlare             = pmenu->AddMenuItem(idmToggleLensFlare,             GetLensFlareMenuString()            ,	'F');
                m_pitemToggleBidirectionalLighting = pmenu->AddMenuItem(idmToggleBidirectionalLighting, GetBidirectionalLightingMenuString(),	'B');
                m_pitemStyleHUD                    = pmenu->AddMenuItem(idmStyleHUD,                    GetStyleHUDMenuString()             ,	'H'); //Imago 6/30/09 adjust new dx9 settings in game
                m_pitemToggleModernMarkerColors    = pmenu->AddMenuItem(idmModernMarkerColors,          GetModernMarkerColorsMenuString()   , 'W');
                m_pitemToggleModernChatAndMap = NULL;
                if (IsModernHUD())
                    m_pitemToggleModernChatAndMap  = pmenu->AddMenuItem(idmModernChatAndMap,            GetModernChatAndMapMenuString()     , 'V');

                m_pitemToggleUseOldUi     = pmenu->AddMenuItem(idmOldUi, GetOldUiMenuString(), 'G');
                m_pitemToggleNewBaseUi    = pmenu->AddMenuItem(idmNewBaseUi, GetNewBaseUiMenuString(), 'U');
                m_pitemToggleLiveBase     = pmenu->AddMenuItem(idmLiveBase, GetLiveBaseMenuString(), 'X');
                m_pitemToggleModernMap    = pmenu->AddMenuItem(idmModernMap, GetModernMapMenuString(), 'M');
                m_pitemToggleOtherSectors = pmenu->AddMenuItem(idmOtherSectors, GetOtherSectorsMenuString(), 'Z');
                m_pitemToggleRadarIn3D    = pmenu->AddMenuItem(idmRadarIn3D, GetRadarIn3DMenuString(), 'N');
                m_pitemToggleModernParts  = pmenu->AddMenuItem(idmModernParts, GetModernPartsMenuString(), 'C');
                m_pitemToggleModernShips  = pmenu->AddMenuItem(idmModernShips, GetModernShipsMenuString(), 'I');
                m_pitemToggleModernBuy    = pmenu->AddMenuItem(idmModernBuy, GetModernBuyMenuString(), 'Y');
                m_pitemToggleModernTeams  = pmenu->AddMenuItem(idmModernTeams, GetModernTeamsMenuString(), 'K');
                m_pitemToggleOriginalColors = pmenu->AddMenuItem(idmOriginalColors, GetOriginalColorsMenuString(), 'Q');

                m_pitemToggleShowJoystickIndicator = pmenu->AddMenuItem(idmShowJoystickIndicator, GetShowJoystickIndicatorMenuString(), 'J');
 				
				break;

            case idmGameOptions:
                m_pitemMuteFilter		           = pmenu->AddMenuItem(idmMuteFilterOptions,					"Chat/Mute/Filter",						'M', m_psubmenuEventSink); //TheBored 30-JUL-07: Filter Unknown Chat patch
                m_pitemToggleStickyChase           = pmenu->AddMenuItem(idmToggleStickyChase,           GetStickyChaseMenuString (),        'K');
                m_pitemToggleContributeLoot        = pmenu->AddMenuItem(idmToggleContributeLoot,        GetContributeLootMenuString(),      'T');
                m_pitemToggleLootSettingPlace      = pmenu->AddMenuItem(idmLootSettingPlace,            GetLootSettingPlaceMenuString(),    'H');
                m_pitemToggleLinearControls        = pmenu->AddMenuItem(idmToggleLinearControls,        GetLinearControlsMenuString(),      'L');
                m_pitemToggleLargeDeadZone         = pmenu->AddMenuItem(idmToggleLargeDeadZone,         GetDeadzoneMenuString(),       'Z'); //imago updated 7/8/09
                m_pitemToggleVirtualJoystick       = pmenu->AddMenuItem(idmToggleVirtualJoystick,       GetVirtualJoystickMenuString(),     'J');
                m_pitemToggleFlipY                 = pmenu->AddMenuItem(idmToggleFlipY,                 GetFlipYMenuString(),               'Y');
                //m_pitemToggleEnableFeedback        = pmenu->AddMenuItem(idmToggleEnableFeedback,        GetEnableFeedbackMenuString(),      'E'); //imago sunk 7/10
													 pmenu->AddMenuItem(idmFFOptions,					"Force Feedback",				  'E', m_psubmenuEventSink);
													 pmenu->AddMenuItem(idmMouseOptions,				"Mouse Options",				  'Q', m_psubmenuEventSink);
					
				/* pkk May 6th: Disabled bandwidth patch // w0dk4 June 2007: Bandwith Patch
				m_pitemToggleBandwidth			   = pmenu->AddMenuItem(idmBandwidth,					GetBandwidthMenuString(),		    'B');*/
                                                     pmenu->AddMenuItem(idmConfigure           ,        "Map Keys and Controls"      ,      'C');
                break;

            case idmYourTeam:
            case idmJoinFriend:
            case idmTeamPlayers:
                AddPickItems(pmenu, pitem->GetID());
                break;

            case idmSoundOptions:
                #ifdef _DEBUG
                pmenu->AddMenuItem(idmResetSound, "Reset Sound", 'R');
                #endif
                m_pitemSoundQuality         = pmenu->AddMenuItem(idmSoundQuality, GetSoundQualityMenuString());
                m_pitemToggleSoundHardware  = pmenu->AddMenuItem(idmSoundHardware, GetSoundHardwareMenuString());
				m_pitemToggleDSound8Usage   = pmenu->AddMenuItem(idmUseDSound8, GetDSound8EnabledString());
                m_pitemSFXVolumeUp          = pmenu->AddMenuItem(idmSFXVolumeUp,
                    GetGainMenuString("Sound Effect", m_pnumSFXGain->GetValue(), c_fVolumeDelta), 'S');
                m_pitemSFXVolumeDown        = pmenu->AddMenuItem(idmSFXVolumeDown,
                    GetGainMenuString("Sound Effect", m_pnumSFXGain->GetValue(), -c_fVolumeDelta), 'A');
                m_pitemVoiceOverVolumeUp    = pmenu->AddMenuItem(idmVoiceOverVolumeUp,
                    GetGainMenuString("Voice Over", m_pnumVoiceOverGain->GetValue(), c_fVolumeDelta), 'V');
                m_pitemVoiceOverVolumeDown  = pmenu->AddMenuItem(idmVoiceOverVolumeDown,
                    GetGainMenuString("Voice Over", m_pnumVoiceOverGain->GetValue(), -c_fVolumeDelta), 'C');
                break;

				// BT - STEAM
#ifdef STEAM_APP_ID
			case idmTags:
				AddAvailablePlayerTagsToMenu(pmenu);
				break;
#endif
			//TheBored 30-JUL-07: Filter Unknown Chat patch
			case idmMuteFilterOptions:
                m_pitemToggleCensorChats           = pmenu->AddMenuItem(idmToggleCensorChats,           GetCensorChatsMenuString(),         'D');
				m_pitemFilterChatsToAll            = pmenu->AddMenuItem(idmFilterChatsToAll,            GetFilterChatsToAllMenuString(),    'A');
                m_pitemFilterQuickComms            = pmenu->AddMenuItem(idmFilterQuickComms,            GetFilterQuickCommsMenuString(),    'V');
				m_pitemFilterUnknownChats          = pmenu->AddMenuItem(idmFilterUnknownChats,          GetFilterUnknownChatsString(),      'U');
                m_pitemFilterLobbyChats            = pmenu->AddMenuItem(idmFilterLobbyChats,            GetFilterLobbyChatsMenuString(),    'L');
				
				// #294 - Turkey
				m_pitemIncreaseChatLines		   = pmenu->AddMenuItem(idmIncreaseChatLines,			GetIncreaseChatLinesMenuString(),	'I');
				m_pitemReduceChatLines			   = pmenu->AddMenuItem(idmReduceChatLines,				GetReduceChatLinesMenuString(),		'R');
			
                pmenu->AddMenuItem(0, "Changing chat text size might require");
                pmenu->AddMenuItem(0, "Changing the number of chat lines");

                m_pitemCycleChatSize               = pmenu->AddMenuItem(idmCycleChatSize,               GetChangeChatSizeMenuString(),      'Z');

                break;
			//End TB 30-JUL-07
			//imago 6/30/09: new graphics options dx9, removed vsync 7/10
			case idmDeviceOptions:
				m_pitemAA				= pmenu->AddMenuItem(idmAA   			  , GetAAString()                                       , 'A');
			    //m_pitemMip				= pmenu->AddMenuItem(idmMip    			  , GetMipString()                                      , 'M'); // BT - Disable MipMaps for now
				m_pitemVsync			= pmenu->AddMenuItem(idmVsync  			  , GetVsyncString()                                    , 'V'); //Spunky #265 backing out //Imago 7/10
				// yp Your_Persona August 2 2006 : MaxTextureSize Patch
				m_pitemMaxTextureSize	= pmenu->AddMenuItem(idmMaxTextureSize,     GetMaxTextureSizeMenuString(),    					  'X');
				break;

			//Imago 7/10 #187
			case idmFFOptions:
				m_pitemToggleEnableFeedback         = pmenu->AddMenuItem(idmToggleEnableFeedback  , GetEnableFeedbackMenuString(),      'E'); //imago sunk 7/10
				m_pitemToggleFFGainUp				= pmenu->AddMenuItem(idmFFGainUp			  , GetFFGainMenuString(m_pnumFFGain->GetValue(), c_fFFGainDelta)   , 'U');
				m_pitemToggleFFGainDown				= pmenu->AddMenuItem(idmFFGainDown			  , GetFFGainMenuString(m_pnumFFGain->GetValue(), -c_fFFGainDelta)  , 'D');
			    m_pitemToggleFFAutoCenter			= pmenu->AddMenuItem(idmFFAutoCenter		  , GetFFAutoCenterMenuString()                                     , 'C');
				break;

			//Imago 8/10 #215
			case idmMouseOptions:
                                 pmenu->AddMenuItem(0                     , "------------------------------------------------"     );
                                 pmenu->AddMenuItem(0                     , "Options are only valid when in fullscreen"     );
                                 pmenu->AddMenuItem(0                     , "------------------------------------------------"     );
				m_pitemToggleMouseAccel		        = pmenu->AddMenuItem(idmMouseAccel			  , GetMouseAccelMenuString()										, 'A');
				m_pitemToggleWheelDelay				= pmenu->AddMenuItem(idmWheelDelay			  ,	GetWheelDelayMenuString(), 'W'); //Spunky #282
				m_pitemToggleMouseSensUp			= pmenu->AddMenuItem(idmMouseSensUp			  , GetMouseSensMenuString(m_pnumMouseSens->GetValue(), c_fMouseSensDelta)		, 'U');
				m_pitemToggleMouseSensDown			= pmenu->AddMenuItem(idmMouseSensDown		  , GetMouseSensMenuString(m_pnumMouseSens->GetValue(), -c_fMouseSensDelta)		, 'D');
				break;



        }

        return pmenu;
    }
    
    //Student 8/11/2022 explicitly handle changing Anti-Aliasing 
    void ToggleAA()
    {
        GetEngine()->SetAA(g_DX9Settings.m_dwAA + 1);
        SavePreference("UseAntialiasing", g_DX9Settings.m_dwAA);
        if (m_pitemAA != NULL) {
            m_pitemAA->SetString(GetAAString());
        }
    }

    void ToggleDebris()
    {
		//LANS - allow off/low/medium/high debris settings
		//lower numbers = more debris
		if (m_debrisDensity->GetValue() == 1.5f) { //low -> medium
			m_debrisDensity->SetValue(1.0f);
			SavePreference("Debris", "1.0");
		}
		else if (m_debrisDensity->GetValue() == 1.0f) { //medium -> high
			m_debrisDensity->SetValue(0.8f);
			SavePreference("Debris", "0.8");
		}
		else if (m_debrisDensity->GetValue() == 0.8f) { //high -> off
			m_debrisDensity->SetValue(0.0f);
			m_pwrapGeoDebris->SetGeo(Geo::GetEmpty());
			SavePreference("Debris", "0");
		}
		else { //off -> low
			m_debrisDensity->SetValue(1.5f);
			m_pwrapGeoDebris->SetGeo(m_pgeoDebris);
			SavePreference("Debris", "1.5");
		}
		if (m_pitemToggleDebris != NULL) {
			m_pitemToggleDebris->SetString(GetDebrisMenuString());
		}
    }

    void ToggleEnvironment()
    {
		if (m_pwrapImageEnvironment->GetImage() == m_pimageEnvironment || IsWine()) { //Imago 8/17/09
            m_pwrapImageEnvironment->SetImage(Image::GetEmpty());
            SavePreference("Environment", FALSE);
        } else {
			m_pwrapImageEnvironment->SetImage(m_pimageEnvironment);
            SavePreference("Environment", TRUE);
        }

        if (m_pitemToggleEnvironment != NULL) {
            m_pitemToggleEnvironment->SetString(GetEnvironmentMenuString());
        }
    }

    void ToggleCensorChats()
    {
        if (CensorDisplay ())
            SavePreference("CensorChats", FALSE);
        else
            SavePreference("CensorChats", TRUE);

        ToggleCensorDisplay ();

        if (m_pitemToggleCensorChats != NULL) {
            m_pitemToggleCensorChats->SetString(GetCensorChatsMenuString());
        }
    }

    void ToggleStickyChase ()
    {
        if (m_bPreferChaseView)
        {
            m_bPreferChaseView = false;
            SavePreference("PreferChaseView", FALSE);
        }
        else
        {
            m_bPreferChaseView = true;
            SavePreference ("PreferChaseView", TRUE);
        }

        if (m_pitemToggleStickyChase != NULL)
            m_pitemToggleStickyChase->SetString (GetStickyChaseMenuString ());
    }

    void ToggleContributeLoot()
    {
        m_pContributeLoot->SetValue(!m_pContributeLoot->GetValue());
        if (trekClient.MyMission())
            trekClient.SendLootSetting(m_pContributeLoot->GetValue());

        if (m_pitemToggleContributeLoot != NULL)
            m_pitemToggleContributeLoot->SetString(GetContributeLootMenuString());
    }

    bool IsLootToCommander() const override
    {
        return m_pContributeLoot->GetValue();
    }

    void SetLootToCommander(bool b) override
    {
        if (b != IsLootToCommander())
            ToggleContributeLoot();
    }

    bool IsLootSettingInHangar() const override
    {
        return m_pLootSettingInHangar->GetValue();
    }

    bool IsModernMapInHangar() const override
    {
        return IsShowingNewHangar() && (m_pModernSectorMap->GetValue() || m_bLiveBase || GetChosenHangarView() == HangarView::SectorMap);
    }

    // With every view in the new hangar, not only with the live base
    bool IsLiveBaseMapInFlight() const override
    {
        NewFlightMapFacts facts;
        facts.bModernHUD = IsModernHUD();
        facts.bNewHangar = !m_pUseOldBaseUi->GetValue();
        facts.bLesson = Training::IsTraining();
        return HasNewFlightMap(facts);
    }

    // The small map leaves room for the old panes that cannot stay with the command map.
    bool IsLiveBaseMapInCommand() const override
    {
        return MapStaysInCommand(IsLiveBaseMapInFlight(), KeepFlightPanels(), OpenPanels(),
            (GetOverlayFlags() & OtherPanes() & ~ofLargeMap) != 0);
    }

    void ToggleModernMap()
    {
        m_pModernSectorMap->SetValue(!m_pModernSectorMap->GetValue());

        if (m_pitemToggleModernMap != NULL)
            m_pitemToggleModernMap->SetString(GetModernMapMenuString());

        UpdateOverlayFlags(); // the console stops or starts drawing the old one
    }

    bool IsModernChatAndMap() const override
    {
        return m_pModernChatAndMap->GetValue();
    }

    // The panels read it every frame, so they move at once
    void ToggleModernChatAndMap()
    {
        m_pModernChatAndMap->SetValue(!m_pModernChatAndMap->GetValue());

        if (m_pitemToggleModernChatAndMap != NULL)
            m_pitemToggleModernChatAndMap->SetString(GetModernChatAndMapMenuString());
    }

    bool IsModernMarkerColors() const override
    {
        return m_pModernMarkerColors->GetValue();
    }

    // The radar reads it every frame, so the markers change at once
    void ToggleModernMarkerColors()
    {
        m_pModernMarkerColors->SetValue(!m_pModernMarkerColors->GetValue());

        if (m_pitemToggleModernMarkerColors != NULL)
            m_pitemToggleModernMarkerColors->SetString(GetModernMarkerColorsMenuString());
    }

    bool IsModernPartPictures() const override
    {
        return m_pModernPartPictures->GetValue();
    }

    void ToggleModernParts()
    {
        m_pModernPartPictures->SetValue(!m_pModernPartPictures->GetValue());

        if (m_pitemToggleModernParts != NULL)
            m_pitemToggleModernParts->SetString(GetModernPartsMenuString());
    }

    bool IsModernShipList() const override
    {
        return m_pModernShipList->GetValue();
    }

    void ToggleModernShips()
    {
        m_pModernShipList->SetValue(!m_pModernShipList->GetValue());

        if (m_pitemToggleModernShips != NULL)
            m_pitemToggleModernShips->SetString(GetModernShipsMenuString());
    }

    bool IsModernBuyButton() const override
    {
        return m_pModernBuyButton->GetValue();
    }

    void ToggleModernBuy()
    {
        m_pModernBuyButton->SetValue(!m_pModernBuyButton->GetValue());

        if (m_pitemToggleModernBuy != NULL)
            m_pitemToggleModernBuy->SetString(GetModernBuyMenuString());
    }

    bool IsModernTeamButtons() const override
    {
        return m_pModernTeamButtons->GetValue();
    }

    void ToggleModernTeams()
    {
        m_pModernTeamButtons->SetValue(!m_pModernTeamButtons->GetValue()); // the team screen looks at it every frame

        if (m_pitemToggleModernTeams != NULL)
            m_pitemToggleModernTeams->SetString(GetModernTeamsMenuString());
    }

    void ToggleOriginalColors()
    {
        m_pOriginalColors->SetValue(!m_pOriginalColors->GetValue());
        UiEngine::SetOriginalColors(m_pOriginalColors->GetValue());
        m_bColorsChanged = true;

        if (m_pitemToggleOriginalColors != NULL)
            m_pitemToggleOriginalColors->SetString(GetOriginalColorsMenuString());
    }

    // At the start of a frame, so nothing of the old scripts or the menu is still running
    void UpdateColors()
    {
        if (!m_bColorsChanged)
            return;
        m_bColorsChanged = false;
        m_pUiEngine->TriggerReload();
    }

    void SetModernTeamButtons(bool b) override
    {
        if (b != IsModernTeamButtons())
            ToggleModernTeams();
    }

    void ToggleLootSettingPlace()
    {
        m_pLootSettingInHangar->SetValue(!m_pLootSettingInHangar->GetValue());

        if (m_pitemToggleLootSettingPlace != NULL)
            m_pitemToggleLootSettingPlace->SetString(GetLootSettingPlaceMenuString());
    }

    void ToggleFilterChatsToAll()
    {
        if (trekClient.FilterChatsToAll())
        {
            trekClient.FilterChatsToAll(false);
            SavePreference("FilterChatsToAll", FALSE);
        }
        else
        {
            trekClient.FilterChatsToAll(true);
            SavePreference("FilterChatsToAll", TRUE);
        }

        if (m_pitemFilterChatsToAll != NULL) {
            m_pitemFilterChatsToAll->SetString(GetFilterChatsToAllMenuString());
        }
    }

    void ToggleFilterQuickComms()
    {
        if (trekClient.FilterQuickComms())
        {
            trekClient.FilterQuickComms(false);
            SavePreference("FilterQuickComms", FALSE);
        }
        else
        {
            trekClient.FilterQuickComms(true);
            SavePreference("FilterQuickComms", TRUE);
        }

        if (m_pitemFilterQuickComms != NULL) {
            m_pitemFilterQuickComms->SetString(GetFilterQuickCommsMenuString());
        }
    }
	//TheBored 30-JUL-07: Filter Unknown Chat patch
    void ToggleFilterUnknownChats()
    {
        if (trekClient.FilterUnknownChats())
        {
            trekClient.FilterUnknownChats(false);
            SavePreference("FilterUnknownChats", FALSE);
        }
        else
        {
            trekClient.FilterUnknownChats(true);
            SavePreference("FilterUnknownChats", TRUE);
        }

        if (m_pitemFilterUnknownChats != NULL) {
            m_pitemFilterUnknownChats->SetString(GetFilterUnknownChatsString());
        }
    }
	//End TB 30-JUL-07
	//TheBored 25-JUN-07: Altered function allowing for 3 options. 1 = Filter Lobby, 2 = Filter Lobby and PMs, 3 = Dont Filter Anything
    void ToggleFilterLobbyChats(DWORD dwLobbyChatSetting)
    {
		if (dwLobbyChatSetting > 3){dwLobbyChatSetting = 1;}
		switch (dwLobbyChatSetting)
		{
			case 1:
				trekClient.FilterLobbyChats(dwLobbyChatSetting);
				SavePreference("FilterLobbyChats", dwLobbyChatSetting);
				break;
			case 2:
				trekClient.FilterLobbyChats(dwLobbyChatSetting);
				SavePreference("FilterLobbyChats", dwLobbyChatSetting);
			case 3:
				trekClient.FilterLobbyChats(dwLobbyChatSetting);
				SavePreference("FilterLobbyChats", dwLobbyChatSetting);
		}
        if (m_pitemFilterLobbyChats != NULL) {
            m_pitemFilterLobbyChats->SetString(GetFilterLobbyChatsMenuString());
        }
    }

	// #294 - Turkey 8/13
	int GetChatLines() const override
	{
		return (int)m_pnumberChatLinesDesired->GetValue();
	}

	// The newer chat shows them all. The panel of the older HUD styles isn't as high, and the loadout has less room still (#361)
	void ShowOldChatLines(ViewMode vm)
	{
		const int lines = std::min(GetChatLines(), vm == vmLoadout ? std::min(6, m_cOldChatLinesMost) : m_cOldChatLinesMost);
		ChatListPane* pchatListPane = GetGameChatListPane();
		if (pchatListPane && vm <= vmOverride)
		{
			pchatListPane->SetChatLines(lines);
			m_pnumberChatLines->SetValue(lines);
		}
	}

	void LimitOldChat(int cLines) override
	{
		if (cLines != m_cOldChatLinesMost)
		{
			m_cOldChatLinesMost = cLines;
			ShowOldChatLines(GetViewMode());
		}
	}

	void ShowChatLines(int lines, bool bSave) override
	{
		if (SetChatLines(lines))
		{
			if (m_pitemIncreaseChatLines) m_pitemIncreaseChatLines->SetString(GetIncreaseChatLinesMenuString());
			if (m_pitemReduceChatLines) m_pitemReduceChatLines->SetString(GetReduceChatLinesMenuString());
			ShowOldChatLines(GetViewMode());
			if (bSave)
				SavePreference("ChatLines", lines);
		}
	}

	void IncreaseChatLines()
	{
		ShowChatLines(GetChatLines() + 1, true);
	}

	void ReduceChatLines()
	{
		ShowChatLines(GetChatLines() - 1, true);
	}



	// end #294


    void CycleChatSize()
    {
        SetChatFontSize(m_pchatSize->GetValue() + 1);
        if (m_pitemCycleChatSize) m_pitemCycleChatSize->SetString(GetChangeChatSizeMenuString());

        if (ChatListPane* pchatListPane = GetGameChatListPane())
        {
            if (GetViewMode() <= vmOverride)
            {
                pchatListPane->SetChatTextSize(m_pchatSize->GetValue());
            }
                 
        }
        SavePreference("ChatSize", (DWORD)m_pchatSize->GetValue());
    }


	//End TB 25-JUN-07
    void ToggleLinearControls()
    {
        if (m_bLinearControls)
        {
            m_bLinearControls = false;
            SavePreference("LinearControlResponse", FALSE);
        }
        else
        {
            m_bLinearControls = true;
            SavePreference("LinearControlResponse", TRUE);
        }

        if (m_pitemToggleLinearControls != NULL) {
            m_pitemToggleLinearControls->SetString(GetLinearControlsMenuString());
        }
    }

    void ToggleStars()
    {
        if (m_pwrapImageStars->GetImage() == Image::GetEmpty()) {
            m_pwrapImageStars->SetImage(m_pimageStars);
            SavePreference("Stars", TRUE);
        } else {
            m_pwrapImageStars->SetImage(Image::GetEmpty());
            SavePreference("Stars", FALSE);
        }

        if (m_pitemToggleStars != NULL) {
            m_pitemToggleStars->SetString(GetStarsMenuString());
        }
    }

    void TogglePosters()
    {
        if (m_pwrapImagePosters->GetImage() == Image::GetEmpty()) {
			m_pwrapImagePosters->SetImage(m_pwrapImagePostersInside);
			SavePreference("Posters", TRUE);
        } else {
            m_pwrapImagePosters->SetImage(Image::GetEmpty());
            SavePreference("Posters", FALSE);
        }

        if (m_pitemTogglePosters != NULL) {
            m_pitemTogglePosters->SetString(GetPostersMenuString());
        }
    }

    void ToggleLensFlare()
    {
        m_bLensFlare = !m_bLensFlare;

        SavePreference("Lens Flare", (DWORD)m_bLensFlare);

        if (!CommandCamera(m_cm)) {
            if (m_bLensFlare) {
                m_pwrapImageLensFlare->SetImage(m_pimageLensFlare);
            } else {
                m_pwrapImageLensFlare->SetImage(Image::GetEmpty());
            }
        }

        if (m_pitemToggleLensFlare != NULL) {
            m_pitemToggleLensFlare->SetString(GetLensFlareMenuString());
        }
    }

    void UpdateBidirectionalLighting()
    {
        // The side of our base that we look at is often in the dark, whichever side that is
        const float least = m_bLiveBaseLight ? 0.7f : 0.0f;
        if (m_bBidirectionalLighting) {
            m_pimageScene->SetLight(m_color, m_colorAlt);
            m_pimageScene->SetAmbientLevel(std::max(m_ambientLevelBidirectional, least));
        } else {
            m_pimageScene->SetLight(m_color);
            m_pimageScene->SetAmbientLevel(std::max(m_ambientLevel, least));
        }
    }

    void ToggleBidirectionalLighting()
    {
        m_bBidirectionalLighting = !m_bBidirectionalLighting;

        SavePreference("BidirectionalLighting", (DWORD)m_bBidirectionalLighting);

        UpdateBidirectionalLighting();

        if (m_pitemToggleBidirectionalLighting != NULL) {
            m_pitemToggleBidirectionalLighting->SetString(GetBidirectionalLightingMenuString());
        }
    }

	// yp Your_Persona August 2 2006 : MaxTextureSize Patch  //Imago OBSOLOETE REMOVE REVIEW 7/20/09
	void ToggleMaxTextureSize(DWORD dwNewMaxSize)
	{
		if(dwNewMaxSize > 3){dwNewMaxSize =0;}
        trekClient.MaxTextureSize(dwNewMaxSize); //? Imago REVIEW we use g_DX9Settings.m_iMaxTextureSize now

		g_DX9Settings.m_iMaxTextureSize = dwNewMaxSize;

		GetEngine()->SetMaxTextureSize(trekClient.MaxTextureSize());
        SavePreference("MaxTextureSize", trekClient.MaxTextureSize());

        if (m_pitemMaxTextureSize != NULL) {
            m_pitemMaxTextureSize->SetString(GetMaxTextureSizeMenuString());
        }
	}

	/* pkk May 6th: Disabled bandwidth patch
	// w0dk4 June 2007: Bandwith Patch
	void ToggleBandwidth(unsigned int iBandwidth)
	{
		if(iBandwidth > 32){iBandwidth = 2;}
		trekClient.MaxBandwidth(iBandwidth);

		SavePreference("Bandwidth", (DWORD)trekClient.MaxBandwidth());

        if (m_pitemToggleBandwidth != NULL) {
            m_pitemToggleBandwidth->SetString(GetBandwidthMenuString());
        }
	}*/

    void ToggleStrobes()
    {
        ThingGeo::SetShowLights(!ThingGeo::GetShowLights());

        SavePreference("Strobes", (DWORD)ThingGeo::GetShowLights());

        if (m_pitemToggleStrobes != NULL) {
            m_pitemToggleStrobes->SetString(GetStrobesMenuString());
        }
    }

    void ToggleTrails()
    {
        ThingGeo::SetShowTrails(!ThingGeo::GetShowTrails());

        SavePreference("Trails", (DWORD)ThingGeo::GetShowTrails());

        if (m_pitemToggleTrails != NULL) {
            m_pitemToggleTrails->SetString(GetTrailsMenuString());
        }
    }

    void ToggleBounds()
    {
        ThingGeo::SetShowBounds(!ThingGeo::GetShowBounds());

        SavePreference("Bounds", (DWORD)ThingGeo::GetShowBounds());

        if (m_pitemToggleBounds != NULL) {
            m_pitemToggleBounds->SetString(GetBoundsMenuString());
        }
    }

    void ToggleTransparentObjects()
    {
        ThingGeo::SetTransparentObjects(!ThingGeo::GetTransparentObjects());

        SavePreference("TransparentObjects", (DWORD)ThingGeo::GetTransparentObjects());

        if (m_pitemToggleTransparentObjects != NULL) {
            m_pitemToggleTransparentObjects->SetString(GetTransparentObjectsMenuString());
        }
    }

    void SetSmoke (DWORD value)
    {
        if (value == 2) { //imago 8/16/09
			ThingGeo::SetPerformance(true);
            ThingGeo::SetShowSmoke (1);
        } else {
            ThingGeo::SetShowSmoke (int (value));
           }
    }

    void ToggleSmoke()
    {
        int     iSmoke = ThingGeo::GetShowSmoke();
        if (iSmoke == 0) 
            iSmoke = 2;
        else if (iSmoke == 2) 
            iSmoke = 0;
        bool bPerformance = false;
        switch (iSmoke)
        {
            case 2: //Imago 8/16/09
                bPerformance = true;
                iSmoke = 1;
                break;
            case 0:
                iSmoke = 1;
                break;
            case 1:
                iSmoke = 3;
                break;
            case 3:
                iSmoke = 5;
                break;
            default:
                iSmoke = 0;
        }
        
		ThingGeo::SetPerformance(bPerformance);

        ThingGeo::SetShowSmoke(iSmoke);
        SavePreference("SmokeEffects", (DWORD) (bPerformance) ? 2 : iSmoke);

        if (m_pitemToggleSmoke != NULL) {
            m_pitemToggleSmoke->SetString(GetSmokeMenuString());
        }
    }

    void ToggleChatHistoryHUD()
    {
        m_pboolChatHistoryHUD->SetValue(!m_pboolChatHistoryHUD->GetValue());
        //SavePreference("ChatHistory", (DWORD)m_pboolChatHistoryHUD->GetValue());

        if (m_pitemToggleChatHistoryHUD != NULL)
            m_pitemToggleChatHistoryHUD->SetString(GetChatHistoryHUDMenuString());
    }

    void ToggleCenterHUD()
    {
        m_pboolCenterHUD->SetValue(!m_pboolCenterHUD->GetValue());
        SavePreference("CenterHUD", (DWORD)m_pboolCenterHUD->GetValue());

        if (m_pitemToggleCenterHUD != NULL)
            m_pitemToggleCenterHUD->SetString(GetCenterHUDMenuString());
    }

    void ToggleTargetHUD()
    {
        m_pboolTargetHUD->SetValue(!m_pboolTargetHUD->GetValue());
        SavePreference("TargetHUD", (DWORD)m_pboolTargetHUD->GetValue());

        if (m_pitemToggleTargetHUD != NULL)
            m_pitemToggleTargetHUD->SetString(GetTargetHUDMenuString());
    }

    // Goes to the next look of the flying screen and saves it. The order, the saved text and the names are in hudstyles.h.
    // A player who started with Modern can come back to it.
    void CycleStyleHUD()
    {
        int style = NextHudStyle(int(m_pnumberStyleHUD->GetValue()), c_bModernHudInMenu || m_bStartedModernHUD);

        m_pnumberStyleHUD->SetValue(float(style));
        if (m_pitemStyleHUD != NULL)
            m_pitemStyleHUD->SetString(GetStyleHUDMenuString());

        SavePreference(c_szHudStyleSetting, HudStyleSetting(style));
    }

	//Imago 7/8/09 7/13/09
    void SetDeadzone(DWORD value)
    {
        switch (value)
        {
            case 0:
			case 31:
				//g_fJoystickDeadZone = g_fJoystickDeadZoneNone;  removed 7/23/09 causes crash imago
				//break;
			case 4:
			case 1:
				g_fJoystickDeadZone = g_fJoystickDeadZoneSmallest;
				break;
			case 10:
			case 5:
				g_fJoystickDeadZone = g_fJoystickDeadZoneSmall;
				break;
			case 30:
			case 11:
				g_fJoystickDeadZone = g_fJoystickDeadZoneLarge;
				break;
            default:
                g_fJoystickDeadZone = g_fJoystickDeadZoneLarge;
        }
		g_fInverseJoystickDeadZone = (g_fJoystickDeadZone == 0) ? 0 : g_fJoystickDeadZone - 1.0f;
        SavePreference("DeadZone", (DWORD) value);
        if (m_pitemToggleLargeDeadZone != NULL) {
           m_pitemToggleLargeDeadZone->SetString(GetDeadzoneMenuString());
        }
    }

    void ToggleVirtualJoystick()
    {
        m_bEnableVirtualJoystick = !m_bEnableVirtualJoystick;

        SavePreference("VirtualJoystick", m_bEnableVirtualJoystick);

        if (m_pitemToggleVirtualJoystick != NULL) {
            m_pitemToggleVirtualJoystick->SetString(GetVirtualJoystickMenuString());
        }
    }

    class CloseNotificationSink : public IIntegerEventSink {
    public:
        TrekWindowImpl* m_pwindow;

        CloseNotificationSink(TrekWindowImpl* pwindow) :
            m_pwindow(pwindow)
        {
        }

        bool OnEvent(IIntegerEventSource* pevent, int value)
        {
            m_pwindow->CloseMessageBox();
            return false;
        }
    };

    void ToggleNewBaseUi()
    {
        ChooseHangar(m_pUseOldBaseUi->GetValue());
    }

    // The menu and the buttons in both hangars come here. It only changes what is shown, never the ship or its loadout.
    void ChooseHangar(bool bNew) override
    {
        m_pUseOldBaseUi->SetValue(!bNew); // written to the config file at the next frame
        debugf("Hangar: the setting is now %s\n", bNew ? "new" : "classic");

        if (m_pitemToggleNewBaseUi != NULL)
            m_pitemToggleNewBaseUi->SetString(GetNewBaseUiMenuString());

        // show the other one right away
        if (GetViewMode() == vmHangar) {
            const bool bWasLive = m_bLiveBase || m_bLiveWindow;
            m_pwrapImageTop->RemoveCapture();
            OpenHangarScreen(true);
            if (bWasLive || m_bLiveBase || m_bLiveWindow)
                SetHangarView(false);
            UpdateOverlayFlags();
        }
        else if (GetViewMode() == vmLoadout) {
            m_pwrapImageTop->RemoveCapture();
            OpenLoadoutScreen(true);
            UpdateOverlayFlags();
        }
    }

    HangarView GetChosenHangarView() const
    {
        return GetHangarView(m_pLiveBase->GetValue(), (PCC)m_pHangarPlace->GetValue());
    }

    // UpdateLiveBase shows it at the next frame, if we are in the new hangar
    void ToggleLiveBase()
    {
        const HangarView view = GetNextHangarView(GetChosenHangarView());
        m_pLiveBase->SetValue(view == HangarView::LiveSector);
        m_pHangarPlace->SetValue(GetHangarPlace(view));
        m_bHangarInLiveBase = false;
        m_bMapAtLook = false;
        m_bLiveBaseFailed = false;
        // the live base always has its map, but in the others it only shows if it's asked for
        if (view != HangarView::LiveSector) {
            if (m_viewmode != vmHangar)
                m_voverlaymask[vmHangar] &= ~ofSectorPane;
            else if (IsShowingNewHangar())
                SetMapInHangar(false);
        }
        debugf("Hangar: the view is now %s\n", GetHangarViewText(view));

        if (m_pitemToggleLiveBase != NULL)
            m_pitemToggleLiveBase->SetString(GetLiveBaseMenuString());
    }

    void ShowHangarInLiveBase(bool b) override
    {
        m_bHangarInLiveBase = b;
        m_bMapAtLook = false;
    }

    void ToggleOtherSectors()
    {
        m_pOtherSectors->SetValue(!m_pOtherSectors->GetValue());
        debugf("Other sectors in F3: %s\n", m_pOtherSectors->GetValue() ? "on" : "off");
        // also one that the server hasn't answered yet
        if (!m_pOtherSectors->GetValue() && trekClient.GetShip()->GetCluster())
            trekClient.LookAtSector(NULL);
        if (m_pitemToggleOtherSectors != NULL)
            m_pitemToggleOtherSectors->SetString(GetOtherSectorsMenuString());
    }

    void ToggleRadarIn3D()
    {
        if (c_bFlatFog)
            ToggleScanZones();
        else
            m_pRadarIn3D->SetValue(!m_pRadarIn3D->GetValue());
        const bool on = ZonesLineIsOn(m_pRadarIn3D->GetValue(), { ShowsScanZones() });
        debugf("%s: %s\n", GetZonesName(), on ? "on" : "off");
        if (m_pitemToggleRadarIn3D != NULL)
            m_pitemToggleRadarIn3D->SetString(GetRadarIn3DMenuString());
    }

    bool ShowsRadarIn3D() const override
    {
        return m_pRadarIn3D->GetValue();
    }

    bool ShowsOtherSectors() const override
    {
        return m_pOtherSectors->GetValue() && trekClient.m_fm.IsConnected() && !Training::IsTraining();
    }

    // In a base of ours, the sector that we look at is the view cluster, and F3 there is what it always was. At one of an ally we only rearm.
    bool IsLookOnScreen() const override
    {
        if (m_viewmode != vmCommand || !trekClient.GetLookCluster() || !trekClient.GetShip())
            return false;
        IstationIGC* pstation = trekClient.GetShip()->GetStation();
        return !pstation || pstation->GetSide() != trekClient.GetSide();
    }

    IclusterIGC* GetSceneCluster() const override
    {
        return IsLookOnScreen() ? trekClient.GetLookCluster() : trekClient.GetCluster();
    }

    // F3 shows a sector that our ship isn't in, or we have none now. Then nothing on the screen goes by our ship.
    bool IsSceneAway() const
    {
        return GetSceneCluster() != trekClient.GetCluster();
    }

    bool IsLostInCommand() const override
    {
        IshipIGC* pship = trekClient.GetShip();
        return m_viewmode == vmCommand && pship && !pship->GetCluster() && !pship->GetStation() && (ShowsOtherSectors() || IsLookOnScreen());
    }

    bool IsMapAtLook() const override
    {
        return m_bMapAtLook && ShowsOtherSectors();
    }

    void SetMapAtLook(bool b) override
    {
        m_bMapAtLook = b;
    }

    // The live hangar opens around the sector that we looked at in flight, and its map goes on looking. Any other docking starts at our own
    // sector, where a click on a base of ours moves us.
    void TakeLookIntoBase(IclusterIGC* pclusterBase) override
    {
        IclusterIGC* pcluster = trekClient.GetLookWanted() ? trekClient.GetLookWanted() : trekClient.GetLookCluster();
        m_bMapAtLook = (m_viewmode == vmCommand || m_bMapInWindow) && pcluster && pcluster != pclusterBase && ShowsOtherSectors() && WantsLiveBase()
            && !trekClient.GetShip()->IsGhost();
        LiveBaseReader::AskToLook(m_bMapAtLook ? pcluster : NULL, NULL);
        m_idStartsWhole = pclusterBase ? pclusterBase->GetObjectID() : -1;
        // without a life left it's still F3, so nothing else takes the panels of a ship in flight away
        if (trekClient.GetShip()->IsGhost())
            UpdateOverlayFlags();
    }

    void OnLookHere(const LookHereMark& mark) override
    {
        TellLookHere(mark);
    }

    // The server shows us the sector that we asked for in flight, or the look is over. In a base it is the view cluster too, and that does it all.
    void OnLookChanged(IclusterIGC* pcluster) override
    {
        if (m_screen != ScreenIDCombat || m_viewmode != vmCommand || !trekClient.GetShip() || !GetSceneCluster())
            return;
        // at a base of an ally, where the ship only rearms, the look goes on
        if (trekClient.GetShip()->GetStation() && !IsLookOnScreen())
            return;
        // the key for the target view leaves F3 open under its own camera
        if (pcluster && !CommandCamera(m_cm))
            SetCameraMode(m_cmPreviousCommand);
        SetCluster(GetSceneCluster());
        if (IsSceneAway() && m_distanceBeforeLook == 0.0f)
            m_distanceBeforeLook = GetViewDistance();
        else if (!IsSceneAway() && m_distanceBeforeLook != 0.0f) {
            m_distanceCommandCamera = m_distanceBeforeLook;
            m_distanceBeforeLook = 0.0f;
        }
        PositionCommandView(NULL, 0.0f);
    }

    bool LookFromBase(IclusterIGC* pcluster, ImodelIGC* pmodel) override
    {
        if (!pcluster || !WantsLiveBase() || !trekClient.GetShip()->GetStation() || (m_viewmode != vmHangar && m_viewmode != vmLoadout))
            return false;
        LiveBaseReader::AskToLook(pcluster, pmodel);
        SetViewMode(vmHangar);
        return true;
    }

    void OpenMainMenu() override
    {
        if (!trekClient.IsLockedDown())
            ShowMainMenu();
    }

    void StartTyping() override
    {
        if (m_pconsoleImage && !m_pconsoleImage->IsComposing())
            StartChat();
    }

    void StartChat()
    {
        StopTypingInSetup();
        m_pconsoleImage->StartChat();
        m_ptrekInput->SetFocus(false);
    }

    // Escape on the newer screens in base first closes what lies over them. True if it did.
    bool CloseOnEscape()
    {
        // and in flight the investments, the teams and the large map of the Modern style, and then the list of wings
        const OverlayMask omInFlight = ofInvestment | ofTeam | ofExpandedTeam | ofLargeMap;
        switch (GetFlightEscape(IsModernHUD(), GetViewMode() == vmCombat || GetViewMode() == vmCommand, IsGameSetupOpen(),
                                (GetOverlayFlags() & omInFlight) != 0, m_pconsoleImage && m_pconsoleImage->HasOpenList())) {
        case BaseEscape::ClosePane:
            TurnOffOverlayFlags(omInFlight);
            return true;
        case BaseEscape::CloseList:
            m_pconsoleImage->CloseList();
            return true;
        default:
            break;
        }

        const bool bNewScreen = !IsGameSetupOpen() && m_pscreen && (IsShowingNewHangar() || IsShowingNewLoadout());
        switch (GetBaseEscape(bNewScreen, (GetOverlayFlags() & c_omBanishablePanes) != 0, bNewScreen && m_pscreen->HasOpenList())) {
        case BaseEscape::ClosePane:
            TurnOffOverlayFlags(c_omBanishablePanes);
            return true;
        case BaseEscape::CloseList:
            return m_pscreen->OnEscape();
        default:
            return false;
        }
    }

    bool WantsLiveBase() const
    {
        LiveBaseFacts facts;
        facts.bSetting = m_pLiveBase->GetValue();
        facts.bNewHangar = !m_pUseOldBaseUi->GetValue();
        facts.bConnected = trekClient.m_fm.IsConnected();
        facts.bLesson = Training::IsTraining();
        facts.bHangarChosen = m_bHangarInLiveBase;
        facts.bFailed = m_bLiveBaseFailed;
        return ShowsLiveBase(facts);
    }

    // The same for the small window. The live base's "Hangar" button has nothing to do with it
    bool WantsLiveWindow() const
    {
        LiveBaseFacts facts;
        facts.bSetting = GetChosenHangarView() == HangarView::LiveWindow;
        facts.bNewHangar = !m_pUseOldBaseUi->GetValue();
        facts.bConnected = trekClient.m_fm.IsConnected();
        facts.bLesson = Training::IsTraining();
        facts.bFailed = m_bLiveBaseFailed;
        return ShowsLiveBase(facts);
    }

    // When the hangar opened without the sector: the map is there for the players who want it in the ship's place. For the others it stays
    // as it was, because changing the camera opens it, as on the way back from the command view.
    void SetMapInHangar(bool bWasOpen)
    {
        const HangarView view = GetChosenHangarView();
        if (view == HangarView::SectorMap)
            TurnOnOverlayFlags(ofSectorPane);
        else if (!bWasOpen && view != HangarView::LiveSector)
            TurnOffOverlayFlags(ofSectorPane);
    }

    // Where the sector is drawn: in the window of the hangar or all over the screen. Only SetCameraMode calls it, so that it is as the camera
    void SetViewPlace(bool bWindow)
    {
        m_pviewport->SetViewRect(bWindow ? m_pliveWindow->GetRect() : GetRenderRectValue());
        m_pviewportPosters->SetViewRect(bWindow ? m_pliveWindow->GetRect() : GetRenderRectValue());
        m_pviewportStars->SetViewRect(bWindow ? m_pliveWindow->GetRectOfStars() : GetRenderRectValue());
    }

    void ShowLiveWindow(bool bKeepsView)
    {
        LiveBaseReader::AskToLook(NULL, NULL);
        if (!bKeepsView)
        {
            trekClient.LookAtSector(NULL); // the window always shows our own sector, whatever we looked at in flight
            trekClient.RequestViewCluster(NULL);
        }
        m_pliveWindow->Open();
        UpdateOverlayFlags();
        SetCameraMode(cmExternalLiveWindow);
        m_cameraControl.SetHeadOrientation(0.0f);
        m_pradarImage->SetRadarLOD(RadarImage::c_rlNone);
        TurnOffOverlayFlags(ofSectorPane); // it would be in the window's place. The map key opens it
        if (m_pimageScreen)
            m_pwrapImageBackdrop->SetImage(new GroupImage(m_pliveWindow->GetImage(), m_pimageScreen));
    }

    // The sector and the camera behind the hangar that was just opened. bKeepsView is for coming from the command view: the server
    // shows us a sector there already, and the camera moves from there.
    void SetHangarView(bool bKeepsView)
    {
        if (!m_bLiveBase && !m_bLiveWindow)
        {
            trekClient.RequestViewCluster(NULL);
            UpdateOverlayFlags();
            SetCameraMode(cmCockpit);
            m_pradarImage->SetRadarLOD(RadarImage::c_rlNone);
            if (!m_pModernSectorMap->GetValue())
                TurnOffOverlayFlags(ofSectorPane); // see ToggleLiveBase
            SetMapInHangar(false);
            return;
        }

        // Otherwise it can be another sector, the place where we died, or one that the server stopped telling us about when we changed base
        IstationIGC* pstation = trekClient.GetShip()->GetStation();
        bKeepsView = bKeepsView && pstation && pstation->GetObjectID() == m_idStationInCommand && trekClient.GetViewCluster() == pstation->GetCluster();
        if (m_bLiveWindow)
        {
            ShowLiveWindow(bKeepsView);
            return;
        }
        if (!bKeepsView)
            trekClient.RequestViewCluster(NULL);
        UpdateOverlayFlags();
        SetCameraMode(cmExternalLiveBase);
        m_pradarImage->SetRadarLOD((RadarImage::RadarLOD)m_radarCommand);
        TurnOnOverlayFlags(ofSectorPane);
        PositionCommandView(NULL, bKeepsView ? 2.0f : 0.0f);
        ShowLiveView();
        // From the command view, the mouse is over other things now without having moved. Until it does, the name of what it was over there
        // would still be drawn, and over our panels.
        EngineWindow::DoHitTest();
    }

    // At the start of a frame: the setting, the button to the hangar and the way back can all change which one shows
    void UpdateLiveBase()
    {
        if (m_bLiveBaseLight != (IsShowingLiveBase() || IsShowingLiveWindow()))
        {
            m_bLiveBaseLight = !m_bLiveBaseLight;
            debugf("Live base: the light is %s, the sector has %.2f and %.2f\n", m_bLiveBaseLight ? "brighter" : "as in flight", m_ambientLevel, m_ambientLevelBidirectional);
            UpdateBidirectionalLighting();
        }

        if (m_bDropView)
        {
            m_bDropView = false;
            if (m_viewmode == vmLoadout || (IsShowingNewHangar() && !m_bLiveBase && !m_bLiveWindow))
                trekClient.RequestViewCluster(NULL);
        }

        if (m_pimageLiveView && !IsShowingLiveBase())
            DropLiveView();

        if ((m_bLiveBase || m_bLiveWindow) && !trekClient.m_fm.IsConnected() && !Training::IsTraining())
            return; // the connection was just lost, so another screen is about to open
        if (!IsShowingNewHangar() || IsGameSetupOpen() || !trekClient.GetShip() || !trekClient.GetShip()->GetStation()
            || trekClient.IsLockedDown() || (WantsLiveBase() == m_bLiveBase && WantsLiveWindow() == m_bLiveWindow))
            return;
        m_pwrapImageTop->RemoveCapture();
        OpenHangarScreen(true);
        SetHangarView(false);
        UpdateOverlayFlags();
    }

    void ToggleOldUi()
    {
        m_pUseOldUi->SetValue(!m_pUseOldUi->GetValue());
        debugf("Home: the setting is now %s\n", m_pUseOldUi->GetValue() ? "classic" : "new");

        if (m_pitemToggleUseOldUi != NULL) {
            m_pitemToggleUseOldUi->SetString(GetOldUiMenuString());
        }

        if (m_pUseOldUi->GetValue() == m_bOldHomeMade)
            return; // changed back before it counted

        if (CanMakeHomeAgain()) {
            // not from inside the menu's own click, and the menu goes away with the screen
            CloseMenu();
            m_bHomeChangeAsked = true;
        }
        else
            SayHomeChangesLater();
    }

    // The ship and the name instead of a black window until the home screen is there, for players who have the new one.
    // It shows once, and only the first real frame replaces it. Without it the window stays black, as before.
    void ShowStartPicture()
    {
        if (m_pConfiguration->GetBool(c_szClassicHomeSetting, false)->GetValue())
            return;
        UiEngine::SetOriginalColors(m_pConfiguration->GetBool("Ui.OriginalColors", true)->GetValue());
        const bool bShown = ShowPictureNow([this]() -> TRef<Image> {
            TRef<Image> pimage = m_pUiEngine->LoadImageFromLua(UiScreenConfiguration::Create("global/start.lua", {}, {}));
            pimage->Update();
            if (pimage->GetBounds().GetRect().IsEmpty())
                pimage = NULL; // the script failed, and lua.log says why
            return pimage;
        });
        LogStartupStep(bShown ? "start picture shown" : "no start picture");
    }

    TRef<Screen> CreateHomeScreen()
    {
        m_bOldHomeMade = m_pUseOldUi->GetValue();
        return CreateIntroScreen(GetModeler(), *m_pUiEngine, m_bOldHomeMade);
    }

    // The home screen is up, and nothing is being connected to, joined or downloaded.
    bool CanMakeHomeAgain()
    {
        return m_screen == ScreenIDIntroScreen && m_pscreen && m_pscreen->CanBeMadeAgain()
            && !trekClient.m_fm.IsConnected() && !trekClient.m_pAutoDownload;
    }

    void SayHomeChangesLater()
    {
        m_pmessageBox = CreateMessageBox("The home screen changes the next time it opens.", NULL, true, false);
        m_pmessageBox->GetEventSource()->AddSink(new CloseNotificationSink(this));
        GetPopupContainer()->OpenPopup(m_pmessageBox, false);
    }

    // At the start of a frame, so nothing of the old screen or the menu is still running.
    void UpdateHomeScreen()
    {
        if (!m_bHomeChangeAsked)
            return;
        m_bHomeChangeAsked = false;

        if (m_screen != ScreenIDIntroScreen)
            return; // left in the meantime, so the next home screen is the chosen one anyway

        // a popup can be about a connection that has only just begun
        if (CanMakeHomeAgain() && GetPopupContainer()->IsEmpty()) {
            m_bMakingHomeAgain = true;
            screen(ScreenIDIntroScreen);
            m_bMakingHomeAgain = false;
        }
        else
            SayHomeChangesLater();
    }

    void ToggleShowJoystickIndicator()
    {
        if (m_bShowJoystickIndicator)
        {
            m_bShowJoystickIndicator = false;
            SavePreference("ShowJoystickIndicator", FALSE);
        }
        else
        {
            m_bShowJoystickIndicator = true;
            SavePreference("ShowJoystickIndicator", TRUE);
        }

        if (m_pitemToggleShowJoystickIndicator != NULL) {
            m_pitemToggleShowJoystickIndicator->SetString(GetShowJoystickIndicatorMenuString());
        }
    }

	//Imago 7/8/09 #24
    void ToggleShowGrid()
    {
		//only do this when loading, save is in the cycle
		m_bCommandGrid = !m_bCommandGrid;
    }

    void SetRadarLOD(DWORD value)
    {
		//only do this when loading, save is in the cycle
		m_radarCockpit = m_radarCommand = value;
    }

	//Imago 7/8/09 #24
    void SetGamma(ZString& value)
    {
       //we save only when loading non-default or terminate()
		GetEngine()->SetGammaLevel(atof(ZString(value)));
        SavePreference("Gamma", value);
    }

	// #294 - Turkey returns true if the requested value was within range (1-20), false otherwise
	bool SetChatLines(DWORD value)
	{
		bool bInRange = false;
		if (value >= 1)
		{
			if (value > c_cChatLinesMax) m_pnumberChatLinesDesired->SetValue((float)c_cChatLinesMax);
			else
			{
				m_pnumberChatLinesDesired->SetValue((float)value);
				bInRange = true;
			}
		}
		else
		{
			m_pnumberChatLinesDesired->SetValue(1.0f);
		}

		m_pnumberChatLines->SetValue((float)std::min(GetChatLines(), m_cOldChatLinesMost));

		return bInRange;
	}

    void SetChatFontSize(DWORD value)
    {
        if (value < 1) {
            m_pchatSize->SetValue(3.0f);
            return;
        }
        if (value > 3) {
            m_pchatSize->SetValue(1.0f);
            return;
        }
        m_pchatSize->SetValue(int(value));
    }

    void ToggleFlipY()
    {
        m_bFlipY = !m_bFlipY;

        SavePreference("FlipY", m_bFlipY);

        if (m_pitemToggleFlipY != NULL) {
            m_pitemToggleFlipY->SetString(GetFlipYMenuString());
        }
    }

    void ToggleEnableFeedback()
    {
        m_bEnableFeedback = !m_bEnableFeedback;

        SavePreference("EnableFeedback", m_bEnableFeedback);

        if (m_pitemToggleEnableFeedback != NULL) {
            m_pitemToggleEnableFeedback->SetString(GetEnableFeedbackMenuString());
        }
    }
	
	//Imago 7/10
    void ToggleEnableFFAutoCenter()
    {
		if (GetInputEngine() == NULL || GetInputEngine()->GetJoystick(0) == NULL)
			return;

        m_bFFAutoCenter = !m_bFFAutoCenter;

        SavePreference("FFAutoCenter", m_bFFAutoCenter);

        if (m_pitemToggleFFAutoCenter != NULL) {
            m_pitemToggleFFAutoCenter->SetString(GetFFAutoCenterMenuString());
        }
		GetInputEngine()->GetJoystick(0)->SetRanges();
    }

    void RenderSizeChanged(bool bSmaller)
    {
        EngineWindow::RenderSizeChanged(bSmaller);
        if (bSmaller && GetFullscreen()) {
            m_pwrapNumberStyleHUD->SetWrappedValue(new Number(1.0f));
        } else {
            m_pwrapNumberStyleHUD->SetWrappedValue(m_pnumberStyleHUD);
        }
    }

    // Reloads the sound mdls.
    // this is a hack added to make art's life easier
    void ResetSound()
    {
        // reload the sound-related MDLs
        GetModeler()->UnloadNameSpace("quickchat");
        GetModeler()->UnloadNameSpace("sounddef");
        InitializeQuickChatMenu();
        InitializeSoundTemplates();

        // reset the SFX
        trekClient.ResetSound();
    }

    void SwitchSoundQuality()
    {
        switch (m_soundquality)
        {
        case ISoundEngine::minQuality:
            m_soundquality = ISoundEngine::midQuality;
            break;

        case ISoundEngine::midQuality:
            m_soundquality = ISoundEngine::maxQuality;
            break;

        case ISoundEngine::maxQuality:
            m_soundquality = ISoundEngine::minQuality;
            break;

        default:
            ZAssert(false);
            m_soundquality = ISoundEngine::minQuality;
            break;
        }

        ZSucceeded(m_pSoundEngine->SetQuality(m_soundquality));
        SavePreference("SoundQuality", (DWORD)m_soundquality);

        if (m_pitemSoundQuality != NULL)
            m_pitemSoundQuality->SetString(GetSoundQualityMenuString());
    };

	//Imago #215 8/10
    void SwitchMouseAccel()
    {
        switch (m_iMouseAccel)
        {
        case 0:
            m_iMouseAccel = 1;
            break;

        case 1:
            m_iMouseAccel = 2;
            break;

        case 2:
            m_iMouseAccel = 0;
            break;

        default:
            ZAssert(false);
            m_iMouseAccel = 0;
            break;
        }

		GetInputEngine()->GetMouse()->SetAccel(m_iMouseAccel);
		SavePreference("MouseAcceleration", (DWORD)m_iMouseAccel);

        if (m_pitemToggleMouseAccel != NULL)
            m_pitemToggleMouseAccel->SetString(GetMouseAccelMenuString());
    };

    void SwitchWheelDelay() //Spunky #282
    {
		if (++m_iWheelDelay == 5)
			m_iWheelDelay = 0;

        SavePreference("WheelDelay", (DWORD)m_iWheelDelay);

		if (m_pitemToggleWheelDelay != NULL)
            m_pitemToggleWheelDelay->SetString(GetWheelDelayMenuString());
	};

    void ToggleSoundHardware()
    {
        m_bEnableSoundHardware = !m_bEnableSoundHardware;

        SavePreference("SoundHardwareAcceleration", (DWORD)m_bEnableSoundHardware);

        ZSucceeded(m_pSoundEngine->EnableHardware(m_bEnableSoundHardware));

        if (m_pitemToggleSoundHardware != NULL)
            m_pitemToggleSoundHardware->SetString(GetSoundHardwareMenuString());
    }

	void ToggleUseDSound8()
	{
		m_bUseDSound8 = !m_bUseDSound8;

		SavePreference("UseDSound8", (DWORD)m_bUseDSound8);

		if(m_pitemToggleDSound8Usage != NULL)
			m_pitemToggleDSound8Usage->SetString(GetDSound8EnabledString());
	}

    void AdjustSFXVolume(float fDelta)
    {
        float fNewValue = std::min(0.0f, std::max(c_nMinGain, m_pnumSFXGain->GetValue() + fDelta));
        m_pnumSFXGain->SetValue(fNewValue);

        SavePreference("SFXGain", (DWORD)-fNewValue);

        if (m_pitemSFXVolumeUp != NULL)
        {
            m_pitemSFXVolumeUp->SetString(
                GetGainMenuString("Sound Effect", m_pnumSFXGain->GetValue(), c_fVolumeDelta));
        }
        if (m_pitemSFXVolumeDown != NULL)
        {
            m_pitemSFXVolumeDown->SetString(
                GetGainMenuString("Sound Effect", m_pnumSFXGain->GetValue(), -c_fVolumeDelta));
        }
    }

    void AdjustVoiceOverVolume(float fDelta)
    {
        float fNewValue = std::min(0.0f, std::max(c_nMinGain, m_pnumVoiceOverGain->GetValue() + fDelta));
        m_pnumVoiceOverGain->SetValue(fNewValue);

        SavePreference("VoiceOverGain", (DWORD)-fNewValue);

        if (m_pitemVoiceOverVolumeUp != NULL)
        {
            m_pitemVoiceOverVolumeUp->SetString(
                GetGainMenuString("Voice Over", m_pnumVoiceOverGain->GetValue(), c_fVolumeDelta));
        }
        if (m_pitemVoiceOverVolumeDown != NULL)
        {
            m_pitemVoiceOverVolumeDown->SetString(
                GetGainMenuString("Voice Over", m_pnumVoiceOverGain->GetValue(), -c_fVolumeDelta));
        }
    }

	//Imago 7/10 #187
    void AdjustFFGain(float fDelta)
    {
        float fNewValue = std::min(10000.0f, std::max(c_nMinFFGain, m_pnumFFGain->GetValue() + fDelta));
        m_pnumFFGain->SetValue(fNewValue);

        SavePreference("FFGain", fNewValue);

        if (m_pitemToggleFFGainUp != NULL)
        {
            m_pitemToggleFFGainUp->SetString(
                GetFFGainMenuString(m_pnumFFGain->GetValue(), c_fFFGainDelta));
        }
        if (m_pitemToggleFFGainDown != NULL)
        {
            m_pitemToggleFFGainDown->SetString(
                GetFFGainMenuString(m_pnumFFGain->GetValue(), -c_fFFGainDelta));
        }

		if (GetInputEngine() != NULL && GetInputEngine()->GetJoystick(0) != NULL)
			GetInputEngine()->GetJoystick(0)->SetRanges();
    }

    void AdjustMouseSens(float fDelta)
    {
        float fNewValue = std::min(2.0f, std::max(0.1f, m_pnumMouseSens->GetValue() + fDelta));
        m_pnumMouseSens->SetValue(fNewValue);

        SavePreference("MouseSensitivity", ZString(fNewValue));

        if (m_pitemToggleMouseSensUp != NULL)
        {
            m_pitemToggleMouseSensUp->SetString(
                GetMouseSensMenuString(m_pnumMouseSens->GetValue(), c_fMouseSensDelta));
        }
        if (m_pitemToggleMouseSensDown != NULL)
        {
            m_pitemToggleMouseSensDown->SetString(
                GetMouseSensMenuString(m_pnumMouseSens->GetValue(), -c_fMouseSensDelta));
        }
		
		GetInputEngine()->GetMouse()->SetSensitivity(fNewValue);
    }
	//Imago

    ZString GetPostersMenuString()
    {
        return (m_pwrapImagePosters->GetImage() != Image::GetEmpty()) ? "Posters On " : "Posters Off ";
    }

    ZString GetDebrisMenuString()
    {
		//LANS - multiple debris options
		static const ZString	c_strLow("Debris Low");
		static const ZString	c_strMed("Debris Medium");
		static const ZString	c_strHigh("Debris High");
		static const ZString	c_strOff("Debris Off");

		if (m_debrisDensity->GetValue() == 0.8f) {
			return c_strHigh;
		}
		else if (m_debrisDensity->GetValue() == 1.0f) {
			return c_strMed;
		}
		else if (m_debrisDensity->GetValue() == 1.5f) {
			return c_strLow;
		}
		else {
			return c_strOff;
		}
        //return (m_pwrapGeoDebris->GetGeo() != Geo::GetEmpty())   ? "Debris On " : "Debris Off ";
    }

    ZString GetEnvironmentMenuString()
    {
        return (m_pwrapImageEnvironment->GetImage() == m_pimageEnvironment) ? "Environment On " : "Environment Off ";
    }

// yp Your_Persona August 2 2006 : MaxTextureSize Patch //Imago 7/18/09
	ZString GetMaxTextureSizeMenuString()
    {
		int i = 0;
		int j = 2;

		i = 8 + g_DX9Settings.m_iMaxTextureSize;

		j = pow((float)j,(float)i);
        return "Max Texture Size ("  + ZString( j)  + ") ";
    }

	/* pkk May 6th: Disabled bandwidth patch
	// w0dk4 June 2007: Bandwith Patch
	ZString GetBandwidthMenuString()
	{
		if(trekClient.MaxBandwidth() == 2)
			return "Bandwidth: Dial-Up (33k)";
		if(trekClient.MaxBandwidth() == 4)
			return "Bandwidth: Dial-Up (56k)";
		if(trekClient.MaxBandwidth() == 8)
			return "Bandwidth: Broadband (128k)";
		if(trekClient.MaxBandwidth() == 16)
			return "Bandwidth: Broadband (512k)";
		if(trekClient.MaxBandwidth() == 32)
			return "Bandwidth: Broadband (>1mbit)";

		return "Error";
	}*/


	// Imago #215 8/10
    ZString GetMouseSensMenuString(float fCurrentSens, float fDelta)
    {
        ZString strResult = ((fDelta > 0) ? "Raise " : "Lower ") + ZString("Mouse Sensitivity ");
        if (fCurrentSens >= 2 && fDelta > 0)
        {
            strResult += "(highest)";
        }
        else if (fCurrentSens <= 0.1f && fDelta < 0)
        {
            strResult += "(lowest)";
        }
        else
        {
			float value = (std::min(2.0f, std::max(0.1f, fCurrentSens + fDelta))) * 100;
			char szValue[4] = {'\0'};
			sprintf(szValue,"%.0f",value);
            strResult += "to " + ZString(szValue) + " %";
        }

        return strResult;
    }

	ZString GetMouseAccelMenuString()
	{
		if(m_iMouseAccel == 0)
			return "Mouse Acceleration: Off";
		if(m_iMouseAccel == 1)
			return "Mouse Acceleration: Low (2x)";
		if(m_iMouseAccel == 2)
			return "Mouse Acceleration: High (4x)";

		return "Error";
	}

	//Spunky #282
	ZString GetWheelDelayMenuString()
	{
		static const ZString str[] = {"Max", "High", "Med", "Min", "None"};
		if (m_iWheelDelay >= 0 && m_iWheelDelay < 5)
			return "Wheel & Keyboard Throttle Delay: " + str[m_iWheelDelay];
		return "Error";
	}

	//Imago 7/10
    ZString GetFFAutoCenterMenuString()
    {
        return (m_bFFAutoCenter) ? "Auto Center On" : "Auto Center Off ";
    }
	//

    ZString GetRoundRadarMenuString()
    {
        return (m_bRoundRadar) ? "Round Radar" : "Square Radar";
    }

    ZString GetCensorChatsMenuString()
    {
        return (CensorDisplay ()) ? "Censor Display" : "Don't Censor Display";
    }

    ZString GetStickyChaseMenuString ()
    {
        return m_bPreferChaseView ? "Default To Chase View" : "Default To Cockpit View";
    }

    ZString GetContributeLootMenuString()
    {
        return "Loot To Commander: " + ZString(m_pContributeLoot->GetValue() ? "On" : "Off");
    }

    ZString GetLootSettingPlaceMenuString()
    {
        return "Loot Setting In New Hangar: " + ZString(m_pLootSettingInHangar->GetValue() ? "On" : "Off");
    }

    ZString GetFilterChatsToAllMenuString()
    {
        return trekClient.FilterChatsToAll() ? "Filter Chats Sent To All" : "Don't Filter Chats Sent To All";
    }

    ZString GetFilterQuickCommsMenuString()
    {
        return trekClient.FilterQuickComms() ? "Filter Voice Commands" : "Don't Filter Voice Commands";
    }

	//TheBored 30-JUL-07: Filter Unknown Chat patch
    ZString GetFilterUnknownChatsString()
    {
        return trekClient.FilterUnknownChats() ? "Filter Unknown Chats" : "Don't Filter Unknown Chats";
    }

    ZString GetFilterLobbyChatsMenuString()
    {
		//TheBored 25-JUN-07: Added a new option so the user can choose if PMs are filtered.
        switch (trekClient.FilterLobbyChats())
        {
            case 1:
                return "Filter Chats Sent From Lobby";
                break;
            case 2:
                return "Filter Chats Sent From Lobby Including PMs";
                break;
            case 3:
                return "Don't Filter Chats Sent From Lobby";
                break;
            default:
                return "Default Case"; //TB: Shouldn't happen, but left in for testing.
                break;
        }
    }

	// #294 - Turkey
	ZString GetIncreaseChatLinesMenuString()
	{
		if (GetChatLines() >= c_cChatLinesMax) return "Chat Lines At Maximum";
		return "Increase To " + ZString((int)m_pnumberChatLinesDesired->GetValue() + 1) + " Chat Lines";
	}

	// #294 - Turkey
	ZString GetReduceChatLinesMenuString()
	{
		if (m_pnumberChatLinesDesired->GetValue() < 1.1f) return "Chat Lines At Minimum";
		return "Reduce To " + ZString((int)m_pnumberChatLinesDesired->GetValue() - 1) + " Chat Lines";
	}

    ZString GetChangeChatSizeMenuString()
    {
        if (m_pchatSize->GetValue() == 1.0f)
        {
            return "Chat Size: Small";
        }
        else if (m_pchatSize->GetValue() == 2.0f)
        {
            return "Chat Size: Large";
        }
        else if (m_pchatSize->GetValue() == 3.0f)
        {
            return "Set Chat: Huge";
        }
                
        return "Invalid Chat size";

    }

    ZString GetLinearControlsMenuString()
    {
        return (m_bLinearControls) ? "Linear Joystick Control Response" : "Quadratic Joystick Control Response";
    }

    ZString GetStarsMenuString()
    {
        return (m_pwrapImageStars->GetImage() != Image::GetEmpty()) ? "Stars On " : "Stars Off ";
    }

    ZString GetStrobesMenuString()
    {
        return ThingGeo::GetShowLights() ? "Strobes On " : "Strobes Off ";
    }

    ZString GetTrailsMenuString()
    {
        return ThingGeo::GetShowTrails() ? "Trails On " : "Trails Off ";
    }

    ZString GetBoundsMenuString()
    {
        return ThingGeo::GetShowBounds() ? "Bounds On " : "Bounds Off ";
    }

    ZString GetTransparentObjectsMenuString()
    {
        return ThingGeo::GetTransparentObjects() ? "Transparent Objects On " : "Transparent Objects Off ";
    }

    ZString GetLensFlareMenuString()
    {
        return (m_bLensFlare) ? "Lens Flare On " : "Lens Flare Off ";
    }

    ZString GetSmokeMenuString()
    {
        switch (ThingGeo::GetShowSmoke())
        {
            case 0:
                return ZString ("Particles Off");
                break;
            case 2: //Imago 8/16/09
                return ZString ("Particles On - Performance");
                break;
            case 1:
                return ZString ("Particles On - Low Quality");
                break;
            case 3:
                return ZString ("Particles On - Medium Quality");
                break;
            default:
                return ZString ("Particles On - High Quality");
                break;
        }
    }

    ZString GetSoundQualityMenuString()
    {
        switch (m_soundquality)
        {
        case ISoundEngine::minQuality:
            return "Sound Quality: Low";

        case ISoundEngine::midQuality:
            return "Sound Quality: Default";

        case ISoundEngine::maxQuality:
            return "Sound Quality: High";

        default:
            ZAssert(false);
            return "<bug>";
        }
    }

    ZString GetSoundHardwareMenuString()
    {
        return m_bEnableSoundHardware ? "Sound Card Acceleration On" : "Sound Card Acceleration Off";
    }

	// mdv new sound8 or old sound engine
	// mmf changed wording
	ZString GetDSound8EnabledString()
	{
		return m_bUseDSound8 ? "DirectSound (Restart Reqd.): New" : "DirectSound (Restart Reqd.): Old";
	}

    ZString GetBidirectionalLightingMenuString()
    {
        return (m_bBidirectionalLighting) ? "Bidirectional Lighting On " : "Bidirectional Lighting Off ";
    }

    ZString GetChatHistoryHUDMenuString()
    {
        return (m_pboolChatHistoryHUD->GetValue()) ? "Chat History On " : "Chat History Off ";
    }

    ZString GetCenterHUDMenuString()
    {
        return (m_pboolCenterHUD->GetValue()) ? "Center HUD On " : "Center HUD Off ";
    }

    ZString GetTargetHUDMenuString()
    {
        return (m_pboolTargetHUD->GetValue()) ? "Target HUD On " : "Target HUD Off ";
    }

    ZString GetStyleHUDMenuString()
    {
        return HudStyleMenuText(int(m_pnumberStyleHUD->GetValue()));
    }

    const ZString& GetDeadzoneMenuString()
    {
		static const ZString    strLarge = "Large dead zone";
		//static const ZString    strNone = "No dead zone";
		static const ZString    strSmall = "Small dead zone";
		static const ZString    strSmallest = "Smallest dead zone";
		static const ZString    strInvalid = "Invalid dead zone";
		int     iDZ = int(g_fJoystickDeadZone * 100);
        switch (iDZ)
        {
           // case 0:
			//	return strNone;
			case 4:
				return strSmallest;
			case 10:
				return strSmall;
			case 30:
				return strLarge;
            default:
				return strInvalid;
        }
    }

    ZString GetVirtualJoystickMenuString()
    {
        return (m_bEnableVirtualJoystick ? "Use Mouse As Virtual Joystick: On " : "Use Mouse As Virtual Joystick: Off ");
    }

    ZString GetFlipYMenuString()
    {
        return (m_bFlipY ? "Y Axis Flipped " : "Y Axis Not Flipped ");
    }

    ZString GetOldUiMenuString()
    {
        return "Home screen: " + ZString(m_pUseOldUi->GetValue() ? "Classic" : "New");
    }

    ZString GetModernMapMenuString()
    {
        return "Map in new hangar: " + ZString(m_pModernSectorMap->GetValue() ? "Modern" : "Classic");
    }

    ZString GetModernChatAndMapMenuString()
    {
        return "Chat and map: " + ZString(m_pModernChatAndMap->GetValue() ? "Modern" : "Classic");
    }

    ZString GetEscapeMenuMenuString()
    {
        return "Escape menu: " + ZString(m_pClassicEscapeMenu->GetValue() ? "Classic" : "New");
    }

    ZString GetModernMarkerColorsMenuString()
    {
        return "Marker colors: " + ZString(m_pModernMarkerColors->GetValue() ? "Friend and enemy" : "Team");
    }

    ZString GetModernPartsMenuString()
    {
        return "Pictures in new loadout: " + ZString(m_pModernPartPictures->GetValue() ? "Modern" : "Classic");
    }

    ZString GetModernShipsMenuString()
    {
        return "Ship list in new loadout: " + ZString(m_pModernShipList->GetValue() ? "Modern" : "Classic");
    }

    ZString GetModernBuyMenuString()
    {
        return "Buy button in new loadout: " + ZString(m_pModernBuyButton->GetValue() ? "Modern" : "Classic");
    }

    ZString GetModernTeamsMenuString()
    {
        return "Balance buttons on team screen: " + ZString(m_pModernTeamButtons->GetValue() ? "Modern" : "Classic");
    }

    ZString GetOriginalColorsMenuString()
    {
        return "Colors of new screens: " + ZString(m_pOriginalColors->GetValue() ? "Original" : "Cyan");
    }

    ZString GetOtherSectorsMenuString()
    {
        return "Other sectors in F3: " + ZString(m_pOtherSectors->GetValue() ? "On" : "Off");
    }

    ZString GetRadarIn3DMenuString()
    {
        const bool on = ZonesLineIsOn(m_pRadarIn3D->GetValue(), { ShowsScanZones() });
        return ZString(GetZonesName()) + (on ? ": On" : ": Off");
    }

    ZString GetLiveBaseMenuString()
    {
        return "View in new hangar: " + ZString(GetHangarViewText(GetChosenHangarView()));
    }

    ZString GetNewBaseUiMenuString()
    {
        return "Hangar: " + ZString(m_pUseOldBaseUi->GetValue() ? "Classic" : "New");
    }

    ZString GetShowJoystickIndicatorMenuString()
    {
        return "Joystick Indicator: " + ZString(m_bShowJoystickIndicator ? "On" : "Off");
    }

    ZString GetEnableFeedbackMenuString()
    {
        return (m_bEnableFeedback ? "Force Feedback Enabled " : "Force Feedback Disabled ");
    }

    ZString GetGainMenuString(const ZString& strSoundType, float fCurrentGain, float fDelta)
    {
        ZString strResult = ((fDelta > 0) ? "Raise " : "Lower ") + strSoundType + " Volume ";
        if (fCurrentGain >= 0 && fDelta > 0)
        {
            strResult += "(maxed)";
        }
        else if (fCurrentGain <= c_nMinGain && fDelta < 0)
        {
            strResult += "(off)";
        }
        else
        {
            strResult += "to " + ZString(std::min(0.0f, std::max(c_nMinGain, fCurrentGain + fDelta))) + " dB";
        }

        return strResult;
    }

	//Imago 7/10
    ZString GetFFGainMenuString(float fCurrentGain, float fDelta)
    {
        ZString strResult = ((fDelta > 0) ? "Raise " : "Lower ") + ZString("Force Feedback Gain ");
        if (fCurrentGain >= 10000 && fDelta > 0)
        {
            strResult += "(maxed)";
        }
        else if (fCurrentGain <= c_nMinFFGain && fDelta < 0)
        {
            strResult += "(off)";
        }
        else
        {
            strResult += "to " + ZString(std::min(10000.0f, std::max(c_nMinFFGain, fCurrentGain + fDelta) / 100)) + " %";
        }

        return strResult;
    }

	//imago WIP 6/30/09 7/18/09

	ZString GetAAString()
	{
		return "Antialiasing (" + ZString(CD3DDevice9::Get()->GetDeviceSetupParams()->szAAType) + ")";
	}
	ZString GetMipString()
	{
		ZString strResult = (CD3DDevice9::Get()->GetDeviceSetupParams()->bAutoGenMipmap) ? "Yes" : "No";
		return "Auto Mipmap (" + strResult + ")";
	}
	ZString GetVsyncString()
	{
		ZString strResult = (CD3DDevice9::Get()->GetDeviceSetupParams()->bWaitForVSync) ? "On" : "Off";
		return "Vertical Sync (" + strResult + ")";
	}

    void DoInputConfigure()
    {
        CloseMenu();
        if (OpenNewControls(false, "", true))
            return;
        TRef<IPopup> ppopup =
            m_ptrekInput->CreateInputMapPopup(
                GetModeler(),
                TrekResources::SmallFont(),
                GetTime()
            );

        ++g_controlsOpened;
        GetPopupContainer()->OpenPopup(ppopup);
    }

    void CloseMenu()
    {
        GetPopupContainer()->ClosePopup(m_pmenu);
        m_pmenu = NULL;
    }


    void OnGameState()
    {
        GetPopupContainer()->OpenPopup(
            CreateMissionParametersPopup(GetModeler())
        );
    }

	// w0dk4 player-pings feature
	void ShowPlayerPings()
    {
        if (UiEngine* puiEngine = GetNewLook()) {
            if (TRef<IPopup> ppopup = CreateNewPingsPopup(*puiEngine)) {
                GetPopupContainer()->OpenPopup(ppopup);
                return;
            }
        }

		const ShipListIGC* ships = trekClient.m_pCoreIGC->GetShips();

		ZString str1;
		str1 += "<Color|yellow><Font|medBoldVerdana>Connection Info of Players<Font|smallFont><Color|white><p><p>";
		ZString str2;
		PlayerInfo* pPlayerInfo;
		ShipID shipID;

		int iAveragePing = 0;
		int iAverageLoss = 0;
		int iShips = 0;

		for (ShipLinkIGC*   l = ships->first();
                     (l != NULL);
                     l = l->next())
        {
            IshipIGC*  s = l->data();

			unsigned int m_ping;
			unsigned int m_loss;

			if ((pPlayerInfo = (PlayerInfo*)s->GetPrivateData()) && (pPlayerInfo == trekClient.GetPlayerInfo())){
				pPlayerInfo->GetConnectionData(&m_ping,&m_loss);

				if(m_ping > 1000)
					m_ping = 999;
				if(m_ping < 10)
					m_ping = 10;

				if(m_loss > 100)
					m_loss = 99;

				iAveragePing += m_ping;
				iAverageLoss += m_loss;
				iShips++;

				ZString formatPing;
				if(m_ping < 150)
					formatPing = "<Color|green>";
				else if(m_ping < 300)
					formatPing = "<Color|yellow>";
				else
					formatPing = "<Color|red>";

				ZString formatLoss;
				if(m_loss < 5)
					formatLoss = "<Color|green>";
				else if(m_loss < 15)
					formatLoss = "<Color|yellow>";
				else
					formatLoss = "<Color|red>";

				str1 += "<Color|cyan>Your Connection Info<Color|white><p>Ping: " + formatPing + ZString((int)m_ping) + "ms<Color|white>	Packet Loss: " + formatLoss + ZString((int)m_loss) + "%<Color|white><p><p>";

			} else if ((pPlayerInfo = (PlayerInfo*)s->GetPrivateData()) && pPlayerInfo->IsHuman()) {
				pPlayerInfo->GetConnectionData(&m_ping,&m_loss);

				if(m_ping > 1000)
					m_ping = 999;
				if(m_ping < 10)
					m_ping = 10;

				if(m_loss > 100)
					m_loss = 99;

				iAveragePing += m_ping;
				iAverageLoss += m_loss;
				iShips++;

				ZString formatPing;
				if(m_ping < 150)
					formatPing = "<Color|green>";
				else if(m_ping < 300)
					formatPing = "<Color|yellow>";
				else
					formatPing = "<Color|red>";

				ZString formatLoss;
				if(m_loss < 5)
					formatLoss = "<Color|green>";
				else if(m_loss < 15)
					formatLoss = "<Color|yellow>";
				else
					formatLoss = "<Color|red>";

				str2 += "Ping: " + formatPing + ((m_ping < 100) ? ZString("0") : ZString("")) + ZString((int)m_ping)
					+ "ms<Color|white>	Packet Loss: " + formatLoss + ((m_loss < 10) ? ZString("0") : ZString("")) + ZString((int)m_loss) + "%<Color|white>		Name: <Color|cyan>" + ZString(pPlayerInfo->CharacterName()) + "<Color|white><p>";
			}
		}

		if(iShips > 0) {
			iAveragePing = iAveragePing/iShips;
			iAverageLoss = iAverageLoss/iShips;

			ZString formatPing;
				if(iAveragePing < 150)
					formatPing = "<Color|green>";
				else if(iAveragePing < 300)
					formatPing = "<Color|yellow>";
				else
					formatPing = "<Color|red>";

				ZString formatLoss;
				if(iAverageLoss < 5)
					formatLoss = "<Color|green>";
				else if(iAverageLoss < 15)
					formatLoss = "<Color|yellow>";
				else
					formatLoss = "<Color|red>";

			str2 += "<p>Average Ping: " + formatPing + ZString(iAveragePing) + "ms<Color|white>	Average Packet Loss: " + formatLoss + ZString(iAverageLoss) + "%";
		}

        GetPopupContainer()->OpenPopup(
			CreateMMLPopup(
            GetModeler(),
            (str1+str2),
            true)
			);
    }
    // end w0dk4 player-pings feature
    void OnMenuCommand(IMenuItem* pitem)
    {
        DoMenuCommand(pitem->GetID());
    }

    // idm: one of the numbers above. The new Escape menu has no IMenuItem
    void DoMenuCommand(int idm)
    {
        if (OnPickItem(idm))
            return;

        switch (idm) {
            case idmConfigure:
                DoInputConfigure();
                break;

            case idmHelp:
                CloseMenu();
                OnHelp(true);
                break;

            case idmGameDetails:
                CloseMenu();
                OnGameState();
                break;

			// w0dk4 player-pings feature
			case idmPings:
				{
					CloseMenu();
					if (trekClient.m_fm.IsConnected()){
						trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
						BEGIN_PFM_CREATE(trekClient.m_fm, pfmPingDataReq, C, REQPINGDATA)
						END_PFM_CREATE
					}
				}
				break;

            case idmHangar:
                CloseMenu();
                ReturnToHangar();
                break;

            case idmStartMatch:
                CloseMenu();
                StartMatch();
                break;

            case idmReady:
                CloseMenu();
                ConfirmReady();
                break;

            case idmGameSetup:
                CloseMenu();
                OpenGameSetup();
                break;

            case idmLeaveGameSetup:
                CloseMenu();
                CloseGameSetup();
                break;

            case idmVolunteer:
            case idmDecline:
                CloseMenu();
                SetCommandWish(idm == idmVolunteer);
                break;

            case idmExitGame:
                CloseMenu();
                StartQuitMission();
                break;

            case idmExitApp:
                CloseMenu();
                StartClose();
                break;

            case idmTogglePosters:
                TogglePosters();
                break;

            case idmToggleDebris:
                ToggleDebris();
                break;

            case idmToggleStars:
                ToggleStars();
                break;

            case idmToggleEnvironment:
                ToggleEnvironment();
                break;

            case idmOldUi:
                ToggleOldUi();
                break;

            case idmNewBaseUi:
                ToggleNewBaseUi();
                break;

            case idmLiveBase:
                ToggleLiveBase();
                break;

            case idmOtherSectors:
                ToggleOtherSectors();
                break;

            case idmRadarIn3D:
                ToggleRadarIn3D();
                break;

            case idmModernMap:
                ToggleModernMap();
                break;

            case idmModernChatAndMap:
                ToggleModernChatAndMap();
                break;

            case idmModernMarkerColors:
                ToggleModernMarkerColors();
                break;

            case idmShipView:
                SetShipView(NextShipView(m_shipView));
                break;

            case idmLookControls:
                if (m_lookSharing != lookAsToday) {
                    m_lookSharing = NextLookSharing(m_lookSharing);
                    SavePreference("Debug.LookControls", (DWORD)m_lookSharing);
                } else {
                    m_lookSharingAway = NextLookSharing(m_lookSharingAway);
                    SavePreference("LookControls", (DWORD)m_lookSharingAway);
                }
                break;

            case idmEscapeMenu:
                // the other one opens at once
                CloseMenu();
                m_pClassicEscapeMenu->SetValue(!m_pClassicEscapeMenu->GetValue());
                debugf("Escape menu: the setting is now %s\n", m_pClassicEscapeMenu->GetValue() ? "classic" : "new");
                ShowMainMenu();
                break;

            case idmModernParts:
                ToggleModernParts();
                break;

            case idmModernShips:
                ToggleModernShips();
                break;

            case idmModernBuy:
                ToggleModernBuy();
                break;

            case idmModernTeams:
                ToggleModernTeams();
                break;

            case idmOriginalColors:
                ToggleOriginalColors();
                break;

            case idmShowJoystickIndicator:
                ToggleShowJoystickIndicator();
                break;

			/* pkk May 6th: Disabled bandwidth patch
			// w0dk4 June 2007: Bandwith Patch
			case idmBandwidth:
				ToggleBandwidth(trekClient.MaxBandwidth()*2);
				if(trekClient.m_fLoggedOn) {
					// send change to server if connected
					trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
					BEGIN_PFM_CREATE(trekClient.m_fm, pfmBandwidth, C, BANDWIDTH)
					END_PFM_CREATE
					pfmBandwidth->value = trekClient.MaxBandwidth();
				}
                break;*/

			//Imago 7/18/09
			// yp Your_Persona August 2 2006 : MaxTextureSize Patch
            case idmMaxTextureSize:
				//ToggleMaxTextureSize(trekClient.MaxTextureSize()+1); Obsolete REMOVE REVIEW, extra, unneeded functions
				GetEngine()->SetMaxTextureSize(g_DX9Settings.m_iMaxTextureSize + 1);
				SavePreference("MaxTextureSize", g_DX9Settings.m_iMaxTextureSize);
				if (m_pitemMaxTextureSize != NULL) {
					m_pitemMaxTextureSize->SetString(GetMaxTextureSizeMenuString());
				}
				break;

			case idmAA:
                ToggleAA(); //Student 8/11/2022 moved to function ToggleAA()
				break;
			case idmMip:
				GetEngine()->SetAutoGenMipMaps(!g_DX9Settings.m_bAutoGenMipmaps);
				SavePreference("UseAutoMipMaps", g_DX9Settings.m_bAutoGenMipmaps);
				if (m_pitemMip != NULL) {
					m_pitemMip->SetString(GetMipString());
				}
				break;

			case idmVsync:
				//only does anything if the device is fullscreen...but we'll let them push it anyways.
				GetEngine()->SetVSync(!g_DX9Settings.m_bVSync);
				SavePreference("UseVSync", g_DX9Settings.m_bVSync);
				if (m_pitemVsync != NULL) {
					m_pitemVsync->SetString(GetVsyncString());
				}
				break;

            case idmToggleCensorChats:
                ToggleCensorChats ();
                break;

            case idmToggleStickyChase:
                ToggleStickyChase ();
                break;

            case idmToggleContributeLoot:
                ToggleContributeLoot();
                break;

            case idmLootSettingPlace:
                ToggleLootSettingPlace();
                break;

            case idmFilterChatsToAll:
                ToggleFilterChatsToAll();
                break;

            case idmFilterQuickComms:
                ToggleFilterQuickComms();
                break;

			//TheBored 30-JUL-07: Filter Unknown Chat patch
			case idmFilterUnknownChats:
                ToggleFilterUnknownChats();
                break;

            case idmFilterLobbyChats:
                //TheBored 25-JUN-07: Lobby filter change.
				ToggleFilterLobbyChats(trekClient.FilterLobbyChats() + 1);
                break;

				// #294 - Turkey
			case idmIncreaseChatLines:
				IncreaseChatLines();
				break;

				// #294 - Turkey
			case idmReduceChatLines:
				ReduceChatLines();
				break;

            case idmCycleChatSize:
                CycleChatSize();
                break;

            case idmToggleLinearControls:
                ToggleLinearControls ();
                break;

            case idmToggleLargeDeadZone:
                SetDeadzone( (g_fJoystickDeadZone * 100) + 1 ); //Imago 7/8/09 //ToggleLargeDeadZone(); 7/13/09
                break;

            case idmToggleVirtualJoystick:
                ToggleVirtualJoystick();
                break;

            case idmToggleFlipY:
                ToggleFlipY();
                break;

            case idmToggleEnableFeedback:
                ToggleEnableFeedback();
                break;

            case idmToggleStrobes:
                ToggleStrobes();
                break;

            case idmToggleTrails:
                ToggleTrails();
                break;

            case idmToggleBounds:
                ToggleBounds();
                break;

            case idmToggleTransparentObjects:
                ToggleTransparentObjects();
                break;

            case idmToggleSmoke:
                ToggleSmoke();
                break;

            case idmToggleLensFlare:
                ToggleLensFlare();
                break;

            case idmToggleBidirectionalLighting:
                ToggleBidirectionalLighting();
                break;

            case idmToggleChatHistoryHUD:
                ToggleChatHistoryHUD();     //Not persisted
                break;

            case idmToggleCenterHUD:
                ToggleCenterHUD();
                break;

            case idmToggleTargetHUD:
                ToggleTargetHUD();
                break;

            case idmStyleHUD:
                CycleStyleHUD();
                break;

            case idmResetSound:
                ResetSound();
                break;

            case idmSoundQuality:
                SwitchSoundQuality();
                break;

            case idmSoundHardware:
                ToggleSoundHardware();
                break;

			case idmUseDSound8:
				ToggleUseDSound8();
				break;

            case idmSFXVolumeUp:
                AdjustSFXVolume(c_fVolumeDelta);
                break;

            case idmSFXVolumeDown:
                AdjustSFXVolume(-c_fVolumeDelta);
                break;

            case idmVoiceOverVolumeUp:
                AdjustVoiceOverVolume(c_fVolumeDelta);
                break;

            case idmVoiceOverVolumeDown:
                AdjustVoiceOverVolume(-c_fVolumeDelta);
                break;
			// YP: Add cases for rightclick lobby patch
			case idmContextAcceptPlayer:
				contextAcceptPlayer();	CloseMenu();
				break;

			case idmContextRejectPlayer:
				contextRejectPlayer();	CloseMenu();
				break;

			case idmContextMakeLeader:
				contextMakeLeader();	CloseMenu();
				break;

			case idmContextJoinFriend:
				JoinFriend(contextPlayerInfo);	CloseMenu();
				break;

			case idmContextMakeOwner:
				MakeOwner(contextPlayerInfo);	CloseMenu();
				break;

			case idmContextMutePlayer:
				contextMute();			CloseMenu();
				break;

				// BT - STEAM - Enable moderators to ban players by context menu.
			case idmContextKickPlayer:
				contextKickPlayer();			CloseMenu();
				break;

				// BT - STEAM - Enable moderators to ban players by context menu.
			case idmContextBanPlayer:
				contextBanPlayer();				CloseMenu();
				break;

			//Xynth #48 8/2010
			case idmContextDockDrone:
				contextDockDrone();		CloseMenu();
				break;
			//Xynth #197 8/2010
			case idmContextChat:
				contextChat();		CloseMenu();
				break;	

			//Imago #187 7/10
			case idmFFAutoCenter:
				ToggleEnableFFAutoCenter();
				break;

			case idmFFGainUp:
				AdjustFFGain(c_fFFGainDelta);
				break;

			case idmFFGainDown:
				AdjustFFGain(-c_fFFGainDelta);
				break;

			// #215 8/10
			case idmMouseAccel:
				SwitchMouseAccel();
				break;

			//Spunky #282
			case idmWheelDelay: 
				SwitchWheelDelay();
				break;

			case idmMouseSensUp:
				AdjustMouseSens(c_fMouseSensDelta);
				break;

			case idmMouseSensDown:
				AdjustMouseSens(-c_fMouseSensDelta);
				break;
			// End Imago

#ifdef STEAM_APP_ID
			// BT - STEAM
			case idmCallsignTag0:
			case idmCallsignTag1:
			case idmCallsignTag2:
			case idmCallsignTag3:
			case idmCallsignTag4:
			case idmCallsignTag5:
			case idmCallsignTag6:
			case idmCallsignTag7:
			case idmCallsignTag8:
			case idmCallsignTag9:
				SetPlayerCallsign(idm);
				CloseMenu();
				break;

				// BT - STEAM
			case idmCallsignTagNone:
				UnsetPlayerCallsign();
				CloseMenu();
				break;

				// BT - STEAM
			case idmToken0:
			case idmToken1:
			case idmToken2:
			case idmToken3:
			case idmToken4:
				SetPlayerToken(idm);
				CloseMenu();
				break;
#endif
        }
    }

    void SetJiggle(float jiggle)
    {
        m_cameraControl.SetJiggle(jiggle);
    }

    void OverrideCamera(Time now, ImodelIGC* pmodelTarget, bool bOverridePosition)
    {
        m_bHangarInLiveBase = false; // the next docking shows the live base again, if it is chosen
        m_bMapAtLook = false;
        trekClient.LookAtSector(NULL);
        m_freshPanels = 0;
        m_viewmode = vmOverride;
        m_pwrapImageBackdrop->SetImage(trekClient.GetCluster() ? m_pgroupImage3D : Image::GetEmpty());
		m_pscreen = NULL;
		m_pimageScreen = NULL;

        SetCameraMode(cmExternalOverride);

        m_cameraControl.SetAnimatePosition(false);
        m_cameraControl.SetAnimation(0.0f);
        m_cameraControl.SetFOV(s_fDefaultFOV);

        // always use the upright coordinate system as a starting point here
        //m_cameraControl.SetOrientation (trekClient.GetShip()->GetSourceShip()->GetOrientation());
        Orientation     orthogonal (Vector (1.0f, 0.0f, 0.0f), Vector (0.0f, 0.0f, 1.0f));
        m_cameraControl.SetOrientation (orthogonal);

        // this controls how long the launch animation lasts
        m_timeOverrideStop = now + (bOverridePosition ? 5.0f : 3.0f);

        m_bUseOverridePosition = bOverridePosition;

        if (bOverridePosition)
        {
            IshipIGC*       pshipSource = trekClient.GetShip()->GetSourceShip();
            IclusterIGC*    pcluster = pshipSource->GetCluster();
            float           offset = pshipSource->GetRadius() * 2.0f;

            const Vector*   pPositionTarget;
            if (pmodelTarget && (pmodelTarget->GetCluster() == pcluster))
            {
                pPositionTarget = &(pmodelTarget->GetPosition());
                if (pmodelTarget->GetObjectType() == OT_ship)
                    SetTarget(pmodelTarget, c_cidNone);
            }
            else
            {
                static Vector   positionBfr;
                positionBfr = pshipSource->GetPosition() + pshipSource->GetOrientation().GetBackward() * offset;
                pPositionTarget = &positionBfr;
            }

            trekClient.GetShip()->SetCluster(NULL);
            trekClient.SetViewCluster(pcluster);
            // From the base that we are in now, the server shows us this place, unless we look at another one
            if (!trekClient.GetLookCluster() && !trekClient.GetLookWanted())
                trekClient.LookAtSector(pcluster);
            TrackCamera(pshipSource->GetPosition(), *pPositionTarget,
                        offset * 3.0f);
        }
        else
        {
            m_positionOverrideTarget = pmodelTarget->GetPosition();
        }

        UpdateOverlayFlags();
    }

    void EndOverrideCamera(void)
    {
        if (m_bUseOverridePosition)
            SetTarget(NULL, c_cidNone);

        // end the overide camera's special status
        m_cm = cmExternal;

        if (trekClient.flyingF())
        {
            SetViewMode(vmCombat);
        }
        else if (screen() == ScreenIDCombat)
        {
            if (Training::IsTraining ())
            {
                // training missions will usually just put the ship back where
                // it was and proceed. However, this call can signal us that
                // the mission doesn't want to resume for some reason, so
                // we stay in override mode if that happens. The mission *should*
                // terminate when this happens, so it shouldn't last forever.
                if (!Training::RestoreShip ())
                {
                    m_cm = cmExternalOverride;
                    m_timeOverrideStop = m_timeOverrideStop + 10.0f;
                }
            }
            else
            {
                // If we looked at another sector when we were shot down, that look goes on in the base. So first leave the place that the
                // camera showed: opening the hangar takes its look with it.
                if (trekClient.GetLookCluster() && trekClient.GetLookCluster() != trekClient.GetViewCluster())
                    trekClient.SetViewCluster(NULL);
                SetViewMode(trekClient.GetShip()->IsGhost() ? vmCommand : vmHangar);
                PositionCommandView(NULL, 0.0f);
                StartSound(personalJumpSound);
                assert (trekClient.GetShip()->IsGhost() || trekClient.GetViewCluster() == NULL);
                trekClient.ShowLookInBase();
            }
        }
    }

    void SetCameraMode(CameraMode cm)
    {
        // Ignore the set display mode.
        if (m_cm == cmExternalOverride)
            return;

        // allow us to use the external chase as our default instead of the
        // cockpit. This keeps you from having to hit F11 every time you
        // launch or switch to another view. It's not fully tested, so I
        // added a registry key switch. Set "PreferChaseView" in the registry
        // to enable this feature.
        if ((cm == cmCockpit) && m_bPreferChaseView)
            cm = cmExternalChase;

        // the keys for the other cameras go back to our ship
        if (IsLookOnScreen() && CommandCamera(m_cm) && !CommandCamera(cm))
            trekClient.LookAtSector(NULL);

        if (m_cm != cm)
        {
            m_cmOld = m_cm;
            m_cm = cm;
            if (cm == cmExternalLiveWindow || m_cmOld == cmExternalLiveWindow)
                SetViewPlace(cm == cmExternalLiveWindow);

            // in base the sector is farther away than in the command view, which goes on with what it had
            if (cm == cmExternalLiveBase) {
                m_distanceBeforeBase = GetViewDistance();
                m_rollBeforeBase = m_rollCommandCamera;
            }
            else if (m_cmOld == cmExternalLiveBase) {
                m_distanceCommandCamera = m_distanceBeforeBase;
                m_rollCommandCamera = m_rollBeforeBase;
                m_turnCommand.Reset();
                m_bTurningCommand = false;
            }

            if (!CommandCamera(cm))
            {
                m_cameraControl.SetAnimation (InternalCamera(cm) ? 1.0f : 2.0f);
                if (m_bLensFlare)
                    m_pwrapImageLensFlare->SetImage(m_pimageLensFlare);
            }

            // Any camera change restores the FOV
            m_cameraControl.SetFOV(s_fDefaultFOV);

            // adjust the display of damage effects for the camera view
            ThingSitePrivate* pSite; CastTo(pSite, trekClient.GetShip ()->GetSourceShip()->GetThingSite());
            TRef<ThingGeo> pThing = pSite ? pSite->GetThingGeo() : NULL;

            // turn things on or off based on internal or external camera modes
            if (InternalCamera(cm))
            {
                if (InternalCamera(m_cmOld))
                {
                    // going from internal view to internal view
                    //Never animate the change in position
                    m_cameraControl.SetAnimatePosition(false);
                }
                if (pThing)
                    pThing->SetShowDamage (false);
            }
            else if (ExternalCamera (cm))
            {
                if (pThing)
                    pThing->SetShowDamage (true);
            }

            UpdateOverlayFlags();

            // The loadout keeps its own panes when it opens from the live base, as it does from the hangar, where the camera doesn't change.
            // The new loadout does so from the command view too: the old map would cover its chat.
            const bool bKeepsPanes = m_viewmode == vmLoadout && (m_cmOld == cmExternalLiveBase || m_cmOld == cmExternalLiveWindow || m_bNewLoadout);

			// BT - 10/17 - Map and Sector Panes are now shown on launch and remember the pilots settings on last dock. 
			if (m_bShowInventoryPane == true && !bKeepsPanes)
				TurnOnOverlayFlags(ofInventory);

			// BT - 10/17 - Map and Sector Panes are now shown on launch and remember the pilots settings on last dock. 
			if(m_bShowSectorMapPane == true && !bKeepsPanes)
				TurnOnOverlayFlags(ofSectorPane);

            // REVIEW: why not expose this in MDL?
			if (GetOverlayFlags() & (ofInCockpit | ofInChase))
				m_pradarImage->SetRadarLOD((RadarImage::RadarLOD)m_radarCockpit);
            else if (GetOverlayFlags() & (ofInFlightCommand | ofInStationCommand))
                m_pradarImage->SetRadarLOD((RadarImage::RadarLOD)m_radarCommand);
            else
                m_pradarImage->SetRadarLOD(RadarImage::c_rlNone);

        }
    }

    ViewMode    GetViewMode(void) const
    {
        return m_viewmode;
    }

    int GetChatTextSize() const
    {
        return (int)m_pchatSize->GetValue();
    }

    void PageChat(bool bUp)
    {
        if (IsShowingNewHangar() && m_pscreen && !IsGameSetupOpen())
            m_pscreen->OnChatPage(bUp);
        else if (m_screen == ScreenIDCombat && !IsGameSetupOpen() && m_pconsoleImage && m_pconsoleImage->PageFlyingChat(bUp))
            return;     // it scrolled the chat of the Modern flying screen instead of the old list
        else if (m_pchatListPane != NULL) {
            if (bUp)
                m_pchatListPane->PageUp();
            else
                m_pchatListPane->PageDown();
        }
        else if (m_screen != ScreenIDCombat && m_pscreen)
            m_pscreen->OnChatPage(bUp); // the new results screen
    }

    bool IsShowingNewHangar() const
    {
        return m_bNewHangar && m_viewmode == vmHangar;
    }

    bool IsShowingLiveBase() const override
    {
        return m_bLiveBase && IsShowingNewHangar();
    }

    bool IsShowingLiveWindow() const
    {
        return m_bLiveWindow && IsShowingNewHangar();
    }

    ScreenPlace GetScreenPlace() const
    {
        if (m_screen != ScreenIDCombat)
            return ScreenPlace::Home;
        if (m_viewmode == vmHangar || m_viewmode == vmLoadout)
            return ScreenPlace::Base;
        // the map can be open in both
        IshipIGC* pship = trekClient.GetShip();
        return pship && pship->GetSourceShip()->GetStation() ? ScreenPlace::Base : ScreenPlace::Flight;
    }

    bool AreNewScreensInUse() const
    {
        // there are no settings yet while the game starts
        return m_pUseOldUi && m_pUseOldBaseUi
            && ::AreNewScreensInUse(GetScreenPlace(), m_pUseOldUi->GetValue(), m_pUseOldBaseUi->GetValue(), IsModernHUD() ? hudModern : hudClassic);
    }

    // The look of the new screens for the main menu, the player menus and what opens from them. Null while the player uses the old
    // screens here, or if the colors can't be read.
    std::shared_ptr<const MenuLook> GetMenuLook()
    {
        if (!m_pUiEngine || !AreNewScreensInUse())
            return nullptr;

        const std::map<std::string, Color> colors = m_pUiEngine->ReadColors();
        auto plook = std::make_shared<MenuLook>();
        const std::pair<const char*, Color*> names[] = {
            { "panel", &plook->colorBack },
            { "text", &plook->colorText },
            { "panel_hover", &plook->colorSelected },
            { "accent", &plook->colorHeading },
            { "text_soft", &plook->colorKey },
            { "edge", &plook->colorEdge },
        };
        for (const auto& name : names) {
            auto found = colors.find(name.first);
            if (found == colors.end()) {
                debugf("Menu: the new screens have no color \"%s\", so the old menu shows\n", name.first);
                return nullptr;
            }
            *name.second = found->second;
        }
        // the font of the new screens, see Artwork/global/fonts.lua
        plook->fnCreateFont = [](int height) { return CreateEngineFont("Bahnschrift", height, 0, false, false, false); };
        plook->fnGetMouse = [this]() { return GetMousePosition(); };
        plook->heightWindow = (int)GetScreenRectValue()->GetValue().YSize();
        return plook;
    }

    // For a menu that opens at the mouse, while the new screens are in use. Their menus are larger, and could end outside the window.
    Point KeepMenuInWindow(const Point& point, const Point& size)
    {
        if (!AreNewScreensInUse())
            return point;
        const Rect& rect = GetScreenRectValue()->GetValue();
        return Point(
            std::max((float)c_menuMargin, std::min(point.X(), rect.XSize() - c_menuMargin - size.X())),
            std::max((float)c_menuMargin, std::min(point.Y(), rect.YSize() - c_menuMargin - size.Y()))
        );
    }

    // For the screens outside a match. Null while the player uses the classic ones.
    UiEngine* GetHomeLook()
    {
        return m_pUseOldUi->GetValue() ? NULL : (UiEngine*)m_pUiEngine;
    }

    bool WouldOpenNewEscapeMenu(bool bClassicMenu) const
    {
        return m_pUseOldUi && m_pUseOldBaseUi
            && OpensNewEscapeMenu(bClassicMenu, GetScreenPlace(), m_pUseOldUi->GetValue(), m_pUseOldBaseUi->GetValue(), IsModernHUD() ? hudModern : hudClassic);
    }

    // For the Escape menu and the controls that open from it. Null if it's the classic one here.
    UiEngine* GetMenuEngine()
    {
        return m_pUiEngine && m_pClassicEscapeMenu && WouldOpenNewEscapeMenu(m_pClassicEscapeMenu->GetValue()) ? (UiEngine*)m_pUiEngine : nullptr;
    }

    UiEngine* GetNewLook() override
    {
        return m_pUiEngine && AreNewScreensInUse() ? (UiEngine*)m_pUiEngine : nullptr;
    }

    void ShowChoices(const std::vector<std::string>& labels, int now, const std::function<void(int)>& fnChoose) override
    {
        class Sink : public IMenuCommandSink
        {
        private:
            TrekWindowImpl* m_pwindow;
            std::function<void(int)> m_fnChoose;

        public:
            Sink(TrekWindowImpl* pwindow, const std::function<void(int)>& fnChoose) : m_pwindow(pwindow), m_fnChoose(fnChoose) {}

            void OnMenuCommand(IMenuItem* pitem) override
            {
                TRef<Sink> pthis = this; // the menu holds us
                const int index = pitem->GetID() - 1;
                m_pwindow->CloseMenu();
                m_fnChoose(index);
            }
        };

        m_pmenu = CreateMenu(GetModeler(), TrekResources::SmallFont(), new Sink(this, fnChoose), GetMenuLook());
        for (size_t i = 0; i < labels.size(); ++i)
            m_pmenu->AddMenuItem((int)i + 1, ZString((int)i == now ? "* " : "") + labels[i].c_str());
        const Point& pointMouse = GetMousePosition();
        OpenPopup(m_pmenu, KeepMenuInWindow(Point(pointMouse.X(), pointMouse.Y()), m_pmenu->GetRect().Size()));
    }

    MessageBoxDrawer GetMessageBoxDrawer() override
    {
        if (!m_pUiEngine || !AreNewScreensInUse())
            return nullptr;
        return [this](const MessageBoxContent& content) { return DrawNewMessageBox(*m_pUiEngine, content); };
    }

    void OpenJoiningBox(const char* szText) override
    {
        SetWaitCursor();
        if (m_pscreen && m_pscreen->ShowsJoining()) {
            debugf("Home: no box with \"%s\", because the screen says it\n", szText);
            GetPopupContainer()->OpenPopup(CreateUnseenBox([this]() { CancelJoining(); }), false);
        }
        else {
            TRef<IMessageBox> pmessageBox = CreateMessageBox(szText, NULL, false, true);
            pmessageBox->GetEventSource()->AddSink(new CancelJoiningSink(this));
            GetPopupContainer()->OpenPopup(pmessageBox, false);
        }
    }

    class CancelJoiningSink : public IIntegerEventSink {
        TrekWindowImpl* m_pwindow;
    public:
        CancelJoiningSink(TrekWindowImpl* pwindow) : m_pwindow(pwindow) {}
        bool OnEvent(IIntegerEventSource* pevent, int value) override
        {
            m_pwindow->CancelJoining(); // it has no other button
            return false;
        }
    };

    void CancelJoining()
    {
        if (m_pscreen && m_pscreen->CancelJoining())
            return;
        trekClient.CancelJoin();
        if (!GetPopupContainer()->IsEmpty())
            GetPopupContainer()->ClosePopup(NULL);
        RestoreCursor();
    }

    void ShowNewerHomeForTest()
    {
        // the home screen is chosen when it is made, so it is made again (screen() does nothing for the screen that is up)
        m_pUseOldUi->SetValue(false);
        if (m_screen == ScreenIDIntroScreen)
            SetUiScreen(CreateHomeScreen());
    }

    void SetNewBaseUiForTest(bool bNew)
    {
        if (m_pUseOldBaseUi->GetValue() == bNew)
            ToggleNewBaseUi();
    }

    // bIsOpen says that a hangar is up already. If that is the classic one, and the new one isn't wanted or can't be made, it
    // stays: two classic ones can't exist at once, because the first takes the names in its layout away from the second.
    void OpenHangarScreen(bool bIsOpen = false)
    {
        TRef<Screen> pscreen;
        const bool bLiveBase = WantsLiveBase();
        if (bLiveBase)
            pscreen = CreateNewHangarScreen(*m_pUiEngine, true);
        m_bLiveBaseFailed = m_bLiveBaseFailed || (bLiveBase && !pscreen);
        m_bLiveBase = pscreen != NULL;

        const bool bLiveWindow = !pscreen && WantsLiveWindow();
        if (bLiveWindow)
            pscreen = CreateNewHangarScreen(*m_pUiEngine, false, false, m_pliveWindow);
        m_bLiveBaseFailed = m_bLiveBaseFailed || (bLiveWindow && !pscreen);
        m_bLiveWindow = bLiveWindow && pscreen;
        if (!pscreen && !m_pUseOldBaseUi->GetValue())
            pscreen = CreateNewHangarScreen(*m_pUiEngine, false, m_pLiveBase->GetValue() && m_bHangarInLiveBase);
        if (!pscreen && bIsOpen && !m_bNewHangar)
            return;

        m_bNewHangar = pscreen != NULL;
        if (!pscreen)
            pscreen = CreateHangarScreen(GetModeler(), "hangar");
        SetCombatScreen(pscreen);
    }

    bool IsShowingNewLoadout() const
    {
        return m_bNewLoadout && m_viewmode == vmLoadout;
    }

    // bIsOpen as in OpenHangarScreen. The classic loadout has names in its layout too, and a copy of the ship.
    void OpenLoadoutScreen(bool bIsOpen = false)
    {
        TRef<Screen> pscreen;
        if (!m_pUseOldBaseUi->GetValue())
            pscreen = CreateNewLoadoutScreen(*m_pUiEngine);
        if (!pscreen && bIsOpen && !m_bNewLoadout)
            return;

        m_bNewLoadout = pscreen != NULL;
        if (pscreen)
            SetCombatScreen(pscreen);
        else
            SetCombatScreen(CreateLoadout(GetModeler(), GetWindow()->GetTime()));
    }

    #include "viewmode.inl"

    void EnableDisplacementCommandView(bool bEnable)
    {
        m_bEnableDisplacementCommandView = bEnable;
    }

    OverlayMask GetOverlayFlags() const
    {
        return m_voverlaymask[m_viewmode];
    }

    bool KeepFlightPanels() const
    {
        return KeepsPanels((m_viewmode == vmCombat || m_viewmode == vmCommand) && trekClient.flyingF(), IsModernHUD());
    }

    unsigned OpenPanels() const
    {
        const OverlayMask om = GetOverlayFlags();
        return ((om & ofInvestment) ? c_panelInvest : 0)
            | ((om & (ofTeam | ofExpandedTeam)) ? c_panelTeam : 0)
            | ((om & ofGameState) ? c_panelScore : 0);
    }

    OverlayMask OtherPanes() const
    {
        return c_omBanishablePanes & ~(ofInvestment | ofTeam | ofExpandedTeam | ofGameState);
    }

    void CloseOtherPanes(unsigned key)
    {
        const unsigned close = PanelsToClose(key, KeepFlightPanels());
        OverlayMask om = OtherPanes();
        if (close & c_panelInvest) om |= ofInvestment;
        if (close & c_panelTeam) om |= ofTeam | ofExpandedTeam;
        if (close & c_panelScore) om |= ofGameState;
        TurnOffOverlayFlags(om);
    }

    void SetOverlayFlags(OverlayMask om)
    {
        m_voverlaymask[m_viewmode] = om;
        m_freshPanels &= OpenPanels();
        if (m_pconsoleImage) {
            // the new hangar shows some of what the console draws over the old one, and has other places for the rest
            OverlayMask omConsole = om;
            if (IsShowingNewHangar() && (om & ofInHangar)) {
                // the parts are in the loadout. Changing the camera can turn their pane on in base, where it would cover the chat
                omConsole &= ~(ofInHangar | c_omNewBasePanels | ofSectorPane | ofInventory);
                // the old map has a place over the ship, with those panels and with the map key, unless it draws the map itself
                if ((om & (c_omNewBasePanels | ofSectorPane)) && !IsModernMapInHangar())
                    omConsole |= ofMapInNewBase;
            }
            // the new loadout draws all of its own, but not the map
            if (IsShowingNewLoadout())
                omConsole &= ~(ofInLoadout | ofInventory);
            m_pconsoleImage->SetOverlayFlags(omConsole);
        }

        if (om & ofTeam)
            m_pnumberTeamPaneCollapsed->SetValue(1.0f);
        else if (om & ofExpandedTeam)
            m_pnumberTeamPaneCollapsed->SetValue(0.0f);

        if ((om & ofInvestment) == 0)
            SetInvestAsteroid(0);

        m_bOverlaysChanged = true;
    }

    // the normal set & clear were ambiguous

    void TurnOnOverlayFlags(OverlayMask om)
    {
        SetOverlayFlags(m_voverlaymask[m_viewmode] | om);
    }

    void TurnOffOverlayFlags(OverlayMask om)
    {
        SetOverlayFlags(m_voverlaymask[m_viewmode] & ~om);
    }

    void ToggleOverlayFlags(OverlayMask om)
    {
        SetOverlayFlags(m_voverlaymask[m_viewmode] ^ om);
    }

    void ResetOverlayMask()
    {
        m_freshPanels = 0;
        for (int i = 0; i < c_cViewModes; i++)
        {
            m_voverlaymask[i] = 0;
        }
        m_voverlaymask[vmCombat] = ofSectorPane;
        m_voverlaymask[vmCommand] = ofSectorPane;
        // the new hangar has room for its own map, and a click on it switches bases. The map key hides it as before
        const HangarView view = GetChosenHangarView();
        if (!m_pUseOldBaseUi->GetValue() && (view == HangarView::SectorMap || (view == HangarView::LiveSector && m_pModernSectorMap->GetValue())))
            m_voverlaymask[vmHangar] = ofSectorPane;
    }

    void CopyOverlayFlags(OverlayMask om, bool bSet)
    {
        if (bSet)
            TurnOnOverlayFlags(om);
        else
            TurnOffOverlayFlags(om);
    }

    void UpdateOverlayFlags()
    {
        bool bInCommand = GetViewMode() == vmCommand;
        // F3 stays that of a ship in space until a destroyed one is in a base again
        bool bInFlight = trekClient.GetShip()->GetCluster() != NULL || IsLostInCommand();

        CopyOverlayFlags(ofInHangar, GetViewMode() == vmHangar);
        CopyOverlayFlags(ofInLoadout, GetViewMode() == vmLoadout);
        CopyOverlayFlags(ofInFlightCommand, bInFlight && bInCommand);
        CopyOverlayFlags(ofInStationCommand, !bInFlight && bInCommand);
        CopyOverlayFlags(ofInFlight, bInFlight);
        CopyOverlayFlags(ofInCockpit, bInFlight && InternalCamera(GetCameraMode()));
        CopyOverlayFlags(ofInChase, bInFlight && ((GetCameraMode() == cmExternalChase) || ((GetCameraMode() == cmExternalMissile) && (m_pmissileLast == 0))));
        CopyOverlayFlags(ofCommandPane, bInCommand && !(GetOverlayFlags() & c_omBanishablePanes));
        CopyOverlayFlags(ofGloatCam, GetCameraMode() == cmExternalOverride);
    }


    void    TrackCamera(const Vector&       position1,
                        const Vector&       position2,
                        float               length)
    {
        assert ((position2 - position1).LengthSquared() > 0.0f);
        Vector      axis = (position2 - position1).Normalize();
        // GetOrthogonalVector does not return consistent results, which
        // causes an unsightly jump when tracking the camera. I replaced it with
        // some code that is biased toward the camera orientation when building a
        // coordinate system. In an animation, this should choose an initial
        // condition, then use that as a start point for the next frame. That
        // should always give smooth results. BSW 2/2/2000
        //Vector  side = axis.GetOrthogonalVector();
        Orientation orientation = m_cameraControl.GetOrientation();
        Vector      up = orientation.GetUp ();
        float       dot_product = up * axis;
        if (fabsf (dot_product) > 0.95f)
        {
            up = orientation.GetRight ();
            dot_product = up * axis;
            if (fabsf (dot_product) > 0.95f)
                up = orientation.GetRight ();
            assert (up * axis < 0.95f);
        }
        Vector      side = CrossProduct (axis, up);

        m_cameraControl.SetPosition(position1 - axis * (length * 2.0f) + side * (length * 0.25f));

        orientation.TurnTo(axis);
        m_cameraControl.SetOrientation(orientation);
    }

    void ComputeExternalChase (IshipIGC* pShip, Orientation& orientationBfr, Vector& positionBfr, float& offset)
    {
        // get the ship orientation and position
        const Orientation&  shipOrientation = pShip->GetOrientation ();
        const Vector&       shipPosition = pShip->GetPosition();

        // This part is for dealing with the zoomable camera
        float   fZoomDelta = s_fExternalViewDistanceMax - s_fExternalViewDistanceMin;
        offset = (offset - s_fExternalViewDistanceMin) / (fZoomDelta * 0.01);  // maps this into the range 0.0 ... 100.0
        float   fDelayTime = 0.05f + (offset * 0.00333);

        // find the sample index to interpolate
        int     iSampleIndex = FindOlderSample(m_turnRateSamples, ARRAY_OF_SAMPLES_SIZE, m_turnRateSampleIndex, fDelayTime);

        // find the amount to interpolate
        float   fDeltaTime = m_turnRateSamples[m_turnRateSampleIndex].time - (m_turnRateSamples[iSampleIndex].time + fDelayTime);
        int     iNextSampleIndex = (iSampleIndex + 1) % ARRAY_OF_SAMPLES_SIZE;
        float   fIntervalSize = m_turnRateSamples[iNextSampleIndex].time - m_turnRateSamples[iSampleIndex].time;
        float   fInterpolant = GetSamplePart(fDeltaTime, fIntervalSize);

        // compute the angular displacements
        float   fYawDisplacement = 0.0f;
        float   fPitchDisplacement = 0.0f;
        float   fRollDisplacement = 0.0f;

        float   fPreviousYawRate = Interpolate (m_turnRateSamples[iNextSampleIndex].fTurnRate[c_axisYaw], m_turnRateSamples[iSampleIndex].fTurnRate[c_axisYaw], fInterpolant);
        float   fPreviousPitchRate = Interpolate (m_turnRateSamples[iNextSampleIndex].fTurnRate[c_axisPitch], m_turnRateSamples[iSampleIndex].fTurnRate[c_axisPitch], fInterpolant);
        float   fPreviousRollRate = Interpolate (m_turnRateSamples[iNextSampleIndex].fTurnRate[c_axisRoll], m_turnRateSamples[iSampleIndex].fTurnRate[c_axisRoll], fInterpolant);
        float   fTimeInterval = fInterpolant * fIntervalSize * 0.5f;

        while (iNextSampleIndex != m_turnRateSampleIndex)
        {
            fYawDisplacement += (fPreviousYawRate + m_turnRateSamples[iNextSampleIndex].fTurnRate[c_axisYaw]) * fTimeInterval;
            fPreviousYawRate = m_turnRateSamples[iNextSampleIndex].fTurnRate[c_axisYaw];

            fPitchDisplacement += (fPreviousPitchRate + m_turnRateSamples[iNextSampleIndex].fTurnRate[c_axisPitch]) * fTimeInterval;
            fPreviousPitchRate = m_turnRateSamples[iNextSampleIndex].fTurnRate[c_axisPitch];

            fRollDisplacement += (fPreviousRollRate + m_turnRateSamples[iNextSampleIndex].fTurnRate[c_axisRoll]) * fTimeInterval;
            fPreviousRollRate = m_turnRateSamples[iNextSampleIndex].fTurnRate[c_axisRoll];

            Time    oldTime = m_turnRateSamples[iNextSampleIndex].time;
            iNextSampleIndex = (iNextSampleIndex + 1) % ARRAY_OF_SAMPLES_SIZE;
            fTimeInterval = (m_turnRateSamples[iNextSampleIndex].time - oldTime) * 0.5f;
        }
        fYawDisplacement += (fPreviousYawRate + m_turnRateSamples[iNextSampleIndex].fTurnRate[c_axisYaw]) *  fTimeInterval;
        fPitchDisplacement += (fPreviousPitchRate + m_turnRateSamples[iNextSampleIndex].fTurnRate[c_axisPitch]) *  fTimeInterval;
        fRollDisplacement += (fPreviousRollRate + m_turnRateSamples[iNextSampleIndex].fTurnRate[c_axisRoll]) *  fTimeInterval;

        // Compute orientation matrix from angular displacements
        orientationBfr = shipOrientation;
        orientationBfr.Roll (-fRollDisplacement);
        orientationBfr.Pitch (fPitchDisplacement); // not negated, because it is already backwards for some reason
        orientationBfr.Yaw (-fYawDisplacement);

        // compute vector scaling quantities
        float   fRadius = pShip->GetHullType()->GetLength();
        float   fMaxVelocity = pShip->GetHullType()->GetMaxSpeed ();
        Vector  velocityVector = pShip->GetVelocity ();
        float   fVelocity = velocityVector.Length ();
        float   fFractionMaxVelocity = fVelocity / fMaxVelocity;
        if (fVelocity > 0.0f)
        {
            // this computes a proper multiplier for the scalar regardless of what
            // direction the ship is travelling with respect to its orientation
            velocityVector /= fVelocity;
            float   fVelocityScalar = velocityVector * shipOrientation.GetForward ();
            fVelocity *= (fVelocityScalar < 0.0f) ? (fVelocityScalar * 0.5f) : fVelocityScalar;
        }
        float   fFractionMaxForwardVelocity = fVelocity / fMaxVelocity;                     // range 0..1

        // compute vector offset quantities
        float   fCurrentVelocityOffset = fRadius * -0.5f * fFractionMaxVelocity;            // half the radius times the fraction of max velocity
        float   fOldForwardVelocityOffset = fRadius * fFractionMaxForwardVelocity;          // range of the radius * (0 .. 1)
        float   fOldUpOffset = fRadius * 0.3333f;                                           // one quarter of the radius
        float   fCurrentOrientationOffset = offset * 0.5f;                                  // range 0 .. 50
        float   fOldOrientationOffset = (offset + 100.0f) * 0.5f;                           // range 50 .. 100

        // We compute a new location for the camera by combining an offset
        // along the old forward vector, an offset along the new forward
        // vector, an offset along the actual velocity vector, and a bit
        // of up offset so you can see what's on the other side of the ship.
        positionBfr = shipPosition
            + (orientationBfr.GetUp ()                  * fOldUpOffset)
            + (orientationBfr.GetBackward ()            * fOldForwardVelocityOffset)
            + (velocityVector                           * fCurrentVelocityOffset)
            + (shipOrientation.GetBackward ()           * fCurrentOrientationOffset)
            + (orientationBfr.GetBackward ()            * fOldOrientationOffset)
            ;

        // Looking around (free look, the view keys or the joystick hat) circles the ship: the camera turns around it as a
        // whole, so a ship of any size stays where it was in the picture.
        positionBfr = shipPosition
            + orientationBfr.TimesInverse (positionBfr - shipPosition) * (m_cameraControl.GetHeadOrientation() * orientationBfr);

        // don't let the camera mode add an additional offset later
        offset = 0.0f;
    }

    // The art for the cockpit view is <ship model>cockpit.mdl. Ships without it have no cockpit view.
    Geo* GetCockpitFrame(const IhullTypeIGC* pht)
    {
        if (!pht)
            return NULL;
        ZString strModel = ZString(pht->GetModelName()).ToLower();
        if (strModel != m_strCockpitModel) {
            m_strCockpitModel = strModel;
            m_pgeoCockpit = GetModeler()->LoadGeo(strModel + "cockpit", false);
        }
        return m_pgeoCockpit;
    }

    bool HasCockpitFrame(const IhullTypeIGC* pht)
    {
        return GetCockpitFrame(pht) != NULL;
    }

    // For the ship we are the pilot of. Gunners and observers look out from elsewhere.
    Geo* GetOurCockpitFrame()
    {
        IshipIGC* pship = trekClient.GetShip();
        return pship->GetParentShip() ? NULL : GetCockpitFrame(pship->GetBaseHullType());
    }

    void UpdateCockpit(bool bAnimating)
    {
        // not while the camera is still on its way from outside
        if (m_cm != cmCockpitFrame || bAnimating) {
            m_pwrapImageCockpit->SetImage(Image::GetEmpty());
            return;
        }
        Geo* pgeo = GetOurCockpitFrame();
        m_pwrapGeoCockpit->SetGeo(pgeo ? pgeo : Geo::GetEmpty());
        m_pcameraCockpit->SetOrientation(m_cameraControl.GetHeadOrientation());
        m_pcameraCockpit->SetFOV(m_pcamera->GetFOV());
        m_pwrapImageCockpit->SetImage(m_pimageCockpit);
    }

    void UpdateCamera(float dt)
    {
        if (IsSceneAway())
        {
            UpdateCommandView();
            m_cameraControl.Apply(dt, false, false);
            m_pCommandVisibleGeo->SetVisible(true);
            m_pmuzzleFlareImage->SetVisible(false);
            UpdateCockpit(false);
        }
        else if (trekClient.GetCluster())
        {
            // we may be in another ship now, such as an escape pod
            if (m_cm == cmCockpitFrame && !GetOurCockpitFrame())
                SetCameraToFirstPerson();

            bool        bJiggle = false;

            assert (trekClient.GetShip()->GetBaseHullType() || trekClient.GetShip()->GetParentShip());

            IshipIGC*   pshipSource = trekClient.GetShip()->GetSourceShip();

            const Orientation&  shipOrientation = pshipSource->GetOrientation();
            const Orientation*  pMyOrientation;
            //Orientation         orientationBfr;

            float               myRadius = pshipSource->GetRadius();
            const Vector&       myPosition = pshipSource->GetPosition();

            // fill in samples for chase view
            m_turnRateSampleIndex = (m_turnRateSampleIndex + 1) % ARRAY_OF_SAMPLES_SIZE;
            m_turnRateSamples[m_turnRateSampleIndex].fTurnRate[c_axisYaw] = pshipSource->GetCurrentTurnRate (c_axisYaw);
            m_turnRateSamples[m_turnRateSampleIndex].fTurnRate[c_axisPitch] = pshipSource->GetCurrentTurnRate (c_axisPitch);
            m_turnRateSamples[m_turnRateSampleIndex].fTurnRate[c_axisRoll] = pshipSource->GetCurrentTurnRate (c_axisRoll);
            m_turnRateSamples[m_turnRateSampleIndex].time = trekClient.GetCore()->GetLastUpdate ();

            if (InternalCamera(m_cm))
            {
                bJiggle = true;

                const Vector*  poffset;
                if (pshipSource != trekClient.GetShip())
                {
                    assert (trekClient.GetShip()->GetParentShip() != NULL);
                    Mount   turretID = trekClient.GetShip()->GetTurretID();
                    if (turretID != NA)
                    {
                        //Turret orientation always mirrors the orientation of the source ship
                        const Orientation&  clientOrientation = trekClient.GetShip()->GetOrientation();

                        /*
                        if (m_cameraControl.GetAnimation() == 0.0f)
                        {
                            Orientation oTurret = pshipSource->GetHullType()->GetWeaponOrientation(turretID) *
                                                  shipOrientation;
                            m_pmtTurret->SetValue(Matrix(oTurret, Vector::GetZero(), 1.0f));

                            //m_pwrapImageTurret->SetImage(m_pimageTurret);
                            //m_pcameraTurret->SetOrientation(m_cameraControl.GetHeadOrientation() * clientOrientation);
                        }
                        else
                        {
                            //m_pwrapImageTurret->SetImage(Image::GetEmpty());
                        }
                        */

                        /* NYI gun orientation depends on parent ship orientation
                        Orientation oTurret = pshipSource->GetHullType()->GetWeaponOrientation(turretID) *
                                              shipOrientation;

                        orientationBfr = clientOrientation * oTurret;
                        pMyOrientation = &orientationBfr;
                        */
                        pMyOrientation = &clientOrientation;
                        poffset = &(pshipSource->GetHullType()->GetWeaponPosition(turretID));
                    }
                    else
                    {
                        pMyOrientation = &shipOrientation;
                        poffset = &(pshipSource->GetHullType()->GetCockpit());
                    }
                }
                else
                {
                    pMyOrientation = &shipOrientation;

                    poffset = &(pshipSource->GetHullType()->GetCockpit());
                    /*if (m_cameraControl.GetAnimation() == 0.0f)
                    {
                        m_pcameraTurret->SetOrientation(m_cameraControl.GetHeadOrientation());
                    }
                    */
                }

                Vector p = myPosition + *poffset * shipOrientation;

                m_cameraControl.SetPosition(p);      //Do not override the existing animation

                m_cameraControl.SetOrientation(*pMyOrientation);
            }
            else
            {
                //m_pwrapImageTurret->SetImage(Image::GetEmpty());

                if (CommandCamera(m_cm))
                {
                    UpdateCommandView();
                }
                else if (m_cm == cmExternalLiveWindow)
                {
                    m_pliveWindow->UpdateCamera(dt);
                    m_cameraControl.SetAnimation(0.0f);
                    m_cameraControl.SetPosition(m_pliveWindow->GetCamera().GetPosition());
                    m_cameraControl.SetOrientation(m_pliveWindow->GetCamera().GetOrientation());
                }
                else
                {
                    assert (ExternalCamera(m_cm));

                    Orientation         orientationBfr;
                    Vector              positionBfr;

                    const Orientation*  pOrientation;
                    const Vector*       pPosition;
                    float               offset = m_distanceExternalCamera;

                    switch (m_cm)
                    {
                        case cmExternalTarget:
                        {
                            ImodelIGC*  pmodelTarget = GetCurrentTarget();
                            if (pmodelTarget)
                            {
                                {
                                    float   fMin = 5.0f + 2.0f * pmodelTarget->GetRadius();
                                    if (offset < fMin)
                                        offset = m_distanceExternalCamera = fMin;
                                }
                                pPosition = &(pmodelTarget->GetPosition());
                                pOrientation = &m_orientationExternalCamera;
                                break;
                            }
                        }
                        //No break

                        case cmExternal:
                        {
                            {
                                float   fMin = 5.0f + 2.0f * pshipSource->GetRadius();
                                if (offset < fMin)
                                    offset = m_distanceExternalCamera = fMin;
                            }

                            pPosition = &myPosition;
                            pOrientation = &m_orientationExternalCamera;
                        }
                        break;

                        case cmExternalChase:
                        {
                            ComputeExternalChase (pshipSource, orientationBfr, positionBfr, offset);
                            pOrientation = &orientationBfr;
                            pPosition = &(positionBfr);
                        }
                        break;

                        case cmExternalFlyBy:
                        {
                            //Position the camera so that both the target and the player are in view
                            //Basic algorithm:
                            //Aim the camera at the midpoint, back far enough so both are in view
                            ImodelIGC* pmodelTarget = GetCurrentTarget();
                            if (pmodelTarget != NULL)
                            {
                                const Vector&   targetPosition = pmodelTarget->GetPosition();

                                pPosition = &positionBfr;
                                pOrientation = &m_orientationExternalCamera;

                                positionBfr = (0.5f * (targetPosition + myPosition));

                                const Vector& backward = pOrientation->GetBackward();

                                //Now how far back to we have to move the camera to get both in view
                                float   dTarget;
                                {
                                    Vector  delta = targetPosition - positionBfr;

                                    //Find the distance the target is along the forward vector
                                    float   dBackward = delta * backward;

                                    //Find the distance the target is perpendicular to the forward vector
                                    float   dSide = (float)sqrt(delta.LengthSquared() + dBackward * dBackward);

                                    dTarget = dSide * 3.0f + dBackward;  //5.0 == fudge factor based on field of view
                                }

                                float   dMe;
                                {
                                    Vector  delta = myPosition - positionBfr;
                                    float   dBackward = delta * backward;
                                    float   dSide = (float)sqrt(delta.LengthSquared() + dBackward * dBackward);
                                    dMe = dSide * 3.0f + dBackward;
                                }

                                offset = (1.25f * ((dTarget > dMe) ? dTarget : dMe));
                            }
                            else
                            {
                                //Degenerate case ... treat as external chase
                                pPosition = &myPosition;
                                pOrientation = &m_orientationExternalCamera;
                            }
                        }
                        break;

                        case cmExternalOrbit:
                        {
                            m_orientationExternalCamera.Pitch(dt * 0.35f);
                            m_orientationExternalCamera.Yaw(dt * 0.2f);
                            m_orientationExternalCamera.Roll(dt * 0.5f);

                            pPosition = &myPosition;
                            pOrientation = &m_orientationExternalCamera;
                            offset = 5.0f + 2.5f * pshipSource->GetHullType()->GetLength();
                        }
                        break;

                        case cmExternalOverride:
                        {
                            if (!m_bUseOverridePosition)
                                TrackCamera(myPosition, m_positionOverrideTarget,
                                            pshipSource->GetRadius() * 3.0f);

                            offset = -1.0f;
                        }
                        break;

                        case cmExternalStation:
                        {
                            ImodelIGC*  myTarget = GetCurrentTarget();
                            if ((myTarget != NULL) &&
                                (myTarget != pshipSource) &&
                                (pshipSource->GetCluster() == myTarget->GetCluster()) &&
                                (myTarget->GetHitTest() != NULL) &&
                                pshipSource->CanSee(myTarget))
                            {
                                pPosition = &myPosition;
                                pOrientation = &m_orientationExternalCamera;
                                offset = 5.0f + pshipSource->GetRadius() * 2.5f;
                                TrackCamera (myPosition, myTarget->GetPosition(), offset);
                                offset = -1.0f;
                            }
                            else
                            {
                                // no target, or it wasn't visible...
                                // so use external chase view
                                ComputeExternalChase (pshipSource, orientationBfr, positionBfr, offset);
                                pOrientation = &orientationBfr;
                                pPosition = &(positionBfr);

                                // and should we switch back to cockpit?
                            }
                        }
                        break;

                        case cmExternalMissile:
                        {
                            ImissileIGC*    pmissile = pshipSource->GetLastMissileFired();
                            if (pmissile != m_pmissileLast)
                            {
                                m_cmOld = cmExternalMissile;    //Hack: prevent anything weird on the animated transition to the missile
                                m_cameraControl.SetOrientation (pshipSource->GetOrientation ());
                                m_cameraControl.SetAnimation(1.0f); //Force an animation to the new missile/ship position
                                m_pmissileLast = pmissile;
                                UpdateOverlayFlags ();
                            }
                            if (pmissile)
                            {
                                ImodelIGC*  pTarget = pmissile->GetTarget ();
                                if (pTarget && pTarget->GetMission ())
                                    // if the missile has a valid target, we use the tracking camera
                                    TrackCamera (pmissile->GetPosition (), pTarget->GetPosition(), pmissile->GetRadius () * 3.0f);
                                else
                                    // otherwise track the missile and the ship it was fired from
                                    TrackCamera (pmissile->GetPosition (), pshipSource->GetPosition(), pmissile->GetRadius () * 3.0f);
                                offset = -1.0f;
                            }
                            else
                            {
                                // No missile ... treat as a chase view
                                ComputeExternalChase (pshipSource, orientationBfr, positionBfr, offset);
                                pOrientation = &orientationBfr;
                                pPosition = &(positionBfr);

                                // and check to see if we are out of missiles, just for the heck of it
                                // and switch back to cockpit mode if we are?
                            }
                        }
                        break;

                        default:
                        {
                            //Some unsupprted mode ... treat as external
                            pPosition = &myPosition;
                            pOrientation = &m_orientationExternalCamera;
                        }
                    }

                    if (offset >= 0.0f)
                    {

                        m_cameraControl.SetPosition(offset == 0.0f
                                                    ? *pPosition
                                                    // free look turns the camera around what it shows
                                                    : (*pPosition + offset * (m_cameraControl.GetHeadOrientation() * *pOrientation).GetBackward()));
                        m_cameraControl.SetOrientation(*pOrientation);
                    }
                }
            }

            bool    bAnimating = m_cameraControl.Apply(dt, bJiggle, m_pboolTargetHUD->GetValue());

            m_pCommandVisibleGeo->SetVisible(m_bCommandGrid || CommandCamera(m_cm) ||
                                             (bAnimating && CommandCamera(m_cmOld)));

            {
                bool    v = !(InternalCamera(m_cm) &&
                              ((!bAnimating) || InternalCamera(m_cmOld)));

                pshipSource->SetVisibleF(v);
            }

            m_pmuzzleFlareImage->SetVisible(!bAnimating);
            UpdateCockpit(bAnimating);
        }
    }

    void AddMuzzleFlare(const Vector& vecDirection, float duration)
    {
        /*  , doesn't work
        if (vecDirection.LengthSquared() != 0) {
            Point pointNDC;

            if (m_pcamera->TransformEyeToNDC(vecDirection, pointNDC)) {
                m_pmuzzleFlareImage->AddFlare(pointNDC, duration);
            }
        }
        */
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    ZString GetFPSString(float fps, float mspf, Context* pcontext)
    {
        ZString strPosition;

        if (g_pzfFrameDump && g_pzfFrameDump->IsValid())
        {
            ZString str = ZString((int)mspf) + "," + ZString((int)fps) + ",";

            int i;
            for (i=0; i<7; i++)
                str += ZString(g_fdInfo.objects_drawn[i]) + ",";

            for (i=0; i<7; i++)
                str += ZString(g_fdInfo.objects_insector[i]) + ",";

            str += ZString(pcontext->GetPerformanceCounter(CounterTriangles)) + ",";
            str += ZString(pcontext->GetPerformanceCounter(CounterDrawStrings)) + ",";
            str += ZString(pcontext->GetPerformanceCounter(CounterDrawStringChars)) + "\n";

            g_pzfFrameDump->Write(str);
        }

        if (trekClient.flyingF()) {
            const Vector& myPosition = trekClient.GetShip()->GetPosition();
            strPosition =
                  " pos("
                + ZString((int)myPosition.X()) + ","
                + ZString((int)myPosition.Y()) + ","
                + ZString((int)myPosition.Z()) + ")";
        } else {
            strPosition = " pos: (Dead)";
        }

        /*
        ZString str;

        str += (m_pwrapGeoDebris->GetGeo()          != Geo::GetEmpty())   ? "D" : "d";
        str += (m_pwrapImageStars->GetImage()       != Image::GetEmpty()) ? "S" : "s";
        str += (m_pwrapImagePosters->GetImage()     != Image::GetEmpty()) ? "N" : "n";
        str += (m_pwrapImageScene->GetImage()       != Image::GetEmpty()) ? "3" : "*";
        str += (m_pwrapImageHudGroup->GetImage()    != Image::GetEmpty()) ? "H" : "h";
        str += m_bShowMeteors                                             ? "M" : "m";
        str += m_bShowStations                                            ? "S" : "s";
        str += m_bShowProjectiles                                         ? "P" : "p";
        str += m_bShowAlephs                                              ? "A" : "a";
        str += m_bShowShips                                               ? "F" : "f";
        str += " ";
        str += ThingGeo::GetShowLights()                                  ? "S" : "s";
        str += (m_pwrapImageLensFlare->GetImage()   != Image::GetEmpty()) ? "F" : "f";
        str += ThingGeo::GetShowTrails()                                  ? "T" : "t";
        str += (m_pwrapImageEnvironment->GetImage() != Image::GetEmpty()) ? "E" : "s";
        */

        int nNumPlayingSoundBuffers;
        ZSucceeded(m_pSoundEngine->GetNumPlayingVirtualBuffers(nNumPlayingSoundBuffers));
        char szRemoteAddress[64];
        if (trekClient.m_fm.IsConnected())
          trekClient.m_fm.GetIPAddress(*trekClient.m_fm.GetServerConnection(), szRemoteAddress);
        else
          lstrcpy(szRemoteAddress, "N/A");

        return
              "TC:" + ZString(ThingGeo::GetTrashCount())
            + " CC:" + ZString(ThingGeo::GetCrashCount())
            + " Server: " + ZString(szRemoteAddress)
            + " fov: " + ((m_pcamera != NULL) ? ZString(DegreesFromRadians(m_pcamera->GetFOV())) : ZString())
            + strPosition
            + " lag: " + ZString((long) trekClient.m_serverLag)
            + " ping: " + ZString(Time::Now() - trekClient.m_timeLastPing)
            + " sync: " + ZString(int(100.0f * trekClient.m_sync))
            + " snds: " + ZString(nNumPlayingSoundBuffers);

        //return m_ptrekInput->GetFPSString();
    }

    void StartTraining (int iMissionIndex)
    {
        if (Training::StartMission (iMissionIndex))
        {
            screen(ScreenIDCombat);

            if (m_cm == cmExternalOverride)
                EndOverrideCamera();

            Training::SetupShipAndCamera ();
            m_cameraControl.SetAnimatePosition(false);
            m_cameraControl.SetAnimation(0.0f);

            // set the ship status
            ShipStatus  status;
            status.SetHullID (static_cast<HullID> (trekClient.GetShip ()->GetHullType ()->GetObjectID ()));
            status.SetSectorID (Training::GetStartSectorID ());
            status.SetState (c_ssFlying);
            status.SetDetected (false);
            trekClient.GetPlayerInfo ()->SetShipStatus (status);
        }
    }

    #include "mapcamera.inl"

    virtual void ChangeChatMessage(void)
    {
    }

    /*
    void OnLoadoutChanged(IpartIGC* ppart, LoadoutChange lc)
    {
        if (lc == c_lcHullChange)
        {
            IshipIGC*     pship     = trekClient.GetShip()->GetSourceShip();
            if (pship->GetCluster() != NULL)
            {
                // Change in flight ... update the display mdl
                // NYI assume we'll only get this when being placed in a life pod

                if (m_pconsoleImage)
                    m_pconsoleImage->SetDisplayMDL(pship->GetHullType()->GetPilotHUDName());
            }
        }
        else if (lc == c_lcTurretChange)
        {
            //player switched positions
            IhullTypeIGC*   pht = trekClient.GetShip()->GetSourceShip()->GetBaseHullType();

            const char* pszDisplayMDL;
            Mount   turretID = trekClient.GetShip()->GetTurretID();
            if (turretID == NA)
            {
                pszDisplayMDL = pht->GetObserverHUDName();
            }
            else
            {
                pszDisplayMDL = pht->GetHardpointData(turretID).hudName;
            }
            m_pconsoleImage->SetDisplayMDL(pszDisplayMDL);
        }
    }
    */

    void OnPaint(HDC hdc, const WinRect& rect)
    {
    }

    float   GetDeltaTime (void) const
    {
        return m_fDeltaTime;
    }

    #include "mousehands.inl"

    void EvaluateFrame(Time time)
    {
        static bool bFirstFrame = true;

        if (bFirstFrame)
        {
            m_ptrekInput->SetInputSite(this); //Imago 8/15/09

            // allow the splash screen to draw itself before we do
            // any other initialization
            bFirstFrame = false;
            if (m_screen != ScreenIDCombat)
                return;
        }

        float dtime = m_fDeltaTime = (float)(time - m_timeLastFrame);
        ZAssert(dtime >= 0);

        //
        // Turn on the virtual joystick if the right conditions are met
        //

        UpdateMouseEnabled();

        //
        // Give the current screen a chance to do something on a per frame basis
        //

        PanelAreas::StartFrame();
        UpdateHomeScreen();
        AskAboutOldControls();
        UpdateColors();
        UpdateLiveBase();
        if (m_pscreen) {
            m_pscreen->OnFrame();
        }
        UpdateGameSetup();
        TellUnsavedSetup();
        LocalTest::OnFrame();
        CheckCountdownSound();
        if (m_pmatchCount)
            m_pmatchCount->Show(IsWaitingToPlay() ? trekClient.MyMission()->GetMatchCount() : 0, WantsModernPointers() ? (UiEngine*)m_pUiEngine : NULL);

        // Handle AutoDownload as needed, if we're not downloading, do nothing
        if (trekClient.m_pAutoDownload)
        {
            if(GetWindow()->GetFullscreen())
                trekClient.HandleAutoDownload(50); // give smaller time slice to allow for mouse to update
            else
                trekClient.HandleAutoDownload(500); // since the mouse is hardware in not full screen, the graphics engine doesn't need much CPU
        }


        // receive network messages
        trekClient.m_lastUpdate  = m_timeLastFrame;
        trekClient.m_now         = time;
        if (FAILED(trekClient.ReceiveMessages())) {
			debugf("*!* frame# %d dropped (net)\n",m_frameID);
			return;     //bug out
		}
        UpdateLaunchCover();
        UpdateHangarShown();
        UpdateAutopilotText();
            
            // (CRC) Too much spew: ShouldBe ((!trekClient.m_serverOffsetValidF) || (fabs(Time::Now() - trekClient.m_timeLastPing) < 30.0f));

        // after the messages, as they can put us somewhere else
        UpdateLook();
        UpdateFreeLook(dtime);
        UpdateCommandTurn();
        UpdatePartStyles();

        // Update the world
		DoTrekUpdate(m_timeLastFrame, time, dtime, (m_frameID > 1));

        // Update sounds
        m_pSoundEngine->Update();
        trekClient.UpdateAmbientSounds(DWORD(dtime * 1000));

        // Update the HUD Graphics
        if ((m_cm == cmExternalOverride) && (m_timeOverrideStop < time))
        {
            // Back to a normal camera mode

            EndOverrideCamera();
        }
        if (m_pconsoleImage != NULL && m_bOverlaysChanged)
        {
            UpdateOverlayFlags();
            m_bOverlaysChanged = false;
        }

        // if this is not a training mission, the commands time out
        if (m_timeRejectQueuedCommand < time)
            RejectQueuedCommand(false);

        IclusterIGC*    pcluster = GetSceneCluster();

        if (pcluster && m_screen == ScreenIDCombat)
        {
            assert (m_screen == ScreenIDCombat);
            m_frameID++;

            Rect rectImage = m_pviewport->GetViewRect()->GetValue();

            //
            // Move the camera
            //

            UpdateCamera(dtime);

            //
            // Update the screen positions and thrust values for all of the ships
            // (and, while we are here, see if we can see it)
            //

            const ModelListIGC* models = pcluster->GetPickableModels();
            assert (models);

            double   angleToPixels = double(rectImage.Size().X()) / double(m_cameraControl.GetFOV());

            {
                Point pointCenter = rectImage.Center();
                rectImage.Offset(-pointCenter);

                rectImage.Expand(-c_flBorderSide);
            }
            for (int i=0; i<7; i++)
            {
                g_fdInfo.objects_drawn[i] = 0;
                g_fdInfo.objects_insector[i] = 0;
            }

            const Vector&   positionCamera = m_cameraControl.GetPosition();

            IshipIGC*   pshipParent = trekClient.GetShip()->GetParentShip();
            IshipIGC*   pshipSource = pshipParent ? pshipParent : trekClient.GetShip();

            // store the screen size for later use
            #if 1
            float           fScreenSize = (rectImage.YMax() - rectImage.YMin()) * 0.48f;    //NYI same constant as in radarimage.cpp
            #else
            float           fScreenXSize = rectImage.XMax() - rectImage.XMin(),
                            fScreenYSize = rectImage.YMax() - rectImage.YMin(),
                            fScreenSize = sqrtf ((fScreenXSize * fScreenXSize) + (fScreenYSize * fScreenYSize)) * 0.5f;
            #endif

            ImodelIGC*  pmodelTarget = trekClient.GetShip()->GetCommandTarget(c_cmdCurrent);

            //
            // Update the target geo
            //
            {
                SetTargetGeo(pmodelTarget);
                assert (m_pconsoleImage);
                m_pconsoleImage->GetConsoleData()->SetTarget(pmodelTarget);
            }

            IsideIGC*   psideMe;
            bool        bAnyEnemyShips;
            if (pmodelTarget)
                bAnyEnemyShips = true;
            else
            {
                bAnyEnemyShips = false;
                psideMe = trekClient.GetSide();
            }

            float   zMin;
            float   zMax;

            const Vector*   pcameraPosition;
            const Vector*   pcameraBackward;
            if (CommandCamera(m_cm))
            {
                pcameraPosition = &(m_cameraControl.GetPosition());
                pcameraBackward = &(m_cameraControl.GetOrientation().GetBackward());

                //Set the initial zMin & Max to whatever is needed to contain the command grid
                //the grid is a disk of radius r in the XY plane
                //Phi is the angle between the z-axis and the camera vector
                double  sinPhi = pcameraBackward->z;         //Convenient
                double  cosTheta2 = 1.0 - sinPhi * sinPhi;
                float r = cosTheta2 > 0.0f ? float(c_fCommandGridRadius * sqrt(cosTheta2)) : 0.0f;

                float   d = (*pcameraPosition * *pcameraBackward);
                zMin = d-r;
                zMax = d+r;
            }

            for (ModelLinkIGC*  l = models->first(); (l != NULL); l = l->next())
            {
                ImodelIGC*        pmodel = l->data();

                // check to see if this is a ship
                if (pmodel->GetObjectType () == OT_ship)
                {
                    // it is a ship, let's check to see if it is approaching an aleph
                    IshipIGC* pship; CastTo(pship, pmodel);
                    ImodelIGC*  pmodelAleph = FindTarget (pship, c_ttWarp | c_ttNearest | c_ttAllSides);
                    if (pmodelAleph)
                    {
                        Vector  vecDelta = pmodelAleph->GetPosition() - pship->GetPosition();
                        float   fRange = vecDelta.Length ();
                        float   fRelativeVelocity = pship->GetVelocity () * (vecDelta / fRange);
                        if (fRelativeVelocity > 0.0f)
                            pship->GetThingSite ()->SetTimeUntilAleph (fRange / fRelativeVelocity);
                        else
                            pship->GetThingSite ()->SetTimeUntilAleph (-1.0f);
                    }
                }

                // do all other stuff
                if (((pmodel != trekClient.GetShip()) &&
                     (pmodel != pshipParent)) || pmodel->GetVisibleF())
                {
                    ObjectType        type   = pmodel->GetObjectType();
                    if ((type != OT_ship) || (((IshipIGC*)pmodel)->GetParentShip() == NULL))
                    {
                        ThingSitePrivate* psite; CastTo(psite, pmodel->GetThingSite());

                        unsigned char     renderMask = c_ucRenderAll;

                        //
                        // Update screen positions for ships
                        //
                        {
                            float           fScreenRadius;
                            float           distanceToEdge;

                            Point           pointScreenPosition;
                            unsigned char   ucRadarState;

                            const Vector&   positionModel = pmodel->GetPosition();
                            float           radius = pmodel->GetRadius();

                            if (CommandCamera(m_cm))
                            {
                                float   d = (*pcameraPosition - positionModel) * *pcameraBackward;

                                float   z1 = d - radius;
                                if (z1 < zMin)
                                    zMin = z1;
                                float   z2 = d + radius;
                                if (z2 > zMax)
                                    zMax = z2;
                            }

                            {
                                if (m_pcamera->TransformLocalToImage(positionModel, pointScreenPosition))
                                {
                                    pointScreenPosition = rectImage.TransformNDCToImage(pointScreenPosition);

                                    //
                                    // Blip is in front of ship
                                    //
                                    if (m_bRoundRadar)
                                    {
                                        // lock the blip to a circle inscribed in the view rectangle
                                        float   fDistanceSquared = (pointScreenPosition.X () * pointScreenPosition.X ()) + (pointScreenPosition.Y () * pointScreenPosition.Y ());
                                        if (fDistanceSquared >= (fScreenSize * fScreenSize))
                                        {
                                            ucRadarState = c_ucRadarOffScreen;
                                        }
                                        else
                                        {
                                            ucRadarState = c_ucRadarOnScreenLarge;

                                            //Calculate this here, since we have it in a convenient form
                                            distanceToEdge = fScreenSize - sqrtf(fDistanceSquared);
                                        }
                                    }
                                    else
                                    {
                                        // lock the blip to the screen rectangle
                                        ucRadarState = rectImage.Inside(pointScreenPosition) ? c_ucRadarOnScreenLarge : c_ucRadarOffScreen;
                                    }
                                }
                                else
                                    ucRadarState = c_ucRadarOffScreen;
                            }

                            if (ucRadarState == c_ucRadarOffScreen)
                            {
                                fScreenRadius = CmdViewMaxIconScreenSize;
                                distanceToEdge = 0.0f;

                                // Direction from eye to object

                                Vector vecDirection = m_pcamera->TransformLocalToEye(positionModel);
                                if (m_bRoundRadar)
                                {
                                    //No gutter for now ... icons are pinned to the circle
                                    float fLength = sqrtf(vecDirection.X() * vecDirection.X() +
                                                          vecDirection.Y() * vecDirection.Y());

                                    float   f = fScreenSize / fLength;
                                    pointScreenPosition.SetX(vecDirection.X() * f);
                                    pointScreenPosition.SetY(vecDirection.Y() * f);
                                }
                                else
                                {
                                    //
                                    // Get the components
                                    //

                                    float x = vecDirection.X();
                                    float y = vecDirection.Y();

                                    if (x == 0.0f)
                                    {
                                        y = (y <= 0.0f) ? rectImage.YMin() : rectImage.YMax();
                                    }
                                    else if (y == 0.0f)
                                    {
                                        x = (x <= 0.0f) ? rectImage.XMin() : rectImage.XMax();
                                    }
                                    else
                                    {
                                        float   tX = ((x > 0.0f) ? rectImage.XMax() : rectImage.XMin()) / x;
                                        float   tY = ((y > 0.0f) ? rectImage.YMax() : rectImage.YMin()) / y;
                                        float   tMin = (tX < tY) ? tX : tY;

                                        x *= tMin;
                                        y *= tMin;
                                    }

                                    //No gutter for now ... icons are pinned to the edge of the screen
                                    pointScreenPosition.SetX(x);
                                    pointScreenPosition.SetY(y);
                                }
                            }
                            else
                            {
                                double  sinAlpha = radius / (positionModel - positionCamera).Length();
                                fScreenRadius = (sinAlpha < 1.0)
                                                ? float(angleToPixels * asin(sinAlpha))      //hack ... 480/(50*pi/180) * 2asin(r/d)
                                                : 640.0f;
                                if (fScreenRadius < CmdViewMaxIconScreenSize)
                                {
                                    if ((fScreenRadius < AnyViewMinRenderScreenSize) ||
                                         CommandCamera(m_cm))
                                    {
                                        ucRadarState = c_ucRadarOnScreenSmall;
                                        renderMask = c_ucRenderTrail;
                                    }

                                    fScreenRadius = CmdViewMaxIconScreenSize;
                                }

                                //distanceToEdge is calculated above for round radars
                                if (!m_bRoundRadar)
                                {
                                    distanceToEdge = (pointScreenPosition.X() >= 0.0f)
                                                     ? (rectImage.XMax() - pointScreenPosition.X())
                                                     : (pointScreenPosition.X() - rectImage.XMin());
                                    {
                                        float   d = (pointScreenPosition.Y() >= 0.0f)
                                                    ? (rectImage.YMax() - pointScreenPosition.Y())
                                                    : (pointScreenPosition.Y() - rectImage.YMin());
                                        if (d < distanceToEdge)
                                            distanceToEdge = d;
                                    }
                                }
                                assert (distanceToEdge >= 0.0f);
                            }
                            g_fdInfo.objects_insector[type]++;

                            psite->UpdateScreenPosition(
                                pointScreenPosition,
                                fScreenRadius,
                                distanceToEdge,
                                ucRadarState
                            );
                        }

                        bool    visibleF = pshipSource->CanSee(pmodel);
                        bool    bSetVisible;
                        if (type == OT_ship)
                        {
                            IshipIGC* pship; CastTo(pship, pmodel);

                            int         stateM = pship->GetStateM();
                            if (stateM & miningMaskIGC)
                            {
                                ImodelIGC*  pmodel = pship->GetCommandTarget(c_cmdAccepted);
                                if (pmodel && (pmodel->GetObjectType() == OT_asteroid))
                                {
                                    float   minedOre = dtime * pship->GetSide()->GetGlobalAttributeSet().GetAttribute(c_gaMiningRate);

                                    ((IasteroidIGC*)pmodel)->MineOre(minedOre);
                                }
                            }

                            if (!bAnyEnemyShips)
                            {
                                //We haven't spotted any enemy ships yet ... see if this is one.
                                bAnyEnemyShips = ( (pship->GetSide() != psideMe) && !psideMe->AlliedSides(psideMe,pship->GetSide()) ); //#ALLY -imago 7/3/09
                            }

                            bSetVisible = (pmodel != trekClient.GetShip()) && (pmodel != pshipParent);

                            TRef<ThingGeo> pthing = psite->GetThingGeo();

                            if (visibleF && pthing)
                            {
                                IafterburnerIGC*    afterburner = (IafterburnerIGC*)(pship->GetMountedPart(ET_Afterburner, 0));

                                if (afterburner)
                                    pthing->SetAfterburnerThrust(pship->GetOrientation().GetBackward(),
                                                                 afterburner->GetPower());
                                else
                                    pthing->SetAfterburnerThrust(Vector::GetZero(),
                                                                 0.0f);

                                pthing->SetThrust(0.5f * (pship->GetControls().jsValues[3] + 1));

								// mdvalley: Uneyed miners no bolties.
								if ((stateM & miningMaskIGC) && trekClient.GetShip()->CanSee(pship))
                                    psite->ActivateBolt();
                                else
                                    psite->DeactivateBolt();
                            }
                            else
                                pthing->SetAfterburnerThrust(Vector::GetZero(), 0.0f);
                        }
                        else
                            bSetVisible = true;

                        //Is the model visible?
                        if (bSetVisible)
                        {
                            switch (type)
                            {
                                case OT_asteroid:
                                    visibleF &=  m_bShowMeteors;
                                break;

                                case OT_station:
                                    visibleF &= m_bShowStations;
                                break;

                                case OT_projectile:
                                    visibleF &= m_bShowProjectiles;
                                break;

                                case OT_warp:
                                    visibleF &= m_bShowAlephs;
                                break;

                                case OT_ship:
                                    visibleF &= m_bShowShips;
                            }

                            pmodel->SetVisibleF(visibleF);
                        }
                        pmodel->SetRender(renderMask);
                    }
                }
                else
                {
                    //Player's ship in a first person view
                    IshipIGC* pship; CastTo(pship, pmodel);
                    ThingSitePrivate* psite; CastTo(psite, pmodel->GetThingSite());
                    TRef<ThingGeo> pthing = psite->GetThingGeo();

                    if (pthing)
                    {
                        IafterburnerIGC*    afterburner = (IafterburnerIGC*)(pship->GetMountedPart(ET_Afterburner, 0));

                        if (afterburner)
                            pthing->SetAfterburnerThrust(pship->GetOrientation().GetBackward(),
                                                         afterburner->GetPower());
                        else
                            pthing->SetAfterburnerThrust(Vector::GetZero(),
                                                         0.0f);
                    }
                }
            }

            if (CommandCamera(m_cm))
                m_cameraControl.SetZClip(zMin < 5.0f ? 5.0f : zMin,
                                         zMax);
            else
                m_cameraControl.SetZClip(5.0f, 10000.0f);

            if ((pmodelTarget == NULL) && bAnyEnemyShips && m_cm != cmExternalLiveBase && m_cm != cmExternalLiveWindow
                && !IsSceneAway())
            {
                //We have no target and there are enemy ships ... select an appropriate ship
                const Vector&   position = pshipSource->GetPosition();

                ImodelIGC*  m = FindTarget(pshipSource,
                                           (c_ttShip | c_ttEnemy | c_ttNearest),
                                           NULL,
                                           pcluster,
                                           &position, NULL, c_habmRescue);

                if (m == NULL)
                {
                    m = FindTarget(pshipSource,
                                   (c_ttShip | c_ttEnemy | c_ttNearest),
                                   NULL,
                                   pcluster,
                                   &position, NULL, c_habmMiner | c_habmBuilder);

                    if (m == NULL)
                        m = FindTarget(pshipSource,
                                       (c_ttShip | c_ttEnemy | c_ttNearest),
                                       NULL,
                                       pcluster,
                                       &position);
                }

                if (m)
                    SetTarget(m, c_cidDefault);
            }

            m_pnumberFlash->SetValue(GetFlash(time) ? 1.0f : 0.0f);
        }
        UpdateSecondView(time);

        if (m_pconsoleImage)
            m_pconsoleImage->Update(time);

        m_timeLastFrame = time;

        //
        // Center the hangar bitmap if we are in the hangar
        //

        UpdateBackdropCentering();

        //
        // Update the countdown timer
        //

        UpdateGameStateContainer();
        if (m_pgsc)
        {
            const MissionParams*    pmp = trekClient.m_pCoreIGC->GetMissionParams();
            float                   dt = time - pmp->timeStart;

            if (pmp->IsCountdownGame())
            {
                //Countdown timer
                m_pgsc->SetTimeRemaining(int(pmp->GetCountDownTime() - dt));
            }
            else
            {
                //Countup timer
                m_pgsc->SetTimeElapsed(int(dt));
            }
        }
    }

    void OnEnterMission (void)
    {
        if (!(Training::IsTraining () || (Training::GetTrainingMissionID () == Training::c_TM_7_Live)))
        {
            Training::StartMission (0);
            trekClient.SendLootSetting(m_pContributeLoot->GetValue());

            // Everyone starts in the hangar, and nobody is launched without pressing Launch: not from the home screen, not in
            // a waiting room and not in the match after it.
            const bool bRestarted = screen() == ScreenIDGameStarting;
            const DWORD dwCookie = trekClient.MyMission()->GetCookie();
            if (!m_bHangarFirstLogged || dwCookie != m_dwCookieHangarFirst)
            {
                m_bHangarFirstLogged = true;
                m_dwCookieHangarFirst = dwCookie;
                debugf("Hangar first: on\n");
            }
            if (trekClient.IsWaitingRoomNext() && trekClient.MyMission()->IsWaitingRoom())
                debugf("Next waiting room: we are in it, on side %d of \"%s\"\n", trekClient.GetSideID(), trekClient.MyMission()->Name());
            trekClient.ForgetWaitingRoomNext();

            // After a waiting room everyone counted down together, so they all go into the hangar as soon as it is ready. Their
            // briefing is behind a button there. With c_bBriefingFirst they would read it first, and it would close into the hangar.
            const bool bBriefing = c_bBriefingFirst && bRestarted && trekClient.HasLeftWaitingRoom() && trekClient.GetSideID() >= 0
                && !trekClient.GetBriefingText().IsEmpty();

            // opening the flying screen lets go of these
            TRef<Image>              pimageStarting = m_pimageScreen;
            TRef<GameStartingScreen> pscreenStarting = m_pscreenGameStarting;
            TRef<MatrixTransform2>   ptransformStarting = m_pMatrixTransformScreen;
            m_pscreenGameStarting = NULL;
            DropLaunchCover();

            SetCluster(trekClient.GetShip()->GetCluster());
            screen(ScreenIDCombat);

            IstationIGC*    pstation = trekClient.GetShip()->GetStation();
            if (pstation)
                trekClient.ReplaceLoadout(pstation); // the last used ship, or a default one

            // The flying screen starts in base. Keep "Match starting" over it until the hangar is ready.
            // It isn't the current screen any more, so the base keeps its own (m_pscreen).
            if (bRestarted && pimageStarting && pscreenStarting)
            {
                m_pimageLaunchCover = bBriefing ? (Image*)new GroupImage(new BriefingClickImage(this), pimageStarting) : (Image*)pimageStarting;
                m_pscreenLaunchCover = pscreenStarting;
                m_pMatrixTransformCover = ptransformStarting;
                m_pwrapImageTop->SetImage(m_pimageLaunchCover);
                m_timeCoverEnds = Time::Now() + 3.0f; // in case the hangar never gets ready
                if (bBriefing)
                    OpenBriefing();
                else if (!c_bBriefingFirst && trekClient.HasLeftWaitingRoom())
                {
                    DropLockdownMessage();
                    WaitForHangar();
                }
            }
        }
    }

    TRef<GameStartingScreen> m_pscreenGameStarting;     // the one made last
    TRef<Image>              m_pimageLaunchCover;
    TRef<GameStartingScreen> m_pscreenLaunchCover;
    TRef<MatrixTransform2>   m_pMatrixTransformCover;
    Time                     m_timeCoverEnds;
    bool                     m_bHangarFirstLogged = false;
    DWORD                    m_dwCookieHangarFirst = 0;     // the game that was logged for

    //////////////////////////////////////////////////////////////////////////////
    //
    // The briefing. A button in the hangar opens it (ShowBriefing), and it closes at a key or a click. With c_bBriefingFirst it is
    // over "Match starting" for everyone who was in the waiting room when its match started, and also closes by itself, and then
    // the hangar shows. Each player skips only their own.
    //
    //////////////////////////////////////////////////////////////////////////////

    // Over the whole cover, so a click anywhere counts and none reaches the map in the briefing.
    class BriefingClickImage : public Image
    {
    private:
        TrekWindowImpl* m_pwindow;

    public:
        BriefingClickImage(TrekWindowImpl* pwindow) :
            m_pwindow(pwindow)
        {
        }

        MouseResult HitTest(IInputProvider* pprovider, const Point& point, bool bCaptured)
        {
            return m_pwindow->IsBriefingOpen() || m_pwindow->IsSkipButtonHeld() ? MouseResultHit() : MouseResult();
        }

        MouseResult Button(IInputProvider* pprovider, const Point& point, int button, bool bCaptured, bool bInside, bool bDown)
        {
            if (bDown && button < 8) // not the wheel
                m_pwindow->SkipBriefingWithButton(button);
            else if (!bDown)
                m_pwindow->OnSkipButtonUp(button);
            return MouseResult();
        }

        ZString GetFunctionName() { return "BriefingClickImage"; }
    };

    static constexpr bool  c_bBriefingFirst = !c_bMatchCountdown; // it opens by itself when the match starts
    static constexpr float c_secondsBriefing = 15.0f;       // as long as the classic countdown was
    static constexpr float c_secondsBriefingClassic = 60.0f; // from the classic hangar, as that page always shows how long is left
    static constexpr float c_secondsBriefingKept = 1.0f;    // before it can be skipped, as everyone was flying and firing until now
    static constexpr float c_secondsBriefingKeptInHangar = 0.5f; // the second click of a double click on the button

    TRef<IPopup>     m_pbriefing;
    bool             m_bBriefingInHangar = false; // the button there opened it
    Time             m_timeBriefingOpened;
    std::bitset<256> m_keysHeld;    // since before it could be skipped. They repeat, which isn't a new key
    int              m_vkSkippedWith = 0; // until it is let go, as its repeats aren't for the game either
    int              m_buttonSkippedWith = -1; // until it is let go, as the maps in the hangar act on that
    Time             m_timeSkippedWithButton;
    bool             m_bWaitsForHangar = false; // the match started or the briefing has closed, and the hangar isn't showing yet

    #include "launchcover.inl"

    void PlayFFEffect(ForceEffectID effectID, LONG lDirection = 0)
    {
        if (m_bEnableFeedback) {
            m_ptrekInput->PlayFFEffect(effectID, lDirection);
        }
    }

    void DoTrekUpdate(Time  lastUpdate,
                      Time  now,
                      float dt,
                      bool  activeControlsF)
	{
		// BT - STEAM
		SteamAPI_RunCallbacks();
#ifdef STEAM_APP_ID
		m_availableSteamClans.Update();
#endif

		//Spunky #76 - only update throttle if enough time elapsed
		static const float delay[] = {0.066f, 0.033f, 0.022f, 0.016f, 0.0f}; //#282
		static float TimeSinceThrottleUpdate;
		static bool bUpdateThrottle = true;

		// - Imago: Only set AFK from inactivity when logged on
		if (trekClient.m_fLoggedOn) {
			Time timeLastMouseMove;
			timeLastMouseMove = GetMouseActivity();
			if (g_bActivity || timeLastMouseMove.clock() >= m_timeLastActivity.clock()) {
				m_timeLastActivity = now;
				g_bActivity = false;
				if (!g_bAFKToggled && trekClient.GetPlayerInfo() && !trekClient.GetPlayerInfo ()->IsReady()) {
					trekClient.GetPlayerInfo ()->SetReady(true);
					trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
					BEGIN_PFM_CREATE(trekClient.m_fm, pfmReady, CS, PLAYER_READY)
					END_PFM_CREATE
					pfmReady->fReady = true;
					pfmReady->shipID = trekClient.GetShipID();
					//trekClient.SendChat(trekClient.GetShip(), CHAT_EVERYONE, NA, NA, "I'm back from being AFK!");
				}
			} else {
				int inactive_threshold; // mmf added this so those in NOAT go afk quicker
				if (trekClient.GetSideID() == SIDE_TEAMLOBBY) inactive_threshold = 90000;
				else inactive_threshold = 180000;
				if (now.clock() - m_timeLastActivity.clock() > inactive_threshold) {
					if (!g_bAFKToggled && trekClient.GetPlayerInfo() && trekClient.GetPlayerInfo ()->IsReady()) {
						trekClient.GetPlayerInfo ()->SetReady(false);
						trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
						BEGIN_PFM_CREATE(trekClient.m_fm, pfmReady, CS, PLAYER_READY)
						END_PFM_CREATE
						pfmReady->fReady = false;
						pfmReady->shipID = trekClient.GetShipID();
						//trekClient.SendChat(trekClient.GetShip(), CHAT_EVERYONE, NA, NA, "I've been AFK for 3 minutes!");
					}
				}
			}
		}

        if (trekClient.GetCluster() && GetWindow()->screen() == ScreenIDCombat)
		{
            //For now, leave joystick specific code here.
            //Only process joystick if we have focus
            if (GetFocus())
            {
                bool bAllowKeyboardMovement = !m_pconsoleImage->IsComposing() && GetPopupContainer()->IsEmpty() && !IsGameSetupOpen();
                bool bNoCameraControl = NoCameraControl(m_cm);

                if (trekClient.flyingF())
                {
                    //
                    // Handle any joystick button commands
                    //

                    if (!IsGameSetupOpen())
                        m_ptrekInput->GetButtonTrekKeys(this);

                    //Process joystick input for the player
                    //Carry over persistent bits
                    int buttonsM = trekClient.GetShip()->GetStateM() & (coastButtonIGC | cloakActiveIGC);

                    //Controls default to what the ship has now
                    JoystickResults js;
                    js.controls.jsValues[c_axisYaw] = js.controls.jsValues[c_axisPitch] = js.controls.jsValues[c_axisRoll] = 0.0f;
                    js.controls.jsValues[c_axisThrottle] = trekClient.GetShip()->GetControls().jsValues[c_axisThrottle];

                    bool fAutoPilot = trekClient.autoPilot();
                    if (!GetUI() && activeControlsF)
                    {
                        //Spunky #76 #282
						if (!bUpdateThrottle)
							if ((TimeSinceThrottleUpdate += dt) > delay[m_iWheelDelay])
							{
								bUpdateThrottle = true;
								TimeSinceThrottleUpdate = 0;
							}

						bool    bControlsInUse = SenseJoystick(&js, bNoCameraControl || m_lookControls.IsSharing(), bAllowKeyboardMovement, bUpdateThrottle);
                        int     oldButtonsM = buttonsM;

                        if (m_bFreeLook)
                        {
                            // the ship holds its course, and so does the autopilot
                            js.controls.jsValues[c_axisYaw] = js.controls.jsValues[c_axisPitch] = js.controls.jsValues[c_axisRoll] = 0.0f;
                            if (fAutoPilot)
                                trekClient.bInitTrekJoyStick = true;
                        }

                        if (!CommandCamera(m_cm) || m_lookControls.IsSharing()) {
                            if (IsShipKeyDown(TK_ThrustLeft, LookKey::Slide, bAllowKeyboardMovement))
                                buttonsM |= leftButtonIGC;
                            if (IsShipKeyDown(TK_ThrustRight, LookKey::Slide, bAllowKeyboardMovement))
                                buttonsM |= rightButtonIGC;
                            if (IsShipKeyDown(TK_ThrustUp, LookKey::Slide, bAllowKeyboardMovement))
                                buttonsM |= upButtonIGC;
                            if (IsShipKeyDown(TK_ThrustDown, LookKey::Slide, bAllowKeyboardMovement))
                                buttonsM |= downButtonIGC;
                        }
                        if (m_ptrekInput->IsTrekKeyDown(TK_ThrustForward, bAllowKeyboardMovement))
                            buttonsM |= forwardButtonIGC;
                        if (m_ptrekInput->IsTrekKeyDown(TK_ThrustBackward, bAllowKeyboardMovement && !DoesMapTakeBackKey()))
                            buttonsM |= backwardButtonIGC;
                        if (m_ptrekInput->IsTrekKeyDown(TK_FireBooster, bAllowKeyboardMovement))
                            buttonsM |= afterburnerButtonIGC;

                        if (fAutoPilot)
                        {
                            if (oldButtonsM != buttonsM)
                                bControlsInUse = true;
                            else
                            {
                                bControlsInUse = bControlsInUse ||
                                                 js.button1 || js.button2 || js.button3 || js.button4 || js.button5 || js.button6;
                            }

                            if (trekClient.bInitTrekJoyStick)
                            {
                                trekClient.trekJoyStick[0] = js.controls.jsValues[0];
                                trekClient.trekJoyStick[1] = js.controls.jsValues[1];
                                trekClient.trekJoyStick[2] = js.controls.jsValues[2];
                                trekClient.bInitTrekJoyStick = false;
                            }
                            else
                            {
                                const float c_fAutopilotDisengage = g_fJoystickDeadZone * 2.0f;
                                bControlsInUse = bControlsInUse ||
                                                 (js.controls.jsValues[c_axisYaw] - trekClient.trekJoyStick[c_axisYaw] < -c_fAutopilotDisengage) ||
                                                 (js.controls.jsValues[c_axisYaw] - trekClient.trekJoyStick[c_axisYaw] >  c_fAutopilotDisengage) ||
                                                 (js.controls.jsValues[c_axisPitch] - trekClient.trekJoyStick[c_axisPitch] < -c_fAutopilotDisengage) ||
                                                 (js.controls.jsValues[c_axisPitch] - trekClient.trekJoyStick[c_axisPitch] >  c_fAutopilotDisengage) ||
                                                 (js.controls.jsValues[c_axisRoll] - trekClient.trekJoyStick[c_axisRoll] < -c_fAutopilotDisengage) ||
                                                 (js.controls.jsValues[c_axisRoll] - trekClient.trekJoyStick[c_axisRoll] >  c_fAutopilotDisengage);
                            }

                            if (bControlsInUse)
                            {
                                /*
                                if (now >= m_timeAutopilotWarning)
                                {
                                    m_timeAutopilotWarning = now + 5.0f;
                                    trekClient.PostText(true, "Hit P to disengage the autopilot");
                                }
                                */

                                trekClient.SetAutoPilot(false);
                                SwitchToJoyThrottle();
                                fAutoPilot = false;
                                trekClient.PlaySoundEffect(salAutopilotDisengageSound);
								g_bActivity = true; // Imago: Joystick movment while Autopiloting = active!
                            }
                        } else //Imago: Joystick movment while not Autopiloting = active!
                        {
							if (oldButtonsM != buttonsM)
								bControlsInUse = true;
							else
							{
								bControlsInUse = bControlsInUse ||
												 js.button1 || js.button2 || js.button3 || js.button4 || js.button5 || js.button6;
							}
							bControlsInUse = bControlsInUse ||
								(js.controls.jsValues[c_axisYaw] - trekClient.trekJoyStick[c_axisYaw] < -g_fJoystickDeadZone) ||
								(js.controls.jsValues[c_axisYaw] - trekClient.trekJoyStick[c_axisYaw] >  g_fJoystickDeadZone) ||
								(js.controls.jsValues[c_axisPitch] - trekClient.trekJoyStick[c_axisPitch] < -g_fJoystickDeadZone) ||
								(js.controls.jsValues[c_axisPitch] - trekClient.trekJoyStick[c_axisPitch] >  g_fJoystickDeadZone) ||
								(js.controls.jsValues[c_axisRoll] - trekClient.trekJoyStick[c_axisRoll] < -g_fJoystickDeadZone) ||
								(js.controls.jsValues[c_axisRoll] - trekClient.trekJoyStick[c_axisRoll] >  g_fJoystickDeadZone);

							if (bControlsInUse) g_bActivity = true;
						}
                    }
                    else
                    {
                        js.controls.Reset();
                        js.hat = 0;
                        js.button1 = js.button2 = js.button3 = js.button4 = js.button5 = js.button6 = 0x00;
                    }

                    IshipIGC*   pshipParent = trekClient.GetShip()->GetParentShip();
                    if (fAutoPilot && (pshipParent == NULL))
                    {
                        js.controls = trekClient.GetShip()->GetControls();
                        // use the controls decided by autoPilot.Update()
                        buttonsM = trekClient.GetShip()->GetStateM();

                        // we want to poll the joystick, and ignore everything but the hat.
                    }
                    else // autoPilot doesn't need these
                    {
                        // Pay attention to the joystick buttons.
                        buttonsM |= (trekClient.m_selectedWeapon << selectedWeaponShiftIGC);
                        if (js.button1 & buttonDown)
                            buttonsM |= trekClient.fGroupFire
                                        ? allWeaponsIGC
                                        : oneWeaponIGC;

                        if (js.button2 & buttonDown)
                            buttonsM |= missileFireIGC;

                        if (js.button3 & buttonDown)
                            buttonsM |= afterburnerButtonIGC;
                    }

                    if (m_ptrekInput->IsTrekKeyDown(TK_DropMine, bAllowKeyboardMovement))
                        buttonsM |= mineFireIGC;
                    else
                        buttonsM &= ~mineFireIGC;

                    if (m_ptrekInput->IsTrekKeyDown(TK_DropChaff, bAllowKeyboardMovement))
                        buttonsM |= chaffFireIGC;
                    else
                        buttonsM &= ~chaffFireIGC;

                    // training mission hook
                    Training::ApproveControls (js.controls);
                    buttonsM = Training::ApproveActions (buttonsM);
                    // end training mission hook

                    if (InternalCamera(m_cm))
					{
                        if (trekClient.GetShip()->GetTurretID() != NA)
                        {
                            float   fov = (s_fMinFOV + 0.5f * (s_fMaxFOV - s_fMinFOV)) +
                                          (0.5f * (s_fMaxFOV - s_fMinFOV)) * js.controls.jsValues[c_axisThrottle];
                            m_cameraControl.SetFOV(fov);
                        }
                        else
						{
                            float   fov = m_cameraControl.GetFOV();
                            if (IsShipKeyDown(TK_ZoomIn, LookKey::Zoom, true))
                            {
                                fov -= dt;
                                if (fov < s_fMinFOV)
                                    fov = s_fMinFOV;

                                m_cameraControl.SetFOV(fov);
                            }
                            else if (IsShipKeyDown(TK_ZoomOut, LookKey::Zoom, true))
                            {
                                fov += dt;
                                if (fov > s_fMaxFOV)
                                    fov = s_fMaxFOV;

                                m_cameraControl.SetFOV(fov);
                            }

							// BT 3/13/2016 - Wasp's slew rate fix. 
							if (trekClient.GetShip()->GetBaseHullType() != NULL)
							{
								//What is the maximum desired rate of turn for this field of view?
								//Use the same calculation as for turrets.
								//Keep in sync with wintrek.cpp's FOV by throttle
								static const float  c_minRate = RadiansFromDegrees(7.5f);
								static const float  c_maxRate = RadiansFromDegrees(75.0f);
								float   maxSlewRate = c_minRate +
									(c_maxRate - c_minRate) * fov / s_fMaxFOV;

								const IhullTypeIGC* pht = trekClient.GetShip()->GetHullType();
								{
									float               pitch = pht->GetMaxTurnRate(c_axisPitch);

									if (pitch > maxSlewRate)
										js.controls.jsValues[c_axisPitch] *= maxSlewRate / pitch;
								}
								{
									float               yaw = pht->GetMaxTurnRate(c_axisYaw);

									if (yaw > maxSlewRate)
										js.controls.jsValues[c_axisYaw] *= maxSlewRate / yaw;
								}
							}
                        }
                    }


                    trekClient.GetShip()->SetControls(js.controls);
                    trekClient.GetShip()->SetStateBits(buttonsMaskIGC | weaponsMaskIGC | selectedWeaponMaskIGC |
                                                       missileFireIGC | mineFireIGC | chaffFireIGC, buttonsM);

					if (IsLookTurned())
						m_cameraControl.SetHeadLook(m_yawLook, m_pitchLook); // a change of view faces ahead
					else if (InternalCamera(m_cm) || (m_cm == cmExternalChase)) { 
						if (!m_ptrekInput->IsTrekKeyDown(TK_ViewRearLeft,bAllowKeyboardMovement) //TheRock 31-7-2009 Allow keyboard users to look around
							&& !m_ptrekInput->IsTrekKeyDown(TK_ViewRearRight,bAllowKeyboardMovement) 
							&& !m_ptrekInput->IsTrekKeyDown(TK_ViewFrontLeft,bAllowKeyboardMovement)
							&& !m_ptrekInput->IsTrekKeyDown(TK_ViewFrontRight,bAllowKeyboardMovement)
							&& !m_ptrekInput->IsTrekKeyDown(TK_ViewRear,bAllowKeyboardMovement)
							&& !m_ptrekInput->IsTrekKeyDown(TK_ViewLeft,bAllowKeyboardMovement)
							&& !m_ptrekInput->IsTrekKeyDown(TK_ViewRight,bAllowKeyboardMovement))

							m_cameraControl.SetHeadOrientation(js.hat);
					}
                    else
                        m_cameraControl.SetHeadOrientation(0.0f);


                    m_pplayerThrottle->SetValue(pshipParent
                                                ? 0.0f
                                                : ((buttonsM & (leftButtonIGC | rightButtonIGC | upButtonIGC | downButtonIGC |
                                                                forwardButtonIGC | backwardButtonIGC | afterburnerButtonIGC))
                                                   ? 1.0f
                                                   : (js.controls.jsValues[c_axisThrottle] * 0.5f + 0.5f)));
                }

                if ((CommandCamera(m_cm) || m_bMapInWindow) && m_bEnableDisplacementCommandView && CanUseMapInput(m_bTurningCommand, m_viewmode == vmCommand || m_bMapInWindow, true) && !m_mapPull.Pulls() && !m_pconsoleImage->DrawSelectionBox())
                {
                    float delta = dt * (m_bFreeCamera ? s_fFreeCameraSpeed : m_distanceCommandCamera);

                    float   dRight = 0.0f;
                    float   dUp = 0.0f;

                    Point point;
                    bool  bInside;
                    Rect  rectImage = GetMapRect();

                    if (GetEngine()->IsFullscreen()) {
                        point = GetMousePosition();
                        point.SetY(GetScreenRectValue()->GetValue().YMax() - 1 - point.Y());
                        bInside = rectImage.Inside(point);
                        point = point - rectImage.Min();
                    } else {
                        WinPoint   xy;
                        bInside = false;
                        if (GetCursorPos(&xy)) {
                            point   = Point::Cast(ScreenToClient(xy));
                            bInside = rectImage.Inside(point);
                            point   = point - rectImage.Min();
                        }
                    }

                    // not while the player works in another window: the pointer that we know then rests where it left
                    if (!m_bTurningCommand && bInside && GetActive() && CanMapHaveMouse(m_lookControls)) {
                        static const float gutter = 8.0f;
                        static const float maxGutter = 12.0f;

                        if (point.X() < gutter) {
                            dRight = delta * (point.X() - gutter) / maxGutter;
                        } else {
                            float x = rectImage.XSize() - point.X();
                            if (x < gutter) {
                                dRight = delta * (gutter - x) / maxGutter;
                            }
                        }

                        if (point.Y() < gutter) {
                            dUp = delta * (point.Y() - gutter) / maxGutter;
                        } else {
                            float y = rectImage.YSize() - point.Y();
                            if (y < gutter) {
                                dUp = delta * (gutter - y) / maxGutter;
                            }
                        }
                    }

                    // Cheat ... horizontal is always parallel to the plane

                    if (IsMapKeyDown(TK_YawLeft, LookKey::Turn, bAllowKeyboardMovement))
                    {
                        dRight -= delta;
                    }
                    else if (IsMapKeyDown(TK_YawRight, LookKey::Turn, bAllowKeyboardMovement))
                    {
                        dRight += delta;
                    }

                    if (IsMapKeyDown(TK_PitchUp, LookKey::Turn, bAllowKeyboardMovement))
                    {
                        dUp -= delta;
                    }
                    else if (IsMapKeyDown(TK_PitchDown, LookKey::Turn, bAllowKeyboardMovement))
                    {
                        dUp += delta;
                    }

                    if (IsMapKeyDown(TK_ZoomOut, LookKey::Zoom, bAllowKeyboardMovement))
                    {
                        ZoomCommandView(delta * 2.0f);
                    }
                    else if (IsMapKeyDown(TK_ZoomIn, LookKey::Zoom, bAllowKeyboardMovement))
                    {
                        ZoomCommandView(delta * -2.0f);
                    }

                    if (IsMapKeyDown(TK_RollRight, LookKey::Turn, bAllowKeyboardMovement))
                    {
                        m_rollCommandCamera += dt;

                        if (m_rollCommandCamera >= 2.0f * pi)
                            m_rollCommandCamera -= 2.0f * pi;

                        OnViewMoved(false);
                        OrientCommandView();
                    }
                    else if (IsMapKeyDown(TK_RollLeft, LookKey::Turn, bAllowKeyboardMovement))
                    {
                        m_rollCommandCamera -= dt;

                        if (m_rollCommandCamera < 0.0f)
                            m_rollCommandCamera += 2.0f * pi;

                        OnViewMoved(false);
                        OrientCommandView();
                    }

                    if (IsMapKeyDown(TK_ThrustRight, LookKey::Slide, bAllowKeyboardMovement))
                        dRight += delta / 2;
                    if (IsMapKeyDown(TK_ThrustLeft, LookKey::Slide, bAllowKeyboardMovement))
                        dRight -= delta / 2;
                    if (IsMapKeyDown(TK_ThrustUp, LookKey::Slide, bAllowKeyboardMovement))
                        dUp -= delta / 2; // Something is off here - should be called dDown. This is what happens if you don't just stick with top/left as 0/0 as it's meant to be done. Also costs performance above.
                    if (IsMapKeyDown(TK_ThrustDown, LookKey::Slide, bAllowKeyboardMovement) || IsMapBackKeyDown(bAllowKeyboardMovement))
                        dUp += delta / 2;

                    if (dRight || dUp)
                        OnViewMoved(true); // it goes where the player moves it now

                    const Orientation orientationMap = m_bMapInWindow ? GetCommandOrientation() : m_cameraControl.GetOrientation();
                    if (dRight)
                    {
                        Vector  v = orientationMap.GetRight() * dRight;
                        m_displacementCommandView += v;
                        m_positionCommandView += v;
                    }

                    if (dUp)
                    {
                        Vector  up = orientationMap.GetUp();
                        up.z = 0.0f;

                        float   l = (float)sqrt(up.x * up.x + up.y * up.y);
                        if (l < 0.01f)
                        {
                            // it looks along the plane, so up in the window is up, and what it looks at is ahead
                            up = orientationMap.GetBackward() * -1.0f;
                            up.z = 0.0f;
                            l = std::max(0.01f, (float)sqrt(up.x * up.x + up.y * up.y));
                        }


                        Vector  v = up * (dUp / l);
                        m_displacementCommandView -= v;
                        m_positionCommandView -= v;
                    }
                }
                else if (!bNoCameraControl)
                {
                    if (m_ptrekInput->IsTrekKeyDown(TK_PitchUp, bAllowKeyboardMovement))
                        m_orientationExternalCamera.Pitch(dt);
                    else  if (m_ptrekInput->IsTrekKeyDown(TK_PitchDown, bAllowKeyboardMovement))
                        m_orientationExternalCamera.Pitch(-dt);

                    if (m_ptrekInput->IsTrekKeyDown(TK_YawLeft, bAllowKeyboardMovement))
                        m_orientationExternalCamera.Yaw(dt);
                    else  if (m_ptrekInput->IsTrekKeyDown(TK_YawRight, bAllowKeyboardMovement))
                        m_orientationExternalCamera.Yaw(-dt);

                    if (m_ptrekInput->IsTrekKeyDown(TK_RollLeft, bAllowKeyboardMovement))
                        m_orientationExternalCamera.Roll(dt);
                    else  if (m_ptrekInput->IsTrekKeyDown(TK_RollRight, bAllowKeyboardMovement))
                        m_orientationExternalCamera.Roll(-dt);

                    if (m_ptrekInput->IsTrekKeyDown(TK_ZoomOut, bAllowKeyboardMovement))
                    {
                        m_distanceExternalCamera += dt * m_distanceExternalCamera;
                        if (m_distanceExternalCamera > s_fExternalViewDistanceMax)
                            m_distanceExternalCamera = s_fExternalViewDistanceMax;
                    }
                    else if (m_ptrekInput->IsTrekKeyDown(TK_ZoomIn, bAllowKeyboardMovement))
                    {
                        m_distanceExternalCamera -= dt * m_distanceExternalCamera;

                        if (m_distanceExternalCamera < s_fExternalViewDistanceMin)
                            m_distanceExternalCamera = s_fExternalViewDistanceMin;
                    }
                }
                else if (m_cm == cmExternalChase)
                {
                    if (m_ptrekInput->IsTrekKeyDown(TK_ZoomOut, bAllowKeyboardMovement))
                    {
                        m_distanceExternalCamera += dt * m_distanceExternalCamera;
                        if (m_distanceExternalCamera > s_fExternalViewDistanceMax)
                            m_distanceExternalCamera = s_fExternalViewDistanceMax;
                    }
                    else if (m_ptrekInput->IsTrekKeyDown(TK_ZoomIn, bAllowKeyboardMovement))
                    {
                        m_distanceExternalCamera -= dt * m_distanceExternalCamera;

                        if (m_distanceExternalCamera < s_fExternalViewDistanceMin)
                            m_distanceExternalCamera = s_fExternalViewDistanceMin;
                    }
                }
            }

            trekClient.SendUpdate(lastUpdate);

            IshipIGC*   pshipSource = trekClient.GetShip()->GetSourceShip();

            //Change sounds for warning state as appropriate
            {
                WarningMask wm = trekClient.GetShip()->GetWarningMask();
                if (trekClient.wmOld != wm)
                {
                    if ((wm & c_wmOutOfBounds) && ((trekClient.wmOld & c_wmOutOfBounds) == 0))
                    {
                        trekClient.PlaySoundEffect(salBoundryExceededSound);
                    }

                    if ((wm & c_wmCrowdedSector) && ((trekClient.wmOld & c_wmCrowdedSector) == 0))
                    {
                        trekClient.PlaySoundEffect(salSectorCrowdedSound);
                    }

                    trekClient.wmOld = wm;
                }
            }

            //NYI this should only be done once or on a side change
            const float alpha = 0.75f;

            IsideIGC* pside = trekClient.GetShip()->GetSide();
            assert (pside);
            Color   colorHUD = GetTeamColor(pside);
            colorHUD = colorHUD * g_hudBright;
            colorHUD.SetAlpha(alpha);
            m_pcolorHUD->SetValue(colorHUD);

            const float alphaless = 0.55f;

            Color   colorHUDshadows = Color(45, 36, 59);
            colorHUDshadows = colorHUDshadows * 0.65f;
            colorHUDshadows.SetAlpha(alphaless);
            m_pcolorHUDshadows->SetValue(colorHUDshadows);
		} else {

			// //-Imago 7/13/09 we're not actually in a sector playing the game...
			// this is the right time & place place to rest our CPU. We can also give it more of a break now.
			if (!GetFullscreen())
				Sleep(5);
			else
				Sleep(1);
		}
        //
        // Handle sending network messages
        //
        trekClient.CheckServerLag(Time::Now());
        if (trekClient.m_fm.IsConnected())
            trekClient.SendMessages();
        else {
            //------------------------------------------------------------------------------
            // Interception point for handling training missions
            // =================================================
            // This call is to be made when we are running a training mission to check to
            // see if mission goals have been accomplished, and prevent the player from
            // running off into space wherever appropriate. The function called will
            // maintain the state, and provide guidance and restrictions as applicable.
            //------------------------------------------------------------------------------

            Training::HandleMission();

            //------------------------------------------------------------------------------
            // End interception for training missions
            //------------------------------------------------------------------------------
        }
        m_ptrekInput->SetLesson(Training::IsTraining());

        trekClient.m_pCoreIGC->Update(now);

        /*
        //
        // check for the clock bug.
        //
        static bool bWarnedAboutClockBug = false;

        if (!bWarnedAboutClockBug && trekClient.m_sync < 0.30)
        {
            bWarnedAboutClockBug = true;
            TRef<IMessageBox> pmsgBox = CreateMessageBox("You are experiencing the clock bug.");
            OpenPopup(pmsgBox);
        }
        */
	}

    bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& bForceTranslate)
    {
        // the game goes on behind the game setup, and its keys must not fly the ship
        if (IsGameSetupOpen())
            return false;

        if (IsInputEnabled (ks.vk)) {
            m_ptrekInput->SetFocus(true);
            TrekKey tk = m_ptrekInput->HandleKeyMessage(ks);

            if (g_bLuaDebug && ks.bDown && ks.bAlt) {
                switch (ks.vk) {
                case VK_F1:
                    m_pUiEngine->TriggerReload();
                    return true;
                }
            }
            if (TK_NoKeyMapping != tk) {
                if (ks.bDown) {

                    // hook to send this keypress to training missions
                    if (Training::RecordKeyPress (tk))
                    {
                        if (
                               trekClient.IsInGame()
                            && ((GetViewMode() != vmOverride && !IsLostInCommand()) || (tk == TK_StartChat))
                            && !trekClient.IsLockedDown()
                        ) {
                            OnTrekKey(tk);
                        }
                        else if (tk == TK_Ripcord && trekClient.IsInGame())
                            trekClient.PostPlainText(true, c_szRipcordNotNow); // no press of it stays without an answer

                        return true;
                    }
                }
            }
        }

        return false;
    }

    bool OnChar(IInputProvider* pprovider, const KeyState& ks)
    {
        if (!GetUI()) {
            return m_pconsoleImage->OnChar(ks);
        } else {
            return false;
        }
    }

    void SetTargetGeo(ImodelIGC* pmodel)
    {
        const float alpha = 0.5f;
        Color colorTargetHUD(alpha, alpha, alpha, alpha);

        m_cameraControl.m_pgeoTarget = Geo::GetEmpty();

        if (pmodel != NULL)
        {
            if (pmodel->GetObjectType() == OT_ship)
                pmodel = ((IshipIGC*)pmodel)->GetSourceShip();

            if ((pmodel != trekClient.GetShip()->GetSourceShip()) &&
                (pmodel->GetHitTest() != NULL) &&
                (pmodel->GetCluster() == GetSceneCluster()) &&
                trekClient.GetShip()->CanSee(pmodel))
            {
                ThingSite* pthingSite = pmodel->GetThingSite();

                if (pthingSite)
                {
                    TRef<ThingGeo>  pthing;
                    CastTo(pthing, pthingSite->GetThingGeo());
                    if (pthing)
                        m_cameraControl.m_pgeoTarget = pthing->GetTargetGeo();
                }
            }

            IsideIGC* pside = pmodel->GetSide();
            if (pside)
            {
                colorTargetHUD = GetTeamColor(pside);
                colorTargetHUD = colorTargetHUD * g_hudBright;
                colorTargetHUD.SetAlpha(alpha);
            }
        }

        m_pcolorTargetHUD->SetValue(colorTargetHUD);
    }

    // The autopilot keeps flying to its target when the player picks another one, so a line says that for a while. It comes in the next
    // frame: what sends the autopilot to a new target picks that target first. Another line says it if the autopilot has no target when the player
    // takes an order, or if it arrives while the first line is there after an order.
    static constexpr float c_secondsAutopilotText = 4.0f;

    bool    m_bTargetPicked = false;
    bool    m_bOrderTaken = false;
    ZString m_strAutopilotText;
    bool    m_bAutopilotTextIdle = false; // which of the two it is
    bool    m_bAutopilotTextOrder = false; // an order was taken for it or since it came
    Time    m_timeAutopilotText;

    void UpdateAutopilotText()
    {
        if (!m_bTargetPicked && !m_bOrderTaken && m_strAutopilotText.IsEmpty())
            return;

        IshipIGC* pship = trekClient.GetShip();
        const bool bAutopilot = pship && trekClient.autoPilot();
        ImodelIGC* pmodelPlan = bAutopilot ? pship->GetCommandTarget(c_cmdPlan) : NULL;
        ImodelIGC* pmodelPicked = pship ? pship->GetCommandTarget(c_cmdCurrent) : NULL;
        const bool bElsewhere = pmodelPlan && pmodelPicked && pmodelPlan != pmodelPicked;
        const bool bIdle = bAutopilot && !pmodelPlan && pmodelPicked;

        m_bAutopilotTextOrder = m_bAutopilotTextOrder || m_bOrderTaken;
        if (!m_strAutopilotText.IsEmpty()
            && (!(m_bAutopilotTextIdle ? bIdle : bElsewhere) || Time::Now() - m_timeAutopilotText >= c_secondsAutopilotText))
        {
            if (m_pconsoleImage)
                m_pconsoleImage->GetConsoleData()->DropCriticalTipText(m_strAutopilotText);
            m_strAutopilotText = "";
            if (bIdle && !m_bAutopilotTextIdle)
                m_bOrderTaken = m_bAutopilotTextOrder; // it has just arrived, so the player still has to hear that the order waits
        }
        if (((bElsewhere && m_bTargetPicked) || ((bElsewhere || bIdle) && m_bOrderTaken)) && m_strAutopilotText.IsEmpty() && m_pconsoleImage)
        {
            const std::string strKey = GetPlayerKeyName(TK_ToggleAutoPilot); // reads the file, so only now
            m_strAutopilotText = (bIdle ? GetIdleAutopilotText(strKey) : GetAutopilotText(GetModelName(pmodelPlan), strKey)).c_str();
            m_bAutopilotTextIdle = bIdle;
            m_bAutopilotTextOrder = m_bOrderTaken;
            m_timeAutopilotText = Time::Now();
            trekClient.PostPlainText(true, m_strAutopilotText);
        }
        m_bTargetPicked = false;
        m_bOrderTaken = false;
    }

    void SetTarget(ImodelIGC* pmodel, CommandID cid)
    {
        m_bTargetPicked = m_bTargetPicked || (pmodel && pmodel != trekClient.GetShip()->GetCommandTarget(c_cmdCurrent));

        if (pmodel && trekClient.GetShip()->GetCommandTarget(c_cmdCurrent) != pmodel)
        {
            StartSound(newTargetSound);
        }

        if (cid == c_cidDefault)
            cid = pmodel ? trekClient.GetShip()->GetDefaultOrder(pmodel) : c_cidNone;

        trekClient.GetShip()->SetCommand(c_cmdCurrent, pmodel, cid);

        if (trekClient.m_fm.IsConnected())
        {
            trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
            BEGIN_PFM_CREATE(trekClient.m_fm, pfmOC, CS, ORDER_CHANGE)
            END_PFM_CREATE

            pfmOC->shipID = trekClient.GetShipID();
            pfmOC->command = c_cmdCurrent;
            pfmOC->commandID = cid;
            if (pmodel)
            {
                pfmOC->objectType = pmodel->GetObjectType();
                pfmOC->objectID = pmodel->GetObjectID();
            }
            else
            {
                pfmOC->objectType = OT_invalid;
                pfmOC->objectID = NA;
            }
        }

        // in base only after the player moved or zoomed the view: the whole sector stays between the panels
        if (CommandCamera(m_cm) && (m_cm != cmExternalLiveBase || !m_bLiveViewWhole || m_shareLiveView < 1.0f))
        {
            if (m_cameraControl.GetAnimation() < 1.0f)
                m_cameraControl.SetAnimation(1.0f);

            if (pmodel && !m_bTrackCommandView && !m_bFreeCamera && m_idFollowed == -1)
            {
                if (pmodel->GetObjectType() == OT_ship)
                    pmodel = ((IshipIGC*)pmodel)->GetSourceShip();

                if ((pmodel->GetCluster() == GetSceneCluster()) &&
                    trekClient.GetShip()->CanSee(pmodel))
                {
                    m_positionCommandView = pmodel->GetPosition();
                    m_bLiveViewWhole = false;   // not OnViewMoved: the game picks targets by itself too, and that isn't a view to keep
                }
            }

            if (m_idFollowed == -1)
                m_displacementCommandView = Vector::GetZero();
        }

    }
    void SetAccepted(ImodelIGC* pmodel, CommandID cid)
    {
        if ((cid != c_cidNone) && m_pconsoleImage)
        {
            trekClient.PostText(false, "Command accepted.");
            trekClient.PostText(true, "");
        }

        trekClient.GetShip()->SetCommand(c_cmdAccepted, pmodel, cid);
        /*
        if (trekClient.autoPilot())
        {
            if (pmodel)
                SetTarget(pmodel, cid);
            else
            {
                trekClient.SetAutoPilot(false);
                SwitchToJoyThrottle();
                trekClient.PlaySoundEffect(salAutopilotDisengageSound);
            }
        }
        */

        if (trekClient.m_fm.IsConnected())
        {
            trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
            BEGIN_PFM_CREATE(trekClient.m_fm, pfmOC, CS, ORDER_CHANGE)
            END_PFM_CREATE

            pfmOC->shipID = trekClient.GetShipID();
            pfmOC->command = c_cmdAccepted;
            pfmOC->commandID = cid;
            if (pmodel)
            {
                pfmOC->objectType = pmodel->GetObjectType();
                pfmOC->objectID = pmodel->GetObjectID();
            }
            else
            {
                pfmOC->objectType = OT_invalid;
                pfmOC->objectID = NA;
            }
        }
    }

    void    SetTimeDamaged(Time now)
    {
        m_secondsHit = now.clock() / 1000.0;
        if (now <= m_timeLastDamage + c_dtFlashingDuration)
        {
            //We were already hit and flashing. Fudge the time hit to the most recent boundary between
            //on and off
            float   dt = now - m_timeLastDamage;
            float   n = float(floor(dt / (c_dtFlashOn + c_dtFlashOff)));

            m_timeLastDamage += n * (c_dtFlashOn + c_dtFlashOff);
        }
        else
            m_timeLastDamage = now; //Start flashing now
    }

    bool    GetFlash(Time now)
    {
        bool    bFlash;

        if (now <= m_timeLastDamage + c_dtFlashingDuration)
        {
            //We were already hit and flashing. Fudge the time hit to the most recent boundary between
            //on and off
            float   dt = now - m_timeLastDamage;
            float   n = float(floor(dt / (c_dtFlashOn + c_dtFlashOff)));

            Time    timeStartFlash = m_timeLastDamage + n * (c_dtFlashOn + c_dtFlashOff);
            bFlash = (now <= (timeStartFlash + c_dtFlashOn));
        }
        else
            bFlash = false;

        return bFlash;
    }

    void    TrekFindTarget(int              ttMask,
                           TrekKey          tk,
                           TrekKey          tkNearest,
                           TrekKey          tkPrevious,
                           AbilityBitMask   abm = 0)
    {
        assert ((ttMask & c_ttFront) == 0);
		if (tk == tkNearest)
            ttMask |= c_ttNearest;
		else if (tk == tkPrevious) 
            ttMask |= c_ttPrevious;

        const Vector*   pposition;
        if (trekClient.GetViewCluster())
        {
            IstationIGC*    pstation = trekClient.GetShip()->GetStation();
            if (pstation && (pstation->GetCluster() == trekClient.GetViewCluster()))
                pposition = &(pstation->GetPosition());
            else
                pposition = &(Vector::GetZero());
        }
		else
			pposition = &(trekClient.GetShip()->GetPosition());

		ImodelIGC*  m = NULL; //Imago 7/31/09 ALLY 

		if (trekClient.GetSide()->GetAllies() != NA) { 

			//only target our sides bases unless in a pod
			if (tkNearest == TK_TargetFriendlyBaseNearest) {

				//determine if we're in a pod or not
				bool bLifepod = false;
				IhullTypeIGC*   pht = trekClient.GetShip()->GetSourceShip()->GetBaseHullType();
				if (pht) {
					HullAbilityBitMask  habm = pht->GetCapabilities();
					if (habm & c_habmLifepod)
						bLifepod = true;
				}

				if (!bLifepod)
					m = FindTarget(trekClient.GetShip()->GetSourceShip(), ttMask, trekClient.GetShip()->GetCommandTarget(c_cmdCurrent),
						trekClient.GetCluster(), pposition, NULL, abm, 0x7fffffff, 0); // false = don't search allied bases
				else
					m = FindTarget(trekClient.GetShip()->GetSourceShip(), ttMask, trekClient.GetShip()->GetCommandTarget(c_cmdCurrent),
						trekClient.GetCluster(), pposition, NULL, abm); // true = (default) search allied bases/rescue probes

			//targets allied bases only
			} else if (tkNearest == TK_TargetAlliedBaseNearest) {
				m = FindTarget(trekClient.GetShip()->GetSourceShip(), ttMask, trekClient.GetShip()->GetCommandTarget(c_cmdCurrent),
					trekClient.GetCluster(), pposition, NULL, abm, 0x7fffffff, 2); // 2 = (hack) search allied bases/rescue probes only

			} else {
				//not after a friendly/allied base, do our regular thing (default)
				m = FindTarget(trekClient.GetShip()->GetSourceShip(), ttMask, trekClient.GetShip()->GetCommandTarget(c_cmdCurrent),
					trekClient.GetCluster(), pposition, NULL, abm);
			}

		} else { // team has no allies, do our regular thing

			m = FindTarget(trekClient.GetShip()->GetSourceShip(),
				ttMask,
				trekClient.GetShip()->GetCommandTarget(c_cmdCurrent),
				trekClient.GetCluster(),
				pposition, NULL, abm);
		}

		SetTarget(m, c_cidDefault);
    }

    void ToggleWeapon(Mount mount)
    {
        IshipIGC* pship = trekClient.GetShip();

        if (pship->GetParentShip() == NULL && (m_viewmode != vmHangar && m_viewmode != vmLoadout)) //#207 - Imago 8/10
        {
            Mount nHardpoints = pship->GetHullType()->GetMaxFixedWeapons();
            IweaponIGC* pweapon = (IweaponIGC*)pship->GetMountedPart(ET_Weapon, mount);

            if (pweapon && mount < nHardpoints)
            {
                int stateM = trekClient.GetShip()->GetStateM();
                Mount mountSelected = (stateM & selectedWeaponMaskIGC) >> selectedWeaponShiftIGC;

                if (trekClient.fGroupFire
                    || pweapon->GetMountID() != mountSelected)
                {
                    // set the client to single fire with this weapon
                    trekClient.SetSelectedWeapon(mount);
                    trekClient.fGroupFire = false;
                    trekClient.PlaySoundEffect(ungroupWeaponsSound, trekClient.GetShip());
                }
                else
                {
                    // set the client back to group fire
                    trekClient.fGroupFire = true;
                    trekClient.PlaySoundEffect(groupWeaponsSound, trekClient.GetShip());
                }
            }
        }
    }

    int FindPartIndex(IpartIGC* ppart)
    {
        const PartLinkIGC* ppartLink = trekClient.GetShip()->GetParts()->first();
        int   index                  = 0;

        while (ppartLink->data() != ppart)
        {
            index++;
            ppartLink = ppartLink->next();

            assert (ppartLink);
        }

        return index;
    }

    void SwapPart(EquipmentType et, Mount mount)
    {
        IshipIGC* pship = trekClient.GetShip();

        if ((pship->GetParentShip() == NULL) && trekClient.flyingF())
        {
            PartMask maxPartMask = pship->GetHullType()->GetPartMask(et, mount);
            IpartIGC*   ppartOld = pship->GetMountedPart(et, mount);

            if (trekClient.SelectCargoPartOfType(et, maxPartMask, ppartOld ? ppartOld->GetPartType() : NULL))
            {
                Mount       mountNew = trekClient.GetSelectedCargoMount();
                IpartIGC*   ppartNew = pship->GetMountedPart(et, mountNew);

                if (ppartOld || ppartNew)
                {
                    if (ppartOld)
                        trekClient.SwapPart(ppartOld, mountNew);
                    else if (ppartNew)
                        trekClient.SwapPart(ppartNew, mount);

                    if (ppartNew)
                    {
                        trekClient.PlaySoundEffect(mountSound, trekClient.GetShip());
                    }
                    else if (ppartOld)
                    {
                        trekClient.PlaySoundEffect(unmountSound, trekClient.GetShip());
                    }

                    // set the inventory slot to the next item of that type
                    trekClient.NextCargoPart();
                    trekClient.SelectCargoPartOfType(et, maxPartMask, ppartNew ? ppartNew->GetPartType() : NULL);

                    trekClient.GetCore()->GetIgcSite()->LoadoutChangeEvent(pship, trekClient.GetCargoPart(), c_lcCargoSelectionChanged);
                }
            }
            else
            {
                trekClient.PlaySoundEffect(salCargoFullSound, trekClient.GetShip());
            }
        }
    }

    void SwapWeapon(Mount mount)
    {
        IshipIGC* pship = trekClient.GetShip();

        if ((pship->GetParentShip() == NULL) && trekClient.flyingF())
        {
            Mount nHardpoints = pship->GetHullType()->GetMaxFixedWeapons();

            if (mount < nHardpoints)
            {
                SwapPart(ET_Weapon, mount);
            }
        }
    }

    void SwapTurret(int id)
    {
        ZAssert(id >= 0);

        IshipIGC* pship = trekClient.GetShip();

        if ((pship->GetParentShip() == NULL) && trekClient.flyingF())
        {
            Mount nFixedHardpoints = pship->GetHullType()->GetMaxFixedWeapons();
            int nTurrets = pship->GetHullType()->GetMaxWeapons() - nFixedHardpoints;

            if (id < nTurrets)
            {
                SwapPart(ET_Weapon, id + nFixedHardpoints);
            }
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // HUD Style exposure
    //
    //////////////////////////////////////////////////////////////////////////////

    float   GetHUDStyle (void) const
    {
        return m_pnumberStyleHUD->GetValue ();
    }

    void    SetHUDStyle (float newStyle)
    {
        m_pnumberStyleHUD->SetValue (newStyle);
    }

    bool    IsModernHUD (void) const
    {
        return m_pwrapNumberStyleHUD->GetValue () == float(hudModern);
    }

    bool    IsModernReticle (void) const
    {
        return GetPartStyle(HudStylePart::Center) == hudModern;
    }

    int     GetPartStyle (HudStylePart part) const
    {
        // A lesson points at the Modern parts, and only knows where those are
        const bool bOwnChoice = part == HudStylePart::Center || !Training::IsTraining();
        int look = bOwnChoice ? m_vpartLook[(int)part] : hudModern;
        // The window with the other sector stands where that style has its target
        if (part == HudStylePart::Target && look == hudGlass && !m_lookLayout.frame.IsEmpty() && GetShipViewNow() == shipViewSwapped)
            look = hudModern;
        return GetCenterStyle(int(m_pwrapNumberStyleHUD->GetValue()), look);
    }

    // Every frame: the style changes in several places
    void    UpdatePartStyles()
    {
        for (int i = 0; i < (int)HudStylePart::Count; ++i)
        {
            const float style = float(GetPartStyle((HudStylePart)i));
            if (m_vpnumberPartStyle[i] && m_vpnumberPartStyle[i]->GetValue() != style)
                m_vpnumberPartStyle[i]->SetValue(style);
        }
    }

    ZString GetShipViewMenuString()
    {
        return GetShipViewMenuText(m_shipView);
    }

    ZString GetLookControlsMenuString()
    {
        const LookSharing sharing = m_lookSharing != lookAsToday ? m_lookSharing : m_lookSharingAway;
        return sharing == lookHandOver ? "Mouse and keys on the map: 3, handed over together"
            : sharing == lookHoldForMap ? "Mouse and keys on the map: 2, hold a key for the map" : "Mouse and keys on the map: 1, the keys always fly";
    }

    void    CyclePartLook(HudStylePart part)
    {
        int& look = m_vpartLook[(int)part];
        look = NextPartLook(part, look);
        SavePreference(c_hudPartLooks[(int)part].szSetting, HudStyleSetting(look));
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Help stuff
    //
    //////////////////////////////////////////////////////////////////////////////

    class HelpPosition :
        public PointValue,
        public IEventSink
    {
    private:
        bool  m_bOn;
        float m_timeStart;
        float m_valueStart;
        float m_value;
        Point m_positionOff;
        Point m_positionOn;

        float GetTime() { return Number::Cast(GetChild(0))->GetValue() * 2.0f; }

    public:
        HelpPosition(Number* ptime, IEventSource* peventSource) :
            PointValue(ptime),
            m_bOn(false),
            m_timeStart(ptime->GetValue()),
            m_valueStart(0),
            m_value(0),
            m_positionOn(30, 30),
            m_positionOff(-1300, 30)
        {
            peventSource->AddSink(this);
        }

        bool OnEvent(IEventSource* pevent)
        {
            m_bOn        = false;
            m_timeStart  = GetTime();
            m_valueStart = m_value;
            return true;
        }

        void Toggle(bool bOn)
        {
            m_bOn        = bOn || !m_bOn;
            m_timeStart  = GetTime();
            m_valueStart = m_value;
        }

        bool IsOn() { return m_bOn; }

        // Closed, and it has slid out at the left
        bool IsOut() { return !m_bOn && m_value <= 0; }

        void Evaluate()
        {
            if (m_bOn) {
                m_value = std::min(1.0f, m_valueStart + (GetTime() - m_timeStart));
            } else {
                m_value = std::max(0.0f, m_valueStart - (GetTime() - m_timeStart));
            }

            GetValueInternal() = Interpolate(m_positionOff, m_positionOn, m_value);
        }
    };

    // The help is only out of sight while it is closed. Without this it was painted in every frame all the same.
    class HelpImage : public WrapImage
    {
        TRef<HelpPosition> m_pposition;

    public:
        HelpImage(Image* pimage, HelpPosition* pposition) :
            WrapImage(pimage),
            m_pposition(pposition)
        {
        }

        void Render(Context* pcontext) override
        {
            if (!m_pposition->IsOut())
                WrapImage::Render(pcontext);
        }
    };

    TRef<HelpPane>     m_phelp;
    TRef<HelpPosition> m_phelpPosition;

    class PagePaneIncluderImpl : public PagePaneIncluder {
    public:
        TRef<ZFile> Include(const ZString& str)
        {
            return NULL;
        }
    };

    ZString GetVersionString()
    {
    }

    void InitializeHelp()
    {
        m_phelp = CreateHelpPane(GetModeler(), "hlpStart", new PagePaneIncluderImpl());

        m_phelp->SetString("ver", ZVersionInfo().GetProductVersionString());

        m_phelpPosition = new HelpPosition(GetTime(), m_phelp->GetEventSourceClose());

		GetModeler()->SetColorKeyHint( true );

        m_pwrapImageHelp->SetImage(
            new HelpImage(
                new TransformImage(
                    CreatePaneImage(
                        GetEngine(),
                        true,
                        m_phelp
                    ),
                    new TranslateTransform2(m_phelpPosition)
                ),
                m_phelpPosition
            )
        );

		GetModeler()->SetColorKeyHint( false );
	}

    // False while the classic look is in use, or if the script failed
    bool ShowNewHelp()
    {
        UiEngine* puiEngine = GetNewLook();
        if (!puiEngine)
            return false;
        HelpContent content;
        content.fnIsHelpKey = [this](const KeyState& ks) { return m_ptrekInput->TranslateKeyMessage(ks) == TK_Help; };
        content.bMatchGoesOn = trekClient.IsInGame() && !Training::IsTraining();
        TRef<IPopup> ppopup = CreateHelpPopup(*puiEngine, content);
        if (ppopup)
            OpenPopup(ppopup, Point(0, 0));
        return ppopup != NULL;
    }

    void OnHelp(bool bOn)
    {
        trekClient.PlaySoundEffect(positiveButtonClickSound);
        if (!m_phelpPosition->IsOn() && ShowNewHelp())
            return;
        m_phelpPosition->Toggle(bOn);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool CanOpenMainMenu()
    {
        return (!trekClient.IsInGame() || GetViewMode() != vmOverride)
            && !trekClient.IsLockedDown()
            && (m_pconsoleImage == NULL || !m_pconsoleImage->IsComposing()
                || IsGameSetupOpen()); // chat begun before it opened waits behind it and gets no keys
    }

    bool OnTrekKeyFilter(TrekKey tk)
    {
        if (m_screen != ScreenIDSplashScreen) {
            switch(tk) {
				// SR: added ability to take screenshot
				case TK_ScrnShot:
					TakeScreenShot();
					return true;

				// Toggle virtual joystick during launch animation
				case TK_ToggleMouse:
					if (trekClient.IsInGame() &&
					GetViewMode() == vmOverride &&
					!trekClient.IsLockedDown() && 
                    (m_pconsoleImage == NULL || !m_pconsoleImage->IsComposing())) {
						m_bEnableVirtualJoystick = !m_bEnableVirtualJoystick;
						if(m_bEnableVirtualJoystick) m_ptrekInput->ClearButtonStates();//#56
						return true;
					}
					return false;

                case TK_Help:
                    OnHelp(false);
                    return true;

                case TK_MainMenu:
                    if (CanOpenMainMenu()) {
                        if (!CloseOnEscape())
                            ShowMainMenu();
                        return true;
                    }

                    return false;

                case TK_ChatPageUp:
                    PageChat(true);
                    return true;

                case TK_ChatPageDown:
                    PageChat(false);
                    return true;

                case TK_QuickChatMenu:
                    if (
                           trekClient.MyMission()
                        && (!trekClient.IsInGame() || (GetViewMode() != vmOverride))
                        && !trekClient.IsLockedDown()
                        && (m_screen == ScreenIDGameOverScreen
                            || m_screen == ScreenIDTeamScreen
                            || m_screen == ScreenIDCombat)
                    ) {
                        OpenMainQuickChatMenu();
                    }
                    return true;
            }
        }

        return false;
    };

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////
    // First person, even for a player who prefers the chase view, which SetCameraMode would give them instead.
    void SetViewToFirstPerson()
    {
        bool bOldPreference = m_bPreferChaseView;
        m_bPreferChaseView = false;
        SetViewToCombatMode(cmCockpit);
        m_bPreferChaseView = bOldPreference;
    }

    // The same, without closing any pane or turning the head.
    void SetCameraToFirstPerson()
    {
        bool bOldPreference = m_bPreferChaseView;
        m_bPreferChaseView = false;
        SetCameraMode(cmCockpit);
        m_bPreferChaseView = bOldPreference;
    }

    void SetViewToCombatMode (CameraMode newCameraMode)
    {
        // turn off command view overlays
        TurnOffOverlayFlags(c_omBanishablePanes);

        if (GetViewMode () == vmCombat)
        {
            // if we aren't already facing ahead, face ahead
            m_cameraControl.SetHeadOrientation(0.0f);

            // set the desired camera mode
            SetCameraMode (newCameraMode);
        }
        else if (trekClient.flyingF())
        {
            // set the mode to combat
            SetViewMode (vmCombat);

            // set the desired camera mode
            SetCameraMode (newCameraMode);
        }
        else
        {
            // switch to the hangar mode
            SetViewMode(trekClient.GetShip()->IsGhost() ? vmCommand : vmHangar);
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    void OnTrekKey(TrekKey tk)
    {
        bool suicideF = false;

        // a mouse button can be a key of the game too
        if (IsGameSetupOpen() && tk != TK_ChatPageUp && tk != TK_ChatPageDown)
            return;

        switch(tk)
        {
            
            case TK_ChatPageUp: // Imago uncommented for mouse wheel 8/14/09
                if (!m_ptrekInput->IsTrekKeyDown(TK_ChatPageUp, true)) {
                    PageChat(true);
                }
                break;

            case TK_ChatPageDown: // Imago uncommented for mouse wheel 8/14/09
                if (!m_ptrekInput->IsTrekKeyDown(TK_ChatPageDown, true)) {
                    PageChat(false);
                }
                break;
            /*
            case TK_QuickChatMenu:
                if (
                       trekClient.MyMission()
                    && (!trekClient.IsInGame() || (GetViewMode() != vmOverride))
                    && !trekClient.IsLockedDown()
                ) {
                    OpenMainQuickChatMenu();
                }
                break;
            */

            case TK_ToggleMouse:
            {
                const bool together = KeepFlightPanels();
                const OverlayMask close = together ? OtherPanes() : (c_omBanishablePanes & ~ofInvestment);
                if (GetOverlayFlags() & close) {
                    TurnOffOverlayFlags(close);
                    m_bEnableVirtualJoystick = true;
                }
                else if (together && OpenPanels())
                    m_freshPanels = FreshAfterMouseKey(OpenPanels(), m_freshPanels);
                else if (m_freshPanels & c_panelInvest)
                    m_freshPanels &= ~c_panelInvest;
                else if ((m_bEnableVirtualJoystick || !m_lookControls.IsShipLarge()) && m_lookControls.HandOver())
                    OnLookHanded();     // beside a sector, the pointer is the map's
                else
                    m_bEnableVirtualJoystick = !m_bEnableVirtualJoystick;
            }
            break;

            case TK_TrackCommandView:
            {
                m_bTrackCommandView = !m_bTrackCommandView;
                m_bLiveViewWhole = m_bLiveViewWhole && !m_bTrackCommandView;
                trekClient.PostText(false, m_bTrackCommandView ? "Command view tracking enabled" : "Command view tracking disabled");
            }
            break;

            case TK_StartChat:
            {
                StartChat();
            }
            break;

            case TK_ToggleLODSlider:
            {
                if (m_pwrapImageLOD->GetImage() == Image::GetEmpty()) {
                    m_pwrapImageLOD->SetImage(m_pimageLOD);
                } else {
                    m_pwrapImageLOD->SetImage(Image::GetEmpty());
                }
            }
            break;

            case TK_LockVector:
            {
                if (trekClient.GetShip()->GetParentShip() == NULL)
                {
                    trekClient.GetShip()->SetStateBits(coastButtonIGC, Training::ApproveActions (trekClient.GetShip()->GetStateM() ^ coastButtonIGC));
                    trekClient.PlaySoundEffect(vectorLockSound);
                }
            }
            break;

            case TK_ToggleCloak:
            {
                if (trekClient.GetShip()->GetParentShip() == NULL)
                    trekClient.GetShip()->SetStateBits(cloakActiveIGC, Training::ApproveActions (trekClient.GetShip()->GetStateM() ^ cloakActiveIGC));
            }
            break;

            case TK_Ripcord:
            {
                
                    if (const char* szRefusal = trekClient.GetRipcordRefusalNow())
                    {
                        // the voice is for a ship that flies, and can't
                        if ((trekClient.GetShip()->GetParentShip() == NULL) &&
                            trekClient.GetShip()->GetCluster())
                        {
                            trekClient.PlayNotificationSound(salShipCantRipcordSound, trekClient.GetShip());
                        }
                        trekClient.PostPlainText(true, szRefusal);
                    }
                    else
                        {
                            IclusterIGC*    pcluster = NULL;
                            ImodelIGC*      pmodel = NULL;
                            if (!trekClient.GetShip()->fRipcordActive())
                            {
                                pmodel = trekClient.GetShip()->GetCommandTarget(c_cmdCurrent);

                                if (!pmodel)
                                    pmodel = trekClient.GetShip()->GetCommandTarget(c_cmdAccepted);

                                if (pmodel)
                                    pcluster = trekClient.GetCluster(trekClient.GetShip(), pmodel);

                                if (!pcluster)
                                    pcluster = trekClient.GetShip()->GetCluster();
                                assert (pcluster);
                            }

                            //Hand the goal over as well as the sector: a waypoint is a buoy
                            //this client made, so the server has no way to look it up and would
                            //otherwise fall back on aiming at a dockable base.
                            trekClient.RequestRipcord(trekClient.GetShip(), pcluster, pmodel);
                        }
            }
            break;

            case TK_PrevWeapon:
            {
                if (trekClient.GetShip()->GetParentShip() == NULL)
                    trekClient.PreviousWeapon();
            }
            break;

            case TK_NextWeapon:
            {
                if (trekClient.GetShip()->GetParentShip() == NULL)
                    trekClient.NextWeapon();
            }
            break;

            case TK_ToggleGroupFire:
            {
                if (trekClient.GetShip()->GetParentShip() == NULL)
                    trekClient.fGroupFire = !trekClient.fGroupFire;

                if (trekClient.fGroupFire)
                    trekClient.PlaySoundEffect(groupWeaponsSound, trekClient.GetShip());
                else
                    trekClient.PlaySoundEffect(ungroupWeaponsSound, trekClient.GetShip());
            }
            break;

            case TK_SwapWeapon1:
            {
                SwapWeapon(0);
            }
            break;

            case TK_SwapWeapon2:
            {
                SwapWeapon(1);
            }
            break;

            case TK_SwapWeapon3:
            {
                SwapWeapon(2);
            }
            break;

            case TK_SwapWeapon4:
            {
                SwapWeapon(3);
            }
            break;

            case TK_SwapTurret1:
            {
                SwapTurret(0);
            }
            break;

            case TK_SwapTurret2:
            {
                SwapTurret(1);
            }
            break;

            case TK_SwapTurret3:
            {
                SwapTurret(2);
            }
            break;

            case TK_SwapTurret4:
            {
                SwapTurret(3);
            }
            break;

            case TK_PromoteTurret1:
            case TK_PromoteTurret2:
            case TK_PromoteTurret3:
            case TK_PromoteTurret4:
            {
                IhullTypeIGC*   pht = trekClient.GetShip()->GetBaseHullType();
                if (pht)
                {
                    Mount   turret = Mount(tk - TK_PromoteTurret1) + pht->GetMaxFixedWeapons();
                    if (turret < pht->GetMaxWeapons())
                    {
                        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
                        BEGIN_PFM_CREATE(trekClient.m_fm, pfmPromote, C, PROMOTE)
                        END_PFM_CREATE;

                        pfmPromote->mountidPromoted = turret;
                    }
                }
            }
            break;

            case TK_SwapMissile:
            {
                SwapPart(ET_Magazine, 0);
            }
            break;

            case TK_SwapChaff:
            {
                SwapPart(ET_ChaffLauncher, 0);
            }
            break;

            case TK_SwapShield:
            {
                SwapPart(ET_Shield, 0);
            }
            break;

            case TK_SwapCloak:
            {
                SwapPart(ET_Cloak, 0);
            }
            break;

            case TK_SwapAfterburner:
            {
                SwapPart(ET_Afterburner, 0);
            }
            break;

            case TK_SwapMine:
            {
                SwapPart(ET_Dispenser, 0);
            }
            break;

            case TK_NextCargo:
            {
                if (trekClient.GetShip()->GetParentShip() == NULL)
                {
                    trekClient.NextCargoPart();
                    trekClient.GetCore()->GetIgcSite()->LoadoutChangeEvent(trekClient.GetShip(), trekClient.GetCargoPart(), c_lcCargoSelectionChanged);
                }
            }
            break;

            case TK_ToggleWeapon1:
            {
                ToggleWeapon(0);
            }
            break;

            case TK_ToggleWeapon2:
            {
                ToggleWeapon(1);
            }
            break;

            case TK_ToggleWeapon3:
            {
                ToggleWeapon(2);
            }
            break;

            case TK_ToggleWeapon4:
            {
                ToggleWeapon(3);
            }
            break;

            case TK_Reload:
            {
                if (trekClient.GetShip()->GetParentShip() == NULL)
                {
                    int stateM = trekClient.GetShip()->GetStateM();

                    if ((stateM & (oneWeaponIGC | allWeaponsIGC)) == 0)
                        trekClient.Reload(trekClient.GetShip(), NULL, ET_Weapon);

                    if ((stateM & afterburnerButtonIGC) == 0)
                        trekClient.Reload(trekClient.GetShip(), NULL, ET_Afterburner);

                    if ((stateM & missileFireIGC) == 0)
                        trekClient.Reload(trekClient.GetShip(), (IlauncherIGC*)(trekClient.GetShip()->GetMountedPart(ET_Magazine, 0)), ET_Magazine);
                    if ((stateM & mineFireIGC) == 0)
                        trekClient.Reload(trekClient.GetShip(), (IlauncherIGC*)(trekClient.GetShip()->GetMountedPart(ET_Dispenser, 0)), ET_Dispenser);
                    if ((stateM & chaffFireIGC) == 0)
                        trekClient.Reload(trekClient.GetShip(), (IlauncherIGC*)(trekClient.GetShip()->GetMountedPart(ET_ChaffLauncher, 0)), ET_ChaffLauncher);

                    trekClient.PlayNotificationSound(salReloadingSound, trekClient.GetShip());
                }
            }
            break;

            case TK_DropCargo:
            {
                if (trekClient.flyingF() && (trekClient.GetShip()->GetParentShip() == NULL))
                {
                    IpartIGC* ppart = trekClient.GetCargoPart();
                    const int slotCash = trekClient.GetSelectedCash();

                    if (slotCash != NA)
                    {
                        trekClient.DropCash(slotCash);
                        trekClient.PlaySoundEffect(dropSound, trekClient.GetShip());
                    }
                    else if (ppart)
                    {
                        // to keep from changing the order of things in the
                        // inventory pane, always drop the last instance of
                        // this part type.
                        IpartTypeIGC *ppartType = ppart->GetPartType();

                        for (Mount mount = -c_maxCargo; mount < 0; ++mount)
                        {
                            IpartIGC *ppartPrev = trekClient.GetShip()->GetMountedPart(NA, mount);
                            IpartTypeIGC *ppartTypePrev = ppartPrev ? ppartPrev->GetPartType() : NULL;

                            if (ppartType == ppartTypePrev)
                            {
                                trekClient.DropPart(ppartPrev);
                                trekClient.PlaySoundEffect(dropSound, trekClient.GetShip());
                                break;
                            }
                        }
                    }
                    else
                    {
                        trekClient.NextCargoPart();
                    }
                    trekClient.GetCore()->GetIgcSite()->LoadoutChangeEvent(trekClient.GetShip(), trekClient.GetCargoPart(), c_lcCargoSelectionChanged);
                }
            }
            break;

            case TK_ViewRearLeft:
            {
                if (InternalCamera(m_cm) || (m_cm == cmExternalChase))
                {
                    m_cameraControl.SetHeadOrientation(pi * 1.25f);
                }
            }
            break;

            case TK_ViewRearRight:
            {
                if (InternalCamera(m_cm) || (m_cm == cmExternalChase))
                {
                    m_cameraControl.SetHeadOrientation(pi * 0.75f);
                }
            }
            break;

            case TK_ViewFrontLeft:
            {
                if (InternalCamera(m_cm) || (m_cm == cmExternalChase))
                {
                    m_cameraControl.SetHeadOrientation(pi * 1.75f);
                }
            }
            break;

            case TK_ViewFrontRight:
            {
                if (InternalCamera(m_cm) || (m_cm == cmExternalChase))
                {
                    m_cameraControl.SetHeadOrientation(pi * 0.25f);
                }
            }
            break;

            case TK_ViewRear:
            {
                if (InternalCamera(m_cm) || (m_cm == cmExternalChase))
                {
                    m_cameraControl.SetHeadOrientation(pi);
                }
            }
            break;

            case TK_ViewLeft:
            {
                if (InternalCamera(m_cm) || (m_cm == cmExternalChase))
                {
                    m_cameraControl.SetHeadOrientation(pi * 1.5f);
                }
            }
            break;

            case TK_ViewRight:
            {
                if (InternalCamera(m_cm) || (m_cm == cmExternalChase))
                {
                    m_cameraControl.SetHeadOrientation(pi * 0.5f);
                }
            }
            break;

            case TK_ViewExternal:
            {
                SetViewToCombatMode ((GetCameraMode () != cmExternal) ? cmExternal : cmCockpit);
            }
            break;

            case TK_ViewExternalOrbit:
            {
                SetViewToCombatMode ((GetCameraMode () != cmExternalOrbit) ? cmExternalOrbit : cmCockpit);
            }
            break;

            case TK_ViewExternalStation:
            {
                SetViewToCombatMode ((GetCameraMode () != cmExternalStation) ? cmExternalStation : cmCockpit);
            }
            break;

            case TK_ViewFlyby:
            {
                SetViewToCombatMode ((GetCameraMode () != cmExternalFlyBy) ? cmExternalFlyBy : cmCockpit);
            }
            break;

            case TK_ViewMissile:
            {
                SetViewToCombatMode ((GetCameraMode () != cmExternalMissile) ? cmExternalMissile : cmCockpit);
            }
            break;

            case TK_ViewTarget:
            {
                if (trekClient.flyingF())
                {
                    if (GetCameraMode() != cmExternalTarget)
                        SetCameraMode(cmExternalTarget);
                    else
                        SetCameraMode(cmCockpit);
                }
            }
            break;

            case TK_ViewNext:
            {
                // First person, third person, the cockpit if this ship has one, and around again. Any other outside view goes to first person.
                // It does nothing in base or on the command map, so a stray click can't leave those.
                if (trekClient.flyingF() && GetViewMode() == vmCombat)
                {
                    if (GetCameraMode() == cmCockpit)
                        SetViewToCombatMode(cmExternalChase);
                    else if (GetCameraMode() == cmExternalChase && GetOurCockpitFrame())
                        SetViewToCombatMode(cmCockpitFrame);
                    else
                        SetViewToFirstPerson();
                }
            }
            break;

            case TK_ViewChase:
            {
                const bool docked = trekClient.GetShip()->GetStation() != NULL;
                if (docked && ChaseKeyMoves(docked, !GetPlayerKeyName(TK_ConModeTeleport).empty())) {
                    OnTrekKey(TK_ConModeTeleport);
                    break;
                }
                SetViewToCombatMode((GetCameraMode() != cmExternalChase) ? cmExternalChase : cmCockpit);
/*
                if (m_bUsePreferChaseView)
                {
                    // here we want to treat this as a sticky key press, not a toggle
                    m_bPreferChaseView = true;
                    SetViewToCombatMode (cmExternalChase);
                }
                else
                {
                    // here we just toggle the views
                    SetViewToCombatMode ((GetCameraMode () != cmExternalChase) ? cmExternalChase : cmCockpit);
                }
*/
            }
            break;
            /*
            // This camera mode is not actually handled by the viewing code
            case TK_ViewTurret:
            {
                SetViewToCombatMode ((GetCameraMode () != cmExternalTurret) ? cmExternalTurret : cmCockpit);
            }
            break;
            */

            case TK_ViewBase:
            {
                SetViewToCombatMode ((GetCameraMode () != cmExternalBase) ? cmExternalBase : cmCockpit);
            }
            break;

            case TK_ConModeGameState:
            {
                if (GetViewMode() != vmOverride && trekClient.m_fm.IsConnected())
                {
                    CloseOtherPanes(c_panelScore);
                    ToggleOverlayFlags(ofGameState);
                    m_freshPanels = FreshAfterKey(OpenPanels(), m_freshPanels, c_panelScore);
                }
            }
            break;

            case TK_ConModeNav:
            case TK_ViewSector:
            {
				
                if (GetViewMode() != vmOverride) {
                    ToggleOverlayFlags(ofSectorPane);

					// BT - 10/17 - Map and Sector Panes are now shown on launch and remember the pilots settings on last dock. 
					m_bShowSectorMapPane = GetOverlayFlags() & ofSectorPane == ofSectorPane;
                }
            }
            break;

            case TK_NextSector:
            case TK_PreviousSector:
                if (!IsTypingChat())
                    StepSector(tk == TK_NextSector);
                break;

            case TK_ViewCommand:
            case TK_ConModeCommand:
            {
                // in base the view is behind the hangar already, so no other screen opens
                if (IsShowingLiveBase())
                {
                    ShowWholeSector();
                    break;
                }
                if (m_viewmode == vmLoadout && WantsLiveBase())
                    break;

                if (m_bMapInWindow)
                    EndLook();
                else if (CommandCamera(m_cm))
                {
                    if (GetOverlayFlags() & c_omBanishablePanes) 
                        TurnOffOverlayFlags(KeepFlightPanels() ? OtherPanes() : c_omBanishablePanes);

                    if (!trekClient.GetShip()->IsGhost()) {
                        if (trekClient.flyingF()) {
                            SetViewMode(vmCombat);
                        } else {
                            SetViewMode(vmHangar);
                        }
                    }
                }
                else
                {
                    //Turn off overlay flags, as overlays get closed anyway. Without, their closing anim shows on closing command view.
                    if (GetOverlayFlags() & c_omBanishablePanes)
                        TurnOffOverlayFlags(KeepFlightPanels() ? OtherPanes() : c_omBanishablePanes);

                    if ((trekClient.GetViewCluster() == NULL) && !trekClient.flyingF())
                    {
                        IstationIGC*    pstation = trekClient.GetShip()->GetStation();
                        assert (pstation);

                        IclusterIGC*    pcluster = pstation->GetCluster();
                        assert (pcluster);
                        trekClient.RequestViewCluster(pcluster);
                        SetViewMode(vmCommand);
                    }
                    else if (HasShipViews() && IsShipLarge(m_shipView) && GetViewMode() == vmCombat && trekClient.flyingF())
                        StartMapInWindow();
                    else
                    {
                        SetViewMode(vmCommand);
                        PositionCommandView(NULL, 2.0f);
                    }
                }
            }
            break;

            case TK_NextShipView:
            {
                if (HasShipViews() && m_lookControls.IsLooking() && !IsTypingChat())
                    SetShipView(NextShipView(m_shipView));
            }
            break;

            case TK_LookHere:
            {
                // Home isn't held back while somebody types, as the other keys are
                if (m_pconsoleImage && m_pconsoleImage->IsComposing())
                    break;

                // the mouse can fly the ship meanwhile, and then it points at nothing
                if (!IsTypingChat())
                    AskLookHere(CommandCamera(m_cm) && !(m_lookControls.IsSharing() && m_lookControls.DoesMouseSteer()));
            }
            break;

            case TK_ToggleCommand:
            {
                if (m_cmPreviousCommand == cmExternalCommandViewTD)
                {
                    m_cmPreviousCommand = cmExternalCommandView34;
                }
                else if (m_cmPreviousCommand == cmExternalCommandView34)
                {
                    m_cmPreviousCommand = cmExternalCommandViewTD;
                }
                m_turnCommand.Reset();

                if (CommandCamera(m_cm))
                {
                    m_sectorViews.Clear();  // it is about every sector, and shows them from the new side
                    if (m_cm != cmExternalLiveBase)
                        SetCameraMode(m_cmPreviousCommand);
                    PositionCommandView(NULL, 2.0f);
                }
            }
            break;

            case TK_CycleRadar: //imago updated 7/8/09
            {
                extern const char* c_szRadarLODs[];
				DWORD value = 0;
                if (InternalCamera(m_cm) && GetViewMode() == vmCombat)
                {
                    value = m_radarCockpit = (m_radarCockpit + 1) % (int(RadarImage::c_rlMax) + 1);
                    m_pradarImage->SetRadarLOD((RadarImage::RadarLOD)m_radarCockpit);

                    trekClient.PostText(false, "%s", c_szRadarLODs[m_radarCockpit]);
                }
                else if (GetViewMode() == vmCommand || IsShowingLiveBase())
                {
                    value = m_radarCommand = (m_radarCommand + 1) % (int(RadarImage::c_rlMax) + 1);
                    m_pradarImage->SetRadarLOD((RadarImage::RadarLOD)m_radarCommand);

                    trekClient.PostText(false, "%s", c_szRadarLODs[m_radarCommand]);
                }
				SavePreference("RadarLOD", value); //imago 7/8/09
            }
            break;

            case TK_ConModeCombat:
            {
                if (m_bMapInWindow)
                    EndLook();
                if (GetCameraMode() != cmCockpit)
                {
                    SetViewToFirstPerson();
                }
                else
                {
                    SetViewToCombatMode(cmCockpit);
                }
            }
            break;

            case TK_ConModeInventory:
            {
                if (GetViewMode() == vmOverride) {
                        // do nothing
                } else if (trekClient.GetShip()->IsGhost()) {
                    TurnOffOverlayFlags(c_omBanishablePanes);
                } else if (trekClient.GetShip()->GetStation() != NULL) {
                    if (GetViewMode() != vmLoadout)
                        SetViewMode(vmLoadout);
                    else if (GetOverlayFlags() & c_omBanishablePanes)
                        TurnOffOverlayFlags(c_omBanishablePanes);
                    else
                        SetViewMode(vmHangar);
                }
				else
				{
					ToggleOverlayFlags(ofInventory);

					// BT - 10/17 - Map and Sector Panes are now shown on launch and remember the pilots settings on last dock. 
					m_bShowInventoryPane = GetOverlayFlags() & ofSectorPane == ofSectorPane;
				}
            }
            break;

            case TK_ConModeInvest:
            {

                if (GetViewMode() != vmOverride && trekClient.m_fm.IsConnected()
                    && trekClient.MyMission()->AllowDevelopments())
                {
                    // the new panel is in the hangar, so go there from the loadout
                    if (GetViewMode() == vmLoadout && !m_pUseOldBaseUi->GetValue() && !(GetOverlayFlags() & ofInvestment))
                        SetViewMode(vmHangar);

                    CloseOtherPanes(c_panelInvest);
                    ToggleOverlayFlags(ofInvestment);
                    m_freshPanels = FreshAfterKey(OpenPanels(), m_freshPanels, c_panelInvest);
                }
            }
            break;

            case TK_ConModeTeam:
            {

                CloseOtherPanes(c_panelTeam);
                if (GetViewMode() != vmOverride)
                {
                    if (GetOverlayFlags() & ofTeam)
                    {
                        TurnOnOverlayFlags(ofExpandedTeam);
                        TurnOffOverlayFlags(ofTeam);
                    }
                    else if (GetOverlayFlags() & ofExpandedTeam)
                    {
                        TurnOffOverlayFlags(ofExpandedTeam);
                    }
                    else
                    {
                        TurnOnOverlayFlags(ofExpandedTeam);
                    }
                    m_freshPanels = FreshAfterKey(OpenPanels(), m_freshPanels, c_panelTeam);
                }
            }
            break;

            case TK_ConModeMiniTeam:
            {

                CloseOtherPanes(c_panelTeam);
                if (IsShowingNewHangar())
                {
                    // its teams panel has only one size
                    ToggleOverlayFlags(ofExpandedTeam);
                    m_freshPanels = FreshAfterKey(OpenPanels(), m_freshPanels, c_panelTeam);
                    break;
                }
                if ((GetViewMode() != vmOverride) && trekClient.m_fm.IsConnected())
                {
                    if (GetOverlayFlags() & ofTeam)
                    {
                        TurnOffOverlayFlags(ofTeam);
                    }
                    else if (GetOverlayFlags() & ofExpandedTeam)
                    {
                        TurnOnOverlayFlags(ofTeam);
                        TurnOffOverlayFlags(ofExpandedTeam);
                    }
                    else
                    {
                        TurnOnOverlayFlags(ofTeam);
                    }
                    m_freshPanels = FreshAfterKey(OpenPanels(), m_freshPanels, c_panelTeam);
                    UpdateOverlayFlags();
                }
            }
            break;

            case TK_ConModeTeleport:
            {

                TurnOffOverlayFlags(c_omBanishablePanes & ~ofTeleportPane);
                if (trekClient.GetShip()->GetStation() && !trekClient.GetShip()->IsGhost())
                {
                    SetViewMode(vmHangar);

                    if (GetOverlayFlags() & ofTeleportPane)
                        TurnOffOverlayFlags(ofTeleportPane);
                    else
                        TurnOnOverlayFlags(ofTeleportPane);
                }
            }
            break;

            case TK_TargetHostile:  // target the thing that has done the most damage to me recently
            {
                DamageTrack*    pdt = trekClient.GetShip()->GetDamageTrack();
                assert (pdt);
                int n = pdt->GetDamageBuckets()->n();
                if (n > 0)
                {
                    DamageBucketLink* pdbl = pdt->GetDamageBuckets()->first();
                    assert (pdbl);

                    ImodelIGC*   pmodel = pdbl->data()->model();
                    if ((n > 1) && (trekClient.GetShip()->GetCommandTarget(c_cmdCurrent) == pmodel))
                    {
                        assert (pdbl->next());
                        pmodel = pdbl->next()->data()->model();
                    }

                    SetTarget(pmodel, c_cidDefault);
                }
                else
                {
                    TrekFindTarget((c_ttShip | c_ttEnemy | c_ttNearest), tk, TK_TargetEnemyNearest, TK_TargetEnemyPrev, c_habmRescue | c_habmMiner | c_habmBuilder);
                }
            }
            break;

            case TK_TargetCenter:   // target the ship closest to the reticle
            {
                if (trekClient.flyingF())
                {
                    const Orientation*  porientation = &(trekClient.GetShip()->GetOrientation());
                    IshipIGC*           pship = trekClient.GetShip()->GetParentShip();

                    if (pship)
                    {
                        Mount   turretID = trekClient.GetShip()->GetTurretID();
                        if (turretID == NA)
                            porientation = &(pship->GetOrientation());
                    }
                    else
                        pship = trekClient.GetShip();

                    ImodelIGC*  m = FindTarget(pship,
                                               (c_ttFront | c_ttAllTypes | c_ttAllSides),
                                               trekClient.GetShip()->GetCommandTarget(c_cmdCurrent),
                                               NULL, NULL,
                                               porientation);

                    SetTarget(m, c_cidDefault);
                }
            }
            break;

            case TK_TargetEnemy:
            case TK_TargetEnemyNearest:
            case TK_TargetEnemyPrev:
            {
                TrekFindTarget((c_ttShip | c_ttEnemy), tk, TK_TargetEnemyNearest, TK_TargetEnemyPrev, c_habmRescue | c_habmMiner | c_habmBuilder);
            }
            break;

            case TK_TargetEnemyBomber:
            case TK_TargetEnemyBomberNearest:
            case TK_TargetEnemyBomberPrev:
            {
                TrekFindTarget((c_ttShip | c_ttEnemy), tk, TK_TargetEnemyBomberNearest, TK_TargetEnemyBomberPrev, c_habmThreatToStation);
            }
            break;

            case TK_TargetEnemyFighter:
            case TK_TargetEnemyFighterNearest:
            case TK_TargetEnemyFighterPrev:
            {
                TrekFindTarget((c_ttShip | c_ttEnemy), tk, TK_TargetEnemyFighterNearest, TK_TargetEnemyFighterPrev, c_habmFighter);
            }
            break;

            case TK_TargetEnemyMiner:
            case TK_TargetEnemyMinerNearest:
            case TK_TargetEnemyMinerPrev:
            {
                TrekFindTarget((c_ttShip | c_ttEnemy), tk, TK_TargetEnemyMinerNearest, TK_TargetEnemyMinerPrev, c_habmMiner);
            }
            break;

            case TK_TargetEnemyConstructor:
            case TK_TargetEnemyConstructorNearest:
            case TK_TargetEnemyConstructorPrev:
            {
                TrekFindTarget((c_ttShip | c_ttEnemy), tk, TK_TargetEnemyConstructorNearest, TK_TargetEnemyConstructorPrev, c_habmBuilder);
            }
            break;

            case TK_TargetEnemyBase:
            case TK_TargetEnemyBaseNearest:
            case TK_TargetEnemyBasePrev:
            {
                TrekFindTarget((c_ttStation | c_ttEnemy | c_ttAnyCluster), tk, TK_TargetEnemyBaseNearest, TK_TargetEnemyBasePrev, ~c_sabmPedestal);
            }
            break;

            case TK_TargetEnemyMajorBase:
            case TK_TargetEnemyMajorBaseNearest:
            case TK_TargetEnemyMajorBasePrev:
            {
                TrekFindTarget((c_ttStation | c_ttEnemy | c_ttAnyCluster), tk, TK_TargetEnemyMajorBaseNearest, TK_TargetEnemyMajorBasePrev, c_sabmFlag);
            }
            break;

            case TK_TargetFriendlyBase:
            case TK_TargetFriendlyBaseNearest:
            case TK_TargetFriendlyBasePrev:
            {
                int             ttMask = (c_ttStation | c_ttFriendly | c_ttAnyCluster);
                AbilityBitMask  abm = c_sabmLand;

                {
                    IhullTypeIGC*   pht = trekClient.GetShip()->GetSourceShip()->GetBaseHullType();
                    if (pht)
                    {
                        HullAbilityBitMask  habm = pht->GetCapabilities();

                        if (habm & c_habmLifepod)
                        {
                            abm = c_sabmRescue | c_sabmRescueAny | c_sabmLand;
                            ttMask |= c_ttProbe;
                        }
                        else if ((habm & c_habmFighter) == 0)
                            abm = c_sabmCapLand;
                    }
                }

                TrekFindTarget(ttMask, tk, TK_TargetFriendlyBaseNearest, TK_TargetFriendlyBasePrev,
                               abm);
            }
            break;

            case TK_TargetAlliedBase:
            case TK_TargetAlliedBaseNearest:
            case TK_TargetAlliedBasePrev:
            {
                int             ttMask = (c_ttStation | c_ttFriendly | c_ttAnyCluster);
                AbilityBitMask  abm = c_sabmLand;

                {
                    IhullTypeIGC*   pht = trekClient.GetShip()->GetSourceShip()->GetBaseHullType();
                    if (pht)
                    {
                        HullAbilityBitMask  habm = pht->GetCapabilities();

                        if (habm & c_habmLifepod)
                        {
                            abm = c_sabmRescue | c_sabmRescueAny | c_sabmLand;
                            ttMask |= c_ttProbe;
                        }
                        else if ((habm & c_habmFighter) == 0)
                            abm = c_sabmCapLand;
                    }
                }

                TrekFindTarget(ttMask, tk, TK_TargetAlliedBaseNearest, TK_TargetAlliedBasePrev,
                               abm);
            }
            break;

            case TK_TargetFriendlyMajorBase:
            case TK_TargetFriendlyMajorBaseNearest:
            case TK_TargetFriendlyMajorBasePrev:
            {
                TrekFindTarget((c_ttStation | c_ttFriendly | c_ttAnyCluster), tk, TK_TargetFriendlyMajorBaseNearest, TK_TargetFriendlyMajorBasePrev, c_sabmFlag);
            }
            break;

            case TK_Target:
            case TK_TargetNearest:
            case TK_TargetPrev:
            {
                ImodelIGC*  pmodel = trekClient.GetShip()->GetCommandTarget(c_cmdCurrent);

                TrekFindTarget(pmodel && (pmodel != trekClient.GetShip())
                               ? GetSimilarTargetMask(pmodel)
                               : (c_ttShipTypes | c_ttEnemy),
                               tk, TK_TargetNearest, TK_TargetPrev);
            }
            break;

            case TK_TargetFriendly:
            case TK_TargetFriendlyNearest:
            case TK_TargetFriendlyPrev:
            {
                TrekFindTarget((c_ttShip | c_ttFriendly), tk, TK_TargetFriendlyNearest, TK_TargetFriendlyPrev);
            }
            break;

            case TK_TargetFriendlyBomber:
            case TK_TargetFriendlyBomberNearest:
            case TK_TargetFriendlyBomberPrev:
            {
                TrekFindTarget((c_ttShip | c_ttFriendly), tk, TK_TargetFriendlyBomberNearest, TK_TargetFriendlyBomberPrev, c_habmThreatToStation);
            }
            break;

            case TK_TargetFriendlyFighter:
            case TK_TargetFriendlyFighterNearest:
            case TK_TargetFriendlyFighterPrev:
            {
                TrekFindTarget((c_ttShip | c_ttFriendly), tk, TK_TargetFriendlyFighterNearest, TK_TargetFriendlyFighterPrev, c_habmFighter);
            }
            break;

            case TK_TargetFriendlyMiner:
            case TK_TargetFriendlyMinerNearest:
            case TK_TargetFriendlyMinerPrev:
            {
                TrekFindTarget((c_ttShip | c_ttFriendly), tk, TK_TargetFriendlyMinerNearest, TK_TargetFriendlyMinerPrev, c_habmMiner);
            }
            break;

            case TK_TargetFriendlyConstructor:
            case TK_TargetFriendlyConstructorNearest:
            case TK_TargetFriendlyConstructorPrev:
            {
                TrekFindTarget((c_ttShip | c_ttFriendly), tk, TK_TargetFriendlyConstructorNearest, TK_TargetFriendlyConstructorPrev, c_habmBuilder);
            }
            break;

            case TK_TargetFriendlyLifepod:
            case TK_TargetFriendlyLifepodNearest:
            case TK_TargetFriendlyLifepodPrev:
            {
                TrekFindTarget((c_ttShip | c_ttFriendly), tk, TK_TargetFriendlyLifepodNearest, TK_TargetFriendlyLifepodPrev, c_habmLifepod);
            }
            break;

            case TK_TargetArtifact:
            case TK_TargetArtifactNearest:
            case TK_TargetArtifactPrev:
            {
                TrekFindTarget((c_ttTreasure | c_ttNeutral), tk, TK_TargetArtifactNearest, TK_TargetArtifactPrev, 1);
            }
            break;

            case TK_TargetFlag:
            case TK_TargetFlagNearest:
            case TK_TargetFlagPrev:
            {
                TrekFindTarget((c_ttTreasure | c_ttEnemy), tk, TK_TargetFlagNearest, TK_TargetFlagPrev, 1);
            }
            break;

            case TK_TargetWarp:
            case TK_TargetWarpNearest:
            case TK_TargetWarpPrev:
            {
                TrekFindTarget((c_ttWarp | c_ttNeutral), tk, TK_TargetWarpNearest, TK_TargetWarpPrev);
            }
            break;

            case TK_ToggleAutoPilot:
            {
                if (trekClient.autoPilot())
                {
                    trekClient.SetAutoPilot(false);
                    SwitchToJoyThrottle();
                    trekClient.PlaySoundEffect(salAutopilotDisengageSound);
                }
                else if ((trekClient.GetShip()->GetParentShip() == NULL) && (trekClient.GetShip()->GetStation() == NULL))
                {
                    //m_timeAutopilotWarning = Time::Now();
                    trekClient.SetAutoPilot(true);
                    trekClient.bInitTrekJoyStick = true;
                    trekClient.PlaySoundEffect(salAutopilotEngageSound);
                }
            }
            break;

            case TK_VoteYes:
            {
                trekClient.Vote(true);
            }
            break;

            case TK_VoteNo:
            {
                trekClient.Vote(false);
            }
            break;

            case TK_ExecuteCommand:
            case TK_AcceptCommand:     // queued command becomes accepted command
            {
                // A lesson says that accepting an order starts the autopilot, as this key did when its voices were recorded. Lesson 4 also blocks the
                // key of the autopilot.
                AcceptQueuedCommand(tk == TK_ExecuteCommand || Training::IsTraining());
            }
            break;

            case TK_RejectCommand:
            {
                RejectQueuedCommand(true, true);
            }
            break;

            case TK_ClearCommand:     // clear accepted command
            {
                SetAccepted(NULL, c_cidNone);
            }
            break;

            case TK_TargetCommand:
            {
                SetTarget(trekClient.GetShip()->GetCommandTarget(c_cmdAccepted),
                          trekClient.GetShip()->GetCommandID(c_cmdAccepted));
            }
            break;

            case TK_LODUp:
            {
                m_pscrollPane->PageUp();
            }
            break;

            case TK_LODDown:
            {
                m_pscrollPane->PageDown();
            }
            break;

            case TK_Suicide:
            {
                suicideF = true;
            }
            break;

            case TK_ToggleGrid:
            {
                m_bCommandGrid = !m_bCommandGrid;
				SavePreference("ShowGrid", m_bCommandGrid); //imago 7/8/09 #24
            }
            break;

            case TK_TargetSelf:
            {
                SetTarget(trekClient.GetShip(), c_cidNone);
            }
            break;

            case TK_TargetNothing:
            {
                SetTarget(NULL, c_cidNone);
            }
            break;

            case TK_OccupyNextTurret:
            {
                IshipIGC* pship = trekClient.GetShip()->GetParentShip();

                if (pship)
                {
                    trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
                    BEGIN_PFM_CREATE(trekClient.m_fm, pfmBoardShip, C, BOARD_SHIP)
                    END_PFM_CREATE;

                    pfmBoardShip->sidParent = pship->GetObjectID();
                }
            }
            break;

            //begin imago 8/14/09 mouse wheel
			
            case TK_ZoomOut:
            case TK_ZoomIn:
            {
                if (!m_ptrekInput->IsTrekKeyDown(TK_ZoomOut, true) && !m_ptrekInput->IsTrekKeyDown(TK_ZoomIn, true)) {
                    float dt = 0.1f;
                    if ((CommandCamera(m_cm) || IsMouseOnMap()) && !m_pconsoleImage->DrawSelectionBox()) {
                        const float step = m_bFreeCamera ? GetFreeCameraNotch(m_positionCommandView.z, GetCommandOrientation().GetBackward().z)
                            : dt * m_distanceCommandCamera * 2.0f;
                        ZoomCommandView(tk == TK_ZoomIn ? -step : step);
                    } else if (m_cm == cmExternalChase || !NoCameraControl(m_cm)) {
                        if (tk == TK_ZoomIn) {
                            m_distanceExternalCamera -= dt * m_distanceExternalCamera;
                            if (m_distanceExternalCamera < s_fExternalViewDistanceMin)
                                m_distanceExternalCamera = s_fExternalViewDistanceMin;
                        } else {
                            m_distanceExternalCamera += dt * m_distanceExternalCamera;
                            if (m_distanceExternalCamera > s_fExternalViewDistanceMax)
                                m_distanceExternalCamera = s_fExternalViewDistanceMax;
                        }
                    } 
					else if (InternalCamera(m_cm)) {
                        float   fov = m_cameraControl.GetFOV();
                        if (tk == TK_ZoomIn) {
                            fov -= dt;
                            if (fov < s_fMinFOV)
                                fov = s_fMinFOV;
                            m_cameraControl.SetFOV(fov);
                        } else {
                            fov += dt;
                            if (fov > s_fMaxFOV)
                                fov = s_fMaxFOV;
                            m_cameraControl.SetFOV(fov);
                        }
                    }
					
                }
            }
            break;
			
            case TK_ThrottleUp:
            {
                if (trekClient.flyingF() && trekClient.GetShip() && !m_ptrekInput->IsTrekKeyDown(TK_ThrottleUp, true)) {
					trekClient.trekThrottle = (trekClient.trekThrottle < 0.8f) ? (trekClient.trekThrottle + 0.2f) : 1.0f;  //Imago matched orig values below - was 0.7 - 0.3 6/10 - cleaned up 7/10
					trekClient.joyThrottle = false; //#116 7/10 Imago
				}
            }
            break;

            case TK_ThrottleDown:
            {
                if (trekClient.flyingF() && trekClient.GetShip() && !m_ptrekInput->IsTrekKeyDown(TK_ThrottleDown, true)) {
					trekClient.trekThrottle = (trekClient.trekThrottle > -0.8f) ? (trekClient.trekThrottle - 0.2f) : -1.0f; //Imago matched orig values below - was 0.7 - 0.3 6/10 - cleaned up 7/10
					trekClient.joyThrottle = false; //#116 7/10 Imago
				}
            }
            break;
			
            // end imago

            case TK_DebugTest1:
            case TK_DebugTest2:
            case TK_DebugTest3:
            case TK_DebugTest4:
            case TK_DebugTest5:
            case TK_DebugTest6:
            case TK_DebugTest7:
            case TK_DebugTest8:
            case TK_DebugTest9:
            {
                // do nothing
            }
            break;

            default:
                return;
        }

        if (suicideF)
        {
            // 3 seconds to hit the sequence of keys
            if (m_suicideCount++ == 0)
                m_suicideTime = Time::Now();
            else if (Time::Now().clock() - m_suicideTime.clock() > 3000)
            {
                assert (m_suicideCount != 0);
                m_suicideCount = 0;
            }
            else if (m_suicideCount == 3)
            {
                m_suicideCount = 0;

                if (trekClient.m_fm.IsConnected())
                {
                    trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
                    BEGIN_PFM_CREATE(trekClient.m_fm, pfm, C, SUICIDE)
                    END_PFM_CREATE
                }
                else
                    trekClient.KillShipEvent(Time::Now(), trekClient.GetShip(), NULL, 1.0f, trekClient.GetShip()->GetPosition(), Vector::GetZero());
            }
        }
        else
        {
            m_suicideCount = 0;
        }
    }

    void    RejectQueuedCommand(bool    bClear = true, bool bNegative = false)
    {
        if (trekClient.GetLastMoneyRequest() != 0)
        {
            trekClient.SetLastMoneyRequest(0);

            IshipIGC*   pshipSender = trekClient.GetLastSender();
            if (pshipSender)
            {
                if (bNegative)
                {
                    if (pshipSender != trekClient.GetShip())
                    {
                        trekClient.SendChat(trekClient.GetShip(), CHAT_INDIVIDUAL, pshipSender->GetObjectID(),
                                            voNegativeSound, "Negative.");
                    }
                }
                trekClient.SetLastSender(NULL);
            }
        }
        else if (trekClient.GetShip()->GetCommandID(c_cmdQueued) != c_cidNone)
        {
            if (bClear)
                trekClient.GetShip()->SetCommand(c_cmdQueued, NULL, c_cidNone);

            IshipIGC*   pshipSender = trekClient.GetLastSender();
            if (pshipSender)
            {
                if (bNegative)
                {
                    if (pshipSender != trekClient.GetShip())
                    {
                        trekClient.SendChat(trekClient.GetShip(), CHAT_INDIVIDUAL, pshipSender->GetObjectID(),
                                            voNegativeSound, "Negative.");
                    }
                }
                trekClient.SetLastSender(NULL);
            }
        }

        m_timeRejectQueuedCommand = trekClient.m_now + (3600.0f * 24.0f * 20.0f);   //20 days in the future
    }


    void    AcceptQueuedCommand(bool    bExecute)
    {
        IshipIGC*   pshipSender = trekClient.GetLastSender();

        Money   request = trekClient.GetLastMoneyRequest();
        if (request != 0)
        {
            if (pshipSender && (pshipSender != trekClient.GetShip()))
            {
                Money   m = trekClient.GetMoney();
                if (request > m)
                    request = m;

                if (request > 0)
                {
                    PlayerInfo* pplayerSender = trekClient.FindPlayer(pshipSender->GetObjectID());
                    if (pplayerSender)
                        trekClient.DonateMoney(pplayerSender, request);
                }

                trekClient.SetLastMoneyRequest(0);
            }
        }
        else
        {
            CommandID   cid = trekClient.GetShip()->GetCommandID(c_cmdQueued);
            if (cid != c_cidNone)
            {
                ImodelIGC*  pmodel = trekClient.GetShip()->GetCommandTarget(c_cmdQueued);
                if (pmodel && trekClient.GetShip()->LegalCommand(cid, pmodel))
                {
                    trekClient.PlaySoundEffect(acceptCommandSound);
                    if (cid == c_cidJoin)
                    {
                        if (pmodel->GetObjectType() == OT_ship)
                            trekClient.SetWing(((IshipIGC*)pmodel)->GetWingID());
                    }
                    else
                    {
                        if ((cid == c_cidPickup) &&
                            (pmodel->GetObjectType() == OT_ship) &&
                            trekClient.GetShip()->GetBaseHullType()->HasCapability(c_habmRescue))
                        {
                            //Tell the other person to pick me up as well
                            trekClient.SendChat(trekClient.GetShip(),
                                                CHAT_INDIVIDUAL,
                                                pmodel->GetObjectID(),
                                                NA,
                                                NULL,
                                                c_cidPickup,
                                                OT_ship,
                                                trekClient.GetShipID(),
                                                trekClient.GetShip());
                        }

                        SetTarget(pmodel, cid);
                        SetAccepted(pmodel, cid);
                        m_bOrderTaken = true;

                        if (bExecute &&
                            (trekClient.GetShip()->GetStation() == NULL) &&
                            (trekClient.GetShip()->GetParentShip() == NULL) &&
                            trekClient.GetCluster(trekClient.GetShip(), pmodel))
                        {
                            trekClient.SetAutoPilot(true);
                            trekClient.bInitTrekJoyStick = true;
                            trekClient.PlaySoundEffect(salAutopilotEngageSound);
                        }
                    }

                    trekClient.GetShip()->SetCommand(c_cmdQueued, NULL, c_cidNone);
                }
            }
        }


        if (pshipSender)
        {
            if (pshipSender != trekClient.GetShip())
                trekClient.SendChat(trekClient.GetShip(), CHAT_INDIVIDUAL, pshipSender->GetObjectID(),
                                    voAffirmativeSound, "Affirmative.");
            trekClient.SetLastSender(NULL);
        }

        m_timeRejectQueuedCommand = trekClient.m_now + (3600.0f * 24.0f * 20.0f);   //20 days in the future
    }

    void    SetQueuedCommand(IshipIGC*  pshipSender,
                             CommandID  cid,
                             ImodelIGC* pmodelTarget)
    {
        if (pshipSender != trekClient.GetLastSender())
            RejectQueuedCommand();

        if (!Training::IsTraining ())
            m_timeRejectQueuedCommand = trekClient.m_now + c_dtRejectQueuedCommand;

        trekClient.SetLastSender(pshipSender);
        trekClient.SetLastMoneyRequest(0);
        trekClient.GetShip()->SetCommand(c_cmdQueued, pmodelTarget, cid);
    }

    void    SetQueuedCommand(IshipIGC*  pshipSender,
                             Money      money,
                             HullID     hid)
    {
        if (pshipSender != trekClient.GetLastSender())
            RejectQueuedCommand();

        m_timeRejectQueuedCommand = trekClient.m_now + c_dtRejectQueuedCommand;

        trekClient.SetLastSender(pshipSender);
        trekClient.SetLastMoneyRequest(money);
        trekClient.GetShip()->SetCommand(c_cmdQueued, NULL, c_cidNone);

        if ((pshipSender != trekClient.GetShip()) && GetWindow()->GetConsoleImage())
        {
            static const ZString c_str1(" has requested $");
            static const ZString c_str2(" to buy a ");
			static const ZString c_str3("  Press the [Insert] key to approve it.");

            assert (pshipSender);
            IhullTypeIGC*   pht = trekClient.m_pCoreIGC->GetHullType(hid);
            assert (pht);

            trekClient.PostText(true, "%s",
                                (const char*)((pshipSender->GetName() + c_str1) +
                                              (ZString(money) + c_str2) +
                                              (pht->GetName() + c_str3)));
        }
    }

    TRef<ChatListPane> m_pchatListPane;

    void SetChatListPane(ChatListPane* pchatListPane)
    {
        // the game behind the game setup can change its screen, as when the ship docks
        if (IsGameSetupOpen() && !m_bMakingSetup)
            m_pchatListPaneBehindSetup = pchatListPane;
        else
            m_pchatListPane = pchatListPane;
    }

    // the game's own, whose size the player chooses, also while the game setup has another one up
    ChatListPane* GetGameChatListPane() const
    {
        return IsGameSetupOpen() ? m_pchatListPaneBehindSetup : m_pchatListPane;
    }

    void SetLobbyChatTarget(ChatTarget ct, ObjectID recip = NA)
    {
        m_ctLobbyChat = ct;
	//#8 Imago 7/10 added recip
		m_ctLobbyChatRecip = recip; 
    }
    ObjectID GetLobbyChatRecip()
    {
        return m_ctLobbyChatRecip;
    }
	//

    ChatTarget GetLobbyChatTarget()
    {
        return m_ctLobbyChat;
    }


    float MapJoystick(float value)
    {
        if (value > g_fJoystickDeadZone)
            value = (value - g_fJoystickDeadZone) / g_fInverseJoystickDeadZone;
        else if (value < -g_fJoystickDeadZone)
            value = (value + g_fJoystickDeadZone) / g_fInverseJoystickDeadZone;
        else
            value = 0.0f;

        if (!m_bLinearControls)
            value *= fabsf (value);

        return value;
    }

    void SwitchToJoyThrottle(void)
    {
        if (m_ptrekInput->IsAxisValid(3))
        {
            trekClient.joyThrottle = true;
        }
        else
        {
            // if the ship is currently thrusting in the same direction as the ship orientation (not actively slowing down)
            if (trekClient.GetShip()->GetEngineVector() * trekClient.GetShip()->GetOrientation().GetForward() > 0)
            {
                trekClient.trekThrottle = 1.0f;
            }
            else
            {
                trekClient.trekThrottle = -1.0f;
            }
        }
    }

    bool SenseJoystick(JoystickResults* js, bool bInternalCamera, bool bReadKeyboard, bool &bHandleThrottle) //Spunky #76
    {
        bool bThrottleChange = false;

        //
        // Read the joystick
        //

        if (m_pjoystickImage->GetJoystickEnabled()) {
            js->controls.jsValues[c_axisYaw  ] = m_pjoystickImage->GetValue(0)->GetValue();
            js->controls.jsValues[c_axisPitch] = m_pjoystickImage->GetValue(1)->GetValue();
            js->controls.jsValues[c_axisRoll ] = 0;
        } else {
            if (m_ptrekInput->IsTrekKeyDown(TK_RollModifier, bReadKeyboard)) {
                js->controls.jsValues[c_axisYaw ] = 0;
                js->controls.jsValues[c_axisRoll] = MapJoystick(m_ptrekInput->GetAxis(0));
            } else {
                js->controls.jsValues[c_axisYaw ] = MapJoystick(m_ptrekInput->GetAxis(0));
                js->controls.jsValues[c_axisRoll] = MapJoystick(m_ptrekInput->GetAxis(2));
            }

            js->controls.jsValues[c_axisPitch   ] =  MapJoystick(m_ptrekInput->GetAxis(1));
        }

        js->controls.jsValues[c_axisThrottle] = -m_ptrekInput->GetAxis(3);
        js->hat                               =  m_ptrekInput->GetAxis(4) * pi;

        //
        // Flip the y axis if requested
        //

        if (m_bFlipY) {
            js->controls.jsValues[c_axisPitch] = -js->controls.jsValues[c_axisPitch];
        }

        //
        // If the throttle system needs to be initialized, we do that. Otherwise, if the joystick
        // throttle has changed significantly, then we start using the joystick throttle.
        //

        if (trekClient.bInitTrekThrottle)
        {
            // see Training::StartMission for initialization of trekClient.trekThrottle
            // it is 1.0f for on-line play, and -1.0f for off-line.
            trekClient.joyThrottle = false;
            trekClient.fOldJoyThrottle = js->controls.jsValues[c_axisThrottle];
            trekClient.bInitTrekThrottle = false;
        }
        else if (fabs(js->controls.jsValues[c_axisThrottle] - trekClient.fOldJoyThrottle) > g_fJoystickDeadZone)
        {
            bThrottleChange = true;
            trekClient.joyThrottle = true;
        }

        //
        // Read buttons and keyboard
        //

        bool newButton1 = m_ptrekInput->IsTrekKeyDown(TK_FireWeapon , bReadKeyboard);
        bool newButton2 = m_ptrekInput->IsTrekKeyDown(TK_FireMissile, bReadKeyboard);
        bool newButton3 = m_ptrekInput->IsTrekKeyDown(TK_FireBooster, bReadKeyboard);
        //bool newButton4 = m_ptrekInput->GetButton(3); // !!! was next weapon
        //bool newButton5 = m_ptrekInput->GetButton(4); // !!! was vector lock
        bool newButton6 = m_ptrekInput->IsTrekKeyDown(TK_MatchSpeed , bReadKeyboard);

        if (bInternalCamera)
        {
            // roll left/right

            if (IsShipKeyDown(TK_RollRight, LookKey::Turn, bReadKeyboard)) {
                js->controls.jsValues[c_axisRoll] = -1.0f;
            } else if (IsShipKeyDown(TK_RollLeft, LookKey::Turn, bReadKeyboard)) {
                js->controls.jsValues[c_axisRoll] = 1.0f;
            }

            // yaw left/right

            if (m_ptrekInput->IsTrekKeyDown(TK_RollModifier, bReadKeyboard)) {
                if (IsShipKeyDown(TK_YawRight, LookKey::Turn, bReadKeyboard)) {
                    js->controls.jsValues[c_axisRoll] = -1.0f;
                } else if (IsShipKeyDown(TK_YawLeft, LookKey::Turn, bReadKeyboard)) {
                    js->controls.jsValues[c_axisRoll] = 1.0f;
                }
            } else {
                if (IsShipKeyDown(TK_YawRight, LookKey::Turn, bReadKeyboard)) {
                    js->controls.jsValues[c_axisYaw] = -1.0f;
                } else if (IsShipKeyDown(TK_YawLeft, LookKey::Turn, bReadKeyboard)) {
                    js->controls.jsValues[c_axisYaw] = 1.0f;
                }
            }

            // up/down == pitch

            if (IsShipKeyDown(TK_PitchDown, LookKey::Turn, bReadKeyboard)) {
                js->controls.jsValues[c_axisPitch] = -1.0f;
            } else if (IsShipKeyDown(TK_PitchUp, LookKey::Turn, bReadKeyboard)) {
                js->controls.jsValues[c_axisPitch] = 1.0f;
            }

            if (bHandleThrottle && m_ptrekInput->IsTrekKeyDown(TK_ThrottleUp, bReadKeyboard)) //Spunky #76
            {
                trekClient.trekThrottle =
                      (trekClient.trekThrottle < 0.8f)
                    ? (trekClient.trekThrottle + 0.2f)
                    : 1.0f;
                trekClient.joyThrottle = false;
                bThrottleChange = true;
				bHandleThrottle=false;
            }
            else if (bHandleThrottle && m_ptrekInput->IsTrekKeyDown(TK_ThrottleDown, bReadKeyboard)) //Spunky #76
            {
                trekClient.trekThrottle =
                      (trekClient.trekThrottle > -0.8f)
                    ? (trekClient.trekThrottle - 0.2f)
                    : -1.0f;
                trekClient.joyThrottle = false;
                bThrottleChange = true;
				bHandleThrottle=false;
            }
        }

        if (m_ptrekInput->IsTrekKeyDown(TK_ThrottleZero, bReadKeyboard))
        {
            trekClient.trekThrottle = -1.0f;
            trekClient.joyThrottle = false;
            bThrottleChange = true;
        }
        else if (m_ptrekInput->IsTrekKeyDown(TK_Throttle33, bReadKeyboard))
        {
            trekClient.trekThrottle = -0.3f;
            trekClient.joyThrottle = false;
            bThrottleChange = true;
        }
        else if (m_ptrekInput->IsTrekKeyDown(TK_Throttle66, bReadKeyboard))
        {
            trekClient.trekThrottle = 0.3f;
            trekClient.joyThrottle = false;
            bThrottleChange = true;
        }
        else if (m_ptrekInput->IsTrekKeyDown(TK_ThrottleFull, bReadKeyboard))
        {
            trekClient.trekThrottle = 1.0f;
            trekClient.joyThrottle = false;
            bThrottleChange = true;
        }

        //
        // Handle match speed
        //

        if (newButton6)
        {
            ImodelIGC* pmodel = GetCurrentTarget();
            if (pmodel)
            {
                trekClient.trekThrottle = GetThrottle(pmodel);
                trekClient.joyThrottle = false;
                bThrottleChange = true;
            }
        }

        if (trekClient.joyThrottle)
        {
            trekClient.fOldJoyThrottle = js->controls.jsValues[c_axisThrottle];
        }
        else
        {
            js->controls.jsValues[c_axisThrottle] = trekClient.trekThrottle;
        }

        // Process joystick buttons, keeping track of whether the button has changed
        // since the last poll.

        static bool oldButton1 = false;
        static bool oldButton2 = false;
        static bool oldButton3 = false;
        //static bool oldButton4 = false;
        //static bool oldButton5 = false;
        static bool oldButton6 = false;


        js->button1 = (newButton1 ? buttonDown : 0x00) | (newButton1 != oldButton1 ? buttonChanged : 0x00);
        js->button2 = (newButton2 ? buttonDown : 0x00) | (newButton2 != oldButton2 ? buttonChanged : 0x00);
        js->button3 = (newButton3 ? buttonDown : 0x00) | (newButton3 != oldButton3 ? buttonChanged : 0x00);
        //!!!js->button4 = (newButton4 ? buttonDown : 0x00) | (newButton4 != oldButton4 ? buttonChanged : 0x00);
        //!!!js->button5 = (newButton5 ? buttonDown : 0x00) | (newButton5 != oldButton5 ? buttonChanged : 0x00);
        js->button4 = 0;
        js->button5 = 0;
        js->button6 = (newButton6 ? buttonDown : 0x00) | (newButton6 != oldButton6 ? buttonChanged : 0x00);

        oldButton1 = newButton1;
        oldButton2 = newButton2;
        oldButton3 = newButton3;
        //oldButton4 = newButton4;
        //oldButton5 = newButton5;
        oldButton6 = newButton6;

        return bThrottleChange;
    }

    HRESULT HandleMsg(FEDMESSAGE* pfm, Time lastUpdate, Time now)
    {
        HRESULT hr = S_OK;  //handled by default

        switch(pfm->fmid)
        {
            case FM_S_LOGONACK:
            {
                CASTPFM(pfmLogonAck, S, LOGONACK, pfm);

                if (!pfmLogonAck->fValidated)
                    hr = S_FALSE; // don't do anything mission control will handle
            }
            break;

            case FM_S_GAME_OVER:
            {
                CASTPFM(pfmGameOver, S, GAME_OVER, pfm);
                trekClient.SetGameoverInfo(pfmGameOver);

                if (trekClient.GetSideID() != SIDE_TEAMLOBBY)
                    screen(ScreenIDGameOverScreen);
                else if (ReturnsToWaitingRoom()) // they were watching from the team screen, so there are no results to show
                    AskForWaitingRoom();
            }
            break;

            case FM_S_GAME_RESTART:
            {
                // The map is gone, so the flying screen goes too. OnEnterMission opens a new one.
                if (trekClient.GetSideID() != SIDE_TEAMLOBBY)
                    screen(ScreenIDGameStarting);
                LocalTest::Step("restarted");
            }
            break;

            case FM_S_READY_CHECK:
            {
                CASTPFM(pfmReadyCheck, S, READY_CHECK, pfm);
                if (pfmReadyCheck->secondsLeft >= 0.0f)
                    trekClient.PlaySoundEffect(countdownStartingSound);
            }
            break;

            case FM_CS_SETUP_UNSAVED:
                TellUnsavedSetup(true);
                break;

            case FM_S_GAME_OVER_PLAYERS:
            {
                CASTPFM(pfmGameoverPlayers, S, GAME_OVER_PLAYERS, pfm);
                int nCount = pfmGameoverPlayers->cbrgPlayerInfo / sizeof(PlayerEndgameInfo);
                PlayerEndgameInfo* vPlayerEndgameInfo
                    = (PlayerEndgameInfo*)FM_VAR_REF(pfmGameoverPlayers, rgPlayerInfo);
                trekClient.AddGameoverPlayers(vPlayerEndgameInfo, nCount);
            }
            break;

            case FM_S_ICQ_CHAT_ACK:
            {
                CASTPFM(pfmICQChat, S, ICQ_CHAT_ACK, pfm);
                __try
                {
                  static bool fICQInit = false;
                  if (!fICQInit)
                  {
                    //ICQAPICall_SetLicenseKey("Microsoft", "hankukkk", "EDB699A39FE5BAE8");
                    fICQInit = true;
                  }
                  //ICQAPICall_SendMessage(pfmICQChat->icqid, FM_VAR_REF(pfmICQChat, Message));
                  //ICQAPICall_SendExternal(pfmICQChat->icqid, "", FM_VAR_REF(pfmICQChat, Message), true);
                }
                __except(DelayLoadDllExceptionFilter(GetExceptionInformation()))
                {
                  // nothing to do here
                }
            }
            break;

			// w0dk4 player-pings feature
			case FM_S_PINGDATA:
			{
				CASTPFM(pfmPingData, S, PINGDATA, pfm);
				if(pfmPingData->shipID != -1){
					PlayerInfo* playerInfo = trekClient.FindPlayer(pfmPingData->shipID);
					if(playerInfo)
						playerInfo->SetConnectionData(pfmPingData->ping,pfmPingData->loss);

				} else {
					if (pfmPingData->ping == 1)
						TrekWindowImpl::ShowPlayerPings();
				}
			}
			break;

            case FM_S_TREASURE_SETS:
            {
                // NYI
            }
            break;

            default:
            {
                hr = S_FALSE;
            }
        }

        return hr;
    }

    void TerminateModelEvent(ImodelIGC* model)
    {
        ObjectType    type = model->GetObjectType();
        if (type == OT_ship)
        {
            //A ship died ... do we need to do anything special?
            if (model == trekClient.GetShip())
            {
                //m_pconsoleImage->SetConsoleMode(c_cmNone);
            }
        }
    }


    void OnDelPlayer(MissionInfo* pMissionInfo, SideID sideID, PlayerInfo* pPlayerInfo, QuitSideReason reason, const char* szMessageParam)
    {
        if (pPlayerInfo->ShipID() == trekClient.GetShipID() && trekClient.GetSideID() == SIDE_TEAMLOBBY)
        {
            m_nLastCountdown = c_nCountdownMax;
        }
    }

    #include "matchcountdown.inl"

    void OnChatMessageChange()
    {
        this->ChangeChatMessage();
    }

    virtual bool OnOK(int result)
    {
        assert(result == IDOK);
        return false;
    }

    //
    // VT functions.
    //

    VOID VTSetText(LPSTR szFormat, ...)
    {
        TCHAR szText[1024];
        va_list vaList;
        INT cchText;

        if (NULL != m_hwndVTEdit)
        {
            cchText = sprintf(szText, "Version=%d,", ++m_cVTVersion);
            va_start(vaList, szFormat);
            vsprintf(szText + cchText, szFormat, vaList);
            va_end(vaList);

            ::SetWindowText(m_hwndVTEdit, szText);
        }
    }

    void  SoundEngineUpdate (void)
    {
        ZSucceeded(m_pSoundEngine->Update ());
    }

    TRef<ISoundInstance>  StartSound(ISoundTemplate* ptemplate, ISoundPositionSource* psource = NULL)
    {
        if (ptemplate)
        {
            TRef<ISoundInstance> pSoundInstance;

            if (ZSucceeded(ptemplate->CreateSound(pSoundInstance, m_pSoundEngine->GetBufferSource(), psource)))
            {
                return pSoundInstance;
            }
        }

        {
            // may avoid some art crashes in retail builds
            return NULL;
        }
    };

    TRef<ISoundInstance>  StartSound(SoundID soundId, ISoundPositionSource* psource = NULL)
    {
        if (soundId < 0 || soundId >= m_vSoundMap.GetCount())
        {
            // may avoid some art crashes in retail builds
            ZAssert(false);
            return NULL;
        }

        return StartSound(m_vSoundMap[soundId], psource);
    };

    void      StartLockDown(const ZString& strReason)
    {
        ZAssert(m_pmessageBoxLockdown == NULL || trekClient.IsLockedDown());

        if (m_pmessageBoxLockdown)
            GetPopupContainer()->ClosePopup(m_pmessageBoxLockdown);
        m_pmessageBoxLockdown = NULL;

        // the live base has a line for it, and opens this box itself if it takes long
        if (IsShowingLiveBase() && LiveBaseReader::IsMovingQuietly())
            return;

        // not over the briefing, which any key or click closes, and not over "Match starting", which waits for it (UpdateLaunchCover)
        if ((GetViewMode() != vmOverride) && (GetViewMode() != vmUI) && !IsBriefingOpen() && !m_bWaitsForHangar)
        {
            m_pmessageBoxLockdown = CreateMessageBox(strReason, NULL, false, false, 1.0f);
            GetWindow()->SetWaitCursor();
            GetPopupContainer()->OpenPopup(m_pmessageBoxLockdown, false);
        }
    }

    void      EndLockDown()
    {
        if (!trekClient.IsLockedDown())
        {
            if (m_pmessageBoxLockdown) // closing NULL would close every popup
                GetPopupContainer()->ClosePopup(m_pmessageBoxLockdown);
            GetWindow()->RestoreCursor();
            m_pmessageBoxLockdown = NULL;
        }
    }
};

TrekWindowImpl::ShipWinConditionInfo           TrekWindowImpl::s_shipWinConditionInfo;
TrekWindowImpl::DeathMatchWinConditionInfo     TrekWindowImpl::s_deathMatchWinConditionInfo;
TrekWindowImpl::DeathMatchShipWinConditionInfo TrekWindowImpl::s_deathMatchShipWinConditionInfo;
TrekWindowImpl::ConquestWinConditionInfo       TrekWindowImpl::s_conquestWinConditionInfo;
TrekWindowImpl::TerritoryWinConditionInfo      TrekWindowImpl::s_territoryWinConditionInfo;
TrekWindowImpl::ProsperityWinConditionInfo     TrekWindowImpl::s_prosperityWinConditionInfo;
TrekWindowImpl::ArtifactsWinConditionInfo      TrekWindowImpl::s_artifactsWinConditionInfo;
TrekWindowImpl::FlagsWinConditionInfo          TrekWindowImpl::s_flagsWinConditionInfo;

float UpdateLiveDoorSpace(float doors)
{
    TrekWindowImpl* window = static_cast<TrekWindowImpl*>(GetWindow());
    window->m_liveDoorSpace = doors;
    return window->m_shareLivePanel;
}

TRef<TrekWindow> TrekWindow::Create(
    EffectApp*     papp,
    const ZString& strCommandLine,
// BUILD_DX9
	const ZString& strArtPath,					// Added for DX9 build, due to reordered startup.
// BUILD_DX9
    bool           bMovies
) {
    return
        new TrekWindowImpl(
            papp,
            strCommandLine,
// BUILD_DX9
			strArtPath,
// BUILD_DX9
            bMovies
        );
}

// forward squad message to squad screen
void ForwardSquadMessage(FEDMESSAGE *pSquadMessage);

void WinTrekClient::ForwardSquadMessage(FEDMESSAGE * pSquadMessage)
{
    ::ForwardSquadMessage(pSquadMessage);
}

// forward CharacterInfo message to CharacterInfo screen
void ForwardCharInfoMessage(FEDMESSAGE *pCharInfoMessage);

void WinTrekClient::ForwardCharInfoMessage(FEDMESSAGE * pCharInfoMessage)
{
    ::ForwardCharInfoMessage(pCharInfoMessage);
}

// forward LeaderBoard message to the LeaderBoard screen
void ForwardLeaderBoardMessage(FEDMESSAGE *pCharInfoMessage);

void WinTrekClient::ForwardLeaderBoardMessage(FEDMESSAGE * pLeaderBoardMessage)
{
    ::ForwardLeaderBoardMessage(pLeaderBoardMessage);
}

