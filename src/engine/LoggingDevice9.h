#pragma once

#include <d3d9.h>

#include <memory>
#include <string>

//////////////////////////////////////////////////////////////////////////////
//
// A stand-in for the Direct3D 9 device that passes every call on unchanged and writes it to a log.
//
// The game uses it only with the launch option -d3dlog <file> (see CD3DDevice9::LogCallsTo). Without the option none of this
// runs, and the game has the real device.
//
// Two runs that make the same calls give the same log. Objects have numbered names in the order they were made (texture12), never
// addresses. There are no times. What a buffer or picture holds is logged as a hash. The free texture memory and the screen's
// scan line, which change by themselves, are only named.
//
// With every = 60, one frame in 60 is logged call by call. What the others need to be understood is always logged: making,
// filling and releasing pictures and buffers (not the vertices that are only for one frame), device resets, and each
// combination of settings that something was drawn with for the first time. A frame ends with Present.
//
// Below each draw is a line with everything it was drawn with:
//     states, samplers, constants     hashes; a line of their own names the values the first time
//     target0, depth                  name[format size smoothing]
//     viewport, scissor
//     stage0                          the picture: name[format size what it holds], for each stage that has one
//     world, view, projection, material, lights
//     stream0, indices                what the vertices and corners used hold, not where they are
//     from                            where they are. DeviceLogReport.h leaves it out when it compares two frames.
//
// Only what the game uses is wrapped: the device, 2D textures, surfaces, and vertex and index buffers. Cube and volume textures,
// swap chains, state blocks, vertex declarations, shaders and queries are passed on as they are. The game makes none of them. If it
// ever does, the log says "not wrapped", as calls made on them are missing and their GetDevice returns the real device.
//
// The stand-in reads what was written to a buffer or picture just before it is unlocked. Bytes that the game locked but
// didn't write can differ between runs. It keeps a copy of all buffers, so the game needs more memory with a log.
//
// Direct3D is only used on the main thread here, and so is this.
//
//////////////////////////////////////////////////////////////////////////////

class DeviceLogOutput {
public:
    virtual ~DeviceLogOutput() {}
    virtual void Write(const std::string& strLine) = 0;     // without the line end
    virtual void Flush() {}
};

// Null if the file can't be written.
std::shared_ptr<DeviceLogOutput> CreateDeviceLogFile(const char* szFile);

// One log, which goes on if the game makes another device.
class DeviceLog {
public:
    DeviceLog(std::shared_ptr<DeviceLogOutput> poutput, unsigned int every);
    ~DeviceLog();

    // Takes over the caller's reference to the real device, and returns the stand-in with one reference. Its Release releases the
    // real device. The parameters are those the device was created with, as Direct3D filled them in.
    IDirect3DDevice9* Wrap(IDirect3DDevice9* pdevice, const D3DPRESENT_PARAMETERS& params);

    class Core;

private:
    std::shared_ptr<Core> m_pcore;      // the stand-ins keep it too
};
