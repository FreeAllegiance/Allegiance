#include "VideoSettingsDX9.h"

#include <commctrl.h>
#include <zassert.h>
#include <texturesize.h>

#include "BackendDX9.h"
#include "EngineSettings.h"
#include "GameScreen.h"
#include "LogFile.h"

int GetMaxRate(int index); //imago 7/27/09

namespace {
	// Lets go of what the cards said, however the choosing ends
	class Choosing
	{
	public:
		Choosing( CLogFile & log )	{ BackendDX9::Get()->StartChoosing( log ); }
		~Choosing()					{ BackendDX9::Get()->EndChoosing(); }
	};
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// PromptUserForVideoSettings()
// Picks suitable defaults, without asking. Pilots change them in the game. (Imago)
////////////////////////////////////////////////////////////////////////////////////////////////////
bool PromptUserForVideoSettings(bool bStartFullscreen, int iAdapter, HINSTANCE hInstance, PathString & szArtPath, TRef<UpdatingConfiguration> config, int iDefaultTextureSizeLevel )
{
	CLogFile logFile( "VideoSettings.log" );
	BackendDX9 * pBackend = BackendDX9::Get();

	ScreenSettings settings;
	settings.adapter = iAdapter;		// -adapter <n>
	settings.bWindowed = !bStartFullscreen;

    int x = config->GetIntValue("Graphics.ResolutionX", config->GetIntValue("CombatFullscreenXSize", 1366));
    int y = config->GetIntValue("Graphics.ResolutionY", config->GetIntValue("CombatFullscreenYSize", 768));

    g_DX9Settings.m_dwAA = config->GetBoolValue("Graphics.UseAntialiasing", config->GetBoolValue("UseAntialiasing", false)) ? 1 : 0;
    settings.bVSync = config->GetBoolValue("Graphics.UseVSync", config->GetBoolValue("UseVSync", false));

    const int iSavedTextureSizeLevel = config->GetIntValue("Graphics.MaxTextureSizeLevel", config->GetIntValue("MaxTextureSize", iDefaultTextureSizeLevel));
    const int iMaxTextureSize = GetTextureSizeLevel(iSavedTextureSizeLevel, iDefaultTextureSizeLevel);

    // BT - Disable MipMaps for now - Causes animated images (explosions) to not render correctly, and also a crash when restarting the training mission after ESC -> Q when running with -training switch
    const bool bAutoGenMipmaps = false;

	x = (x != 0) ? x : 800; y = (y != 0) ? y : 600; //in case Windows7 wrote 0's before this bug was caught

	Choosing choosing( logFile );
	ScreenChoices choices;

	// If the default device has no available modes, or the one asked for hasn't, can't run the game.
	if( !pBackend->GetChoices( 0, choices ) || ( iAdapter != 0 && !pBackend->GetChoices( iAdapter, choices ) ) )
	{
		logFile.OutputString( "Primary device has no modes that support Allegiance.\n" );
		MessageBox( NULL, "Primary device has no modes that support Allegiance.",
						"Error", MB_OK );
		return false;
	}

	//NYI multimon: zlib/window is causing issues, moving our window incorrectly when
	//the multimon layout is not Left to Right or Top to Bottom
	//	(i.e.  [1] [2] works fine,  [2] [1] does not
	//  [1]				[2]
	//	[2] works fine,	[1] does not)

	//NYI -monitor <n> for "Multi-Head" adapters

	// Find the optimal mode index using the highest, sane refresh rate 7/27/09 (Imago, Sgt_Baker)
	const ScreenMode first = choices.modes[0];
	g_DX9Settings.m_refreshrate = first.refreshRate;
	int iBestMode = 0;
	int maxrate = GetMaxRate(iAdapter);

	// It looks at as many modes as there are with the desktop's format, from the first on
	int iModeCount = 0;
	for( const ScreenMode & mode : choices.modes ) {
		if (mode.format == choices.desktopFormat)
			iModeCount++;
	}
	for( int i=0; i<iModeCount; i++ ) {
		const ScreenMode & mode = choices.modes[i];
		if (mode.format == first.format && x == (int)mode.width && y == (int)mode.height) {
			if ((int)mode.refreshRate >= g_DX9Settings.m_refreshrate && (int)mode.refreshRate <= maxrate)
				iBestMode = i;
		}
	}
	ZAssert(iModeCount != 0);
	//imago build the adapter res array for in-game switching
	std::vector<ScreenMode> sizes;
	pBackend->GetSizes( iAdapter, iBestMode, sizes );

    logFile.OutputStringV("\n\nFOUND RESOLUTIONS (MODE %i) (MAXRATE: %i):\n",iBestMode,maxrate);
	for (size_t i=0;i<sizes.size();i++) {
        logFile.OutputStringV("\t%i) %ix%i @ %i\n",(int)i,sizes[i].width,sizes[i].height,sizes[i].refreshRate);
		if ((int)sizes[i].width == x && (int)sizes[i].height == y)
			g_DX9Settings.m_refreshrate = sizes[i].refreshRate;
	}
    logFile.OutputStringV("CURRENT IN-GAME RESOLUTION: %ix%i @ %i\n",x,y,g_DX9Settings.m_refreshrate);

	//lets make extra sure we don't crash when we autoload AA settings
	//each step up is tried, and falls back to the one before
	const auto canSmooth = [&]( uint32_t samples ) { return pBackend->CanSmooth( iAdapter, first.format, settings.bWindowed, samples ); };
	if (g_DX9Settings.m_dwAA >= 1 && g_DX9Settings.m_dwAA < 4) // #113 7/10 Imago
		g_DX9Settings.m_dwAA = canSmooth( 2 ) ? 2 : 0;
	if (g_DX9Settings.m_dwAA >= 4)
		g_DX9Settings.m_dwAA = canSmooth( 4 ) ? 4 : 2;
	if (g_DX9Settings.m_dwAA >= 6)
		g_DX9Settings.m_dwAA = canSmooth( 6 ) ? 6 : 4;
	if (g_DX9Settings.m_dwAA >= 8)
		g_DX9Settings.m_dwAA = canSmooth( 8 ) ? 8 : 6;
	if (g_DX9Settings.m_dwAA >= 16)
		g_DX9Settings.m_dwAA = canSmooth( 16 ) ? 16 : 8;

	// Set the static setup params.
	settings.refreshRate = g_DX9Settings.m_refreshrate;
	settings.smoothing = g_DX9Settings.m_dwAA;
	if( !pBackend->PrepareStart( settings, iBestMode ) )
	{
		return false;
	}

	SetScreenSizes( sizes );
	SetStartTextures( iMaxTextureSize, bAutoGenMipmaps );

	// Data settings go into the engine settings object.
	g_DX9Settings.m_bVSync = settings.bVSync; //imago 7/18/09
	g_DX9Settings.m_iMaxTextureSize = iMaxTextureSize; //imago 7/18/09
	g_DX9Settings.m_bAutoGenMipmaps = bAutoGenMipmaps; //imago 7/18/09
	return true;			// Success.
}


////////////////////////////////////////////////////////////////////////////////////////////////////
// Messy bunch of globals...
HANDLE hPackThread = INVALID_HANDLE_VALUE;
HWND hProgressCtrl = NULL, hDialog = NULL;

////////////////////////////////////////////////////////////////////////////////////////////////////
// PackCreateCallback()
//
////////////////////////////////////////////////////////////////////////////////////////////////////
void PackCreateCallback( int iCurrentFileIndex, int iMaxFileIndex )
{
	if( ( iCurrentFileIndex == -1 ) &&
		( iMaxFileIndex == -1 ) )
	{
		SendMessage( hDialog, WM_COMMAND, MAKEWPARAM( IDOK, 0 ), 0 );
	}
	else
	{
		SendMessage( hProgressCtrl, PBM_SETRANGE, 0, (LPARAM) MAKELPARAM (0, iMaxFileIndex) );
		SendMessage( hProgressCtrl, PBM_SETPOS, iCurrentFileIndex, 0 );
	}
}

//Imago - 7/28/09 this function will return the adapter's Windows desktop refresh rate setting
				// used to set the maximum refresh rate and avoid any PnP issues (thanks Sgt_Baker)
int GetMaxRate(int index = 0)
{
    DISPLAY_DEVICE dd;
    dd.cb = sizeof(DISPLAY_DEVICE);

	if (!EnumDisplayDevices(NULL, index, &dd, 0))
    {
		debugf("1: EnumDisplayDevices failed:%d\n", GetLastError());
        return 60;
    }
 
    DISPLAY_DEVICE monitor;
    monitor.cb = sizeof(DISPLAY_DEVICE);
    if (!EnumDisplayDevices(dd.DeviceName, 0, &monitor, 0))
    {
		debugf("2: EnumDisplayDevices failed:%d\n", GetLastError());
		if (!EnumDisplayDevices(NULL, 0, &monitor, 0))	{
			debugf("22: EnumDisplayDevices failed:%d\n", GetLastError());
			return 60;
		}
	}
 
    DEVMODE dm = {};
    dm.dmSize = sizeof(DEVMODE);
 
    if (!EnumDisplaySettings(dd.DeviceName, ENUM_CURRENT_SETTINGS, &dm))
    {
		debugf("3: EnumDisplaySettings failed:%d\n", GetLastError());
        return 60;
    }
 
	debugf("Device string: %s\n", dd.DeviceString);
    debugf("Monitor ID: %s\n", monitor.DeviceID);
	debugf("Monitor name: %s\n", monitor.DeviceName);
	debugf("Monitor string: %s\n", monitor.DeviceString);
    debugf("Refresh rate, in hertz: %d\n", dm.dmDisplayFrequency);
    debugf("Color depth: %d\n", dm.dmBitsPerPel);
    debugf("Screen resolution, in pixels: %d x %d\n", 
        dm.dmPelsWidth, dm.dmPelsHeight);

	return dm.dmDisplayFrequency;
}


// BUILD_DX9


