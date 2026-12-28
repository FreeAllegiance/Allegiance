#include "FrameCapture.h"

#include <stdio.h>

#include "zlib.h"

bool SaveBackBuffer(IDirect3DDevice9* pdevice, const char* szFile, FrameCaptureResult& result)
{
    TRef<IDirect3DSurface9> pback, presolved, pcopy;
    D3DLOCKED_RECT rect;
    D3DSURFACE_DESC& desc = result.desc;
    HRESULT& hr = result.hr;
    const char*& szCall = result.szCall;
    bool bSaved = false;

    ZeroMemory(&desc, sizeof(desc));
    szCall = "GetBackBuffer";
    hr = pdevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pback);
    if (SUCCEEDED(hr)) {
        szCall = "GetDesc";
        hr = pback->GetDesc(&desc);
    }
    if (SUCCEEDED(hr)) {
        szCall = "CreateRenderTarget";
        hr = pdevice->CreateRenderTarget(desc.Width, desc.Height, desc.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &presolved, nullptr);
    }
    if (SUCCEEDED(hr)) {
        szCall = "StretchRect";     // without its antialiasing
        hr = pdevice->StretchRect(pback, nullptr, presolved, nullptr, D3DTEXF_NONE);
    }
    if (SUCCEEDED(hr)) {
        szCall = "CreateOffscreenPlainSurface";
        hr = pdevice->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &pcopy, nullptr);
    }
    if (SUCCEEDED(hr)) {
        szCall = "GetRenderTargetData";
        hr = pdevice->GetRenderTargetData(presolved, pcopy);
    }
    if (SUCCEEDED(hr)) {
        szCall = "the format";
        hr = desc.Format == D3DFMT_X8R8G8B8 || desc.Format == D3DFMT_A8R8G8B8 ? pcopy->LockRect(&rect, nullptr, D3DLOCK_READONLY) : E_FAIL;
    }
    if (SUCCEEDED(hr)) {
        szCall = "writing the file";
        BITMAPFILEHEADER file = {};
        BITMAPINFOHEADER info = {};
        info.biSize = sizeof(info);
        info.biWidth = desc.Width;
        info.biHeight = -(LONG)desc.Height;     // from the top
        info.biPlanes = 1;
        info.biBitCount = 32;
        file.bfType = 0x4D42;
        file.bfOffBits = sizeof(file) + sizeof(info);
        file.bfSize = file.bfOffBits + desc.Width * desc.Height * 4;
        FILE* pfile = nullptr;
        if (fopen_s(&pfile, szFile, "wb") == 0) {
            fwrite(&file, sizeof(file), 1, pfile);
            fwrite(&info, sizeof(info), 1, pfile);
            for (UINT y = 0; y < desc.Height; ++y)
                fwrite((const BYTE*)rect.pBits + y * rect.Pitch, 4, desc.Width, pfile);
            bSaved = ferror(pfile) == 0;
            bSaved = fclose(pfile) == 0 && bSaved;
        }
        pcopy->UnlockRect();
    }
    return bSaved;
}
