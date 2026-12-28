ADD_DEFINITIONS(-D__MODULE__="Engine" -D_ALLEGIANCE_PROD_)

IF(WIN32)
    ADD_DEFINITIONS(-DDIRECT3D_VERSION=0x0900 -DEnablePerformanceCounters)
ENDIF()

INCLUDE_DIRECTORIES(../Inc ../zlib ../Lib/AllegianceSecurity)

SET(Engine_SRC
    BackendDX9.cpp
    BackendDX9Screen.cpp
    BackendFake.cpp
    D3DDevice9.cpp
    DeviceLogReport.cpp
    DeviceModesDX9.cpp
    FrameCapture.cpp
    GameScreen.cpp
    HashTable.cpp
    ImageTransfer.cpp
    LogFile.cpp
    LoggingDevice9.cpp
    RasterD3D9.cpp
    VBIBManager.cpp
    VRAMManager.cpp
    VertexGenerator.cpp
    VideoSettingsDX9.cpp
    bounds.cpp
    bspgeo.cpp
    button.cpp
    CardTimer.cpp
    camera.cpp
    caption.cpp
    context.cpp
    controls.cpp
    dderror.cpp
    device3d.cpp
    DrawBatch.cpp
    dinput.cpp
    engine.cpp
    engineapp.cpp
    enginewindow.cpp
    font.cpp
    frameimage.cpp
    FrameTimes.cpp
    geometry.cpp
    image.cpp
    keyframe.cpp
    material.cpp
    mdl.cpp
    mdlbin.cpp
    menu.cpp
    MeshLimits.cpp
    modeler.cpp
    namespace.cpp
    pane.cpp
    paneimage.cpp
    pixelformat.cpp
    popup.cpp
    shrinkbatch.cpp
    surface.cpp
    toppane.cpp
    transform.cpp
    transform2.cpp
    value.cpp
    viewport.cpp
    xfile.cpp
   )

ADD_LIBRARY(Engine ${Engine_SRC})
SET_PROPERTY(TARGET Engine PROPERTY CXX_STANDARD 14)
