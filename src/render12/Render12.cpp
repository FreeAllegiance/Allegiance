#include "Render12.h"
#include "Memory.h"

#include <windows.h>
#include <d3d12.h>
#include <d3d12sdklayers.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

#include <cstdio>
#include <cstring>
#include <map>
#include <tuple>

// Compiled from shaders\flat.hlsl by the build; see Render12.vcxproj
#include "FlatVS.h"
#include "ColorPS.h"
#include "NearestPS.h"
#include "SmoothPS.h"
#include "LettersPS.h"

using Microsoft::WRL::ComPtr;

namespace render12 {

namespace {

const DXGI_FORMAT c_targetFormat = DXGI_FORMAT_B8G8R8A8_UNORM;
const UINT        c_maxTextures  = 256;
const UINT        c_maxTargets   = 64;

struct PerDraw
{
    float targetWidth, targetHeight;
    float positionShiftX, positionShiftY;
    float textureShiftU, textureShiftV;
};

// DirectX 12 is looked up when it is asked for, not linked, so a program with this library in it still starts where Windows has no
// DirectX 12.
FARPROC FindFunction(const wchar_t* dll, const char* name)
{
    const HMODULE module = LoadLibraryExW(dll, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    const FARPROC function = module ? GetProcAddress(module, name) : NULL;
    if (!function)
        throw Error(std::string("This Windows has no ") + name + ", so DirectX 12 can't start");
    return function;
}

std::string ToUtf8(const wchar_t* text)
{
    const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
    if (size <= 1)
        return std::string();
    std::string result(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, &result[0], size, NULL, NULL);
    result.resize(size - 1);
    return result;
}

D3D12_RESOURCE_DESC BufferDesc(UINT64 size)
{
    D3D12_RESOURCE_DESC desc = {};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = size;
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    return desc;
}

D3D12_RESOURCE_DESC PictureDesc(int width, int height, DXGI_FORMAT format, int samples, D3D12_RESOURCE_FLAGS flags)
{
    D3D12_RESOURCE_DESC desc = {};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = width;
    desc.Height = height;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = format;
    desc.SampleDesc.Count = samples;
    desc.Flags = flags;
    return desc;
}

class WarpRenderer : public Renderer
{
public:
    explicit WarpRenderer(const Options& options)
    {
        StartDevice(options);
        CreateQueue();
        CreateHeaps();
        CreateRootSignature();
        m_memory = options.plainMemory ? CreatePlainMemory(m_device.Get()) : CreatePooledMemory(m_device.Get(), m_adapter.Get());
        if (!m_memory)
            throw Error("The graphics memory allocator didn't start");
    }

    ~WarpRenderer()
    {
        if (m_event)
            CloseHandle(m_event);
    }

    Texture CreateTexture(int width, int height, const uint32_t* pixels) override
    {
        return AddTexture(width, height, DXGI_FORMAT_B8G8R8A8_UNORM, 4, pixels);
    }

    Texture CreateLetterSheet(int width, int height, const uint8_t* solidness) override
    {
        return AddTexture(width, height, DXGI_FORMAT_R8_UNORM, 1, solidness);
    }

    Target CreateTarget(int width, int height, int samples, uint32_t background) override
    {
        if (width <= 0 || height <= 0 || (samples != 1 && samples != 4))
            throw Error("A target needs a size, and 1 or 4 samples");
        if (m_targets.size() == c_maxTargets)
            throw Error("Too many targets");

        TargetData target;
        target.width = width;
        target.height = height;
        target.samples = samples;
        target.clear.Format = c_targetFormat;
        for (int i = 0; i < 4; i++)     // red, green, blue, alpha
            target.clear.Color[i] = ((background >> (i == 3 ? 24 : 16 - 8 * i)) & 0xff) / 255.0f;

        Check(m_memory->Create(D3D12_HEAP_TYPE_DEFAULT,
                               PictureDesc(width, height, c_targetFormat, samples, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET),
                               D3D12_RESOURCE_STATE_RENDER_TARGET, &target.clear, target.memory),
              "creating a target");
        target.view = m_targetViews->GetCPUDescriptorHandleForHeapStart();
        target.view.ptr += m_targets.size() * m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        m_device->CreateRenderTargetView(target.memory.resource.Get(), NULL, target.view);

        m_targets.push_back(target);
        Target result;
        result.index = (int)m_targets.size() - 1;
        Clear(result);      // its memory may hold anything
        return result;
    }

    void Clear(Target target) override
    {
        const TargetData& data = Find(target);
        m_list->ClearRenderTargetView(data.view, data.clear.Color, 0, NULL);
    }

    void Draw(Target target, const DrawSettings& settings, const std::vector<FlatVertex>& triangles) override
    {
        const TargetData& data = Find(target);
        if (triangles.empty() || triangles.size() % 3 != 0)
            throw Error("Draw needs whole triangles");

        PerDraw perDraw = {};
        perDraw.targetWidth = (float)data.width;
        perDraw.targetHeight = (float)data.height;
        if (settings.placement == Placement::Shifted)
            perDraw.positionShiftX = perDraw.positionShiftY = 0.5f;

        // Everything is set again for every draw, so nothing depends on what was drawn before
        m_list->SetGraphicsRootSignature(m_rootSignature.Get());
        ID3D12DescriptorHeap* heaps[] = { m_textureViews.Get() };
        m_list->SetDescriptorHeaps(1, heaps);
        m_list->SetPipelineState(FindPipeline(settings.fill, settings.blend, data.samples));
        if (settings.fill != Fill::Color)
        {
            if (settings.texture.index < 0 || settings.texture.index >= (int)m_textures.size())
                throw Error("Draw needs a texture");
            const TextureData& texture = m_textures[settings.texture.index];
            if (settings.placement == Placement::WholePixels)
            {
                perDraw.textureShiftU = -0.5f / texture.width;
                perDraw.textureShiftV = -0.5f / texture.height;
            }
            D3D12_GPU_DESCRIPTOR_HANDLE view = m_textureViews->GetGPUDescriptorHandleForHeapStart();
            view.ptr += (UINT64)settings.texture.index
                * m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            m_list->SetGraphicsRootDescriptorTable(1, view);
        }
        m_list->SetGraphicsRoot32BitConstants(0, sizeof(perDraw) / 4, &perDraw, 0);

        const D3D12_VIEWPORT viewport = { 0, 0, (float)data.width, (float)data.height, 0, 1 };
        const D3D12_RECT scissor = { 0, 0, data.width, data.height };
        m_list->RSSetViewports(1, &viewport);
        m_list->RSSetScissorRects(1, &scissor);
        m_list->OMSetRenderTargets(1, &data.view, FALSE, NULL);

        const UINT size = (UINT)(triangles.size() * sizeof(FlatVertex));
        D3D12_VERTEX_BUFFER_VIEW vertices = {};
        vertices.BufferLocation = Upload(triangles.data(), size)->GetGPUVirtualAddress();
        vertices.SizeInBytes = size;
        vertices.StrideInBytes = sizeof(FlatVertex);
        m_list->IASetVertexBuffers(0, 1, &vertices);
        m_list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_list->DrawInstanced((UINT)triangles.size(), 1, 0, 0);
    }

    void EndFrame() override
    {
        Check(m_list->Close(), "recording a frame");
        ID3D12CommandList* lists[] = { m_list.Get() };
        m_queue->ExecuteCommandLists(1, lists);
        Check(m_queue->Signal(m_fence.Get(), ++m_fenceValue), "sending a frame");
        Check(m_fence->SetEventOnCompletion(m_fenceValue, m_event), "waiting for a frame");
        WaitForSingleObject(m_event, INFINITE);     // a lost device also sets it
        Check(m_device->GetDeviceRemovedReason(), "drawing a frame");

        m_frameMemory.clear();
        Check(m_allocator->Reset(), "starting a frame");
        Check(m_list->Reset(m_allocator.Get(), NULL), "starting a frame");
    }

    Picture Read(Target target) override
    {
        TargetData& data = Find(target);
        ID3D12Resource* source = data.memory.resource.Get();

        if (data.samples > 1)
        {
            Allocation resolved;
            Check(m_memory->Create(D3D12_HEAP_TYPE_DEFAULT,
                                   PictureDesc(data.width, data.height, c_targetFormat, 1, D3D12_RESOURCE_FLAG_NONE),
                                   D3D12_RESOURCE_STATE_RESOLVE_DEST, NULL, resolved),
                  "smoothing a picture");
            Move(source, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_RESOLVE_SOURCE);
            m_list->ResolveSubresource(resolved.resource.Get(), 0, source, 0, c_targetFormat);
            Move(source, D3D12_RESOURCE_STATE_RESOLVE_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
            Move(resolved.resource.Get(), D3D12_RESOURCE_STATE_RESOLVE_DEST, D3D12_RESOURCE_STATE_COPY_SOURCE);
            source = resolved.resource.Get();
            m_frameMemory.push_back(resolved);
        }
        else
        {
            Move(source, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
        }

        D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout = {};
        UINT64 size = 0;
        const D3D12_RESOURCE_DESC desc = source->GetDesc();
        m_device->GetCopyableFootprints(&desc, 0, 1, 0, &layout, NULL, NULL, &size);
        Allocation copy;
        Check(m_memory->Create(D3D12_HEAP_TYPE_READBACK, BufferDesc(size), D3D12_RESOURCE_STATE_COPY_DEST, NULL, copy),
              "reading a picture");
        CopyPicture(copy.resource.Get(), &layout, source, NULL);
        if (data.samples == 1)
            Move(source, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
        EndFrame();

        Picture picture;
        picture.width = data.width;
        picture.height = data.height;
        picture.pixels.resize((size_t)data.width * data.height);
        const D3D12_RANGE all = { 0, (SIZE_T)size };
        const D3D12_RANGE none = { 0, 0 };
        uint8_t* bytes = NULL;
        Check(copy.resource->Map(0, &all, (void**)&bytes), "reading a picture");
        for (int y = 0; y < data.height; y++)
            memcpy(&picture.pixels[(size_t)y * data.width], bytes + (size_t)y * layout.Footprint.RowPitch, (size_t)data.width * 4);
        copy.resource->Unmap(0, &none);
        return picture;
    }

    unsigned ReleaseAll() override
    {
        EndFrame();
        m_textures.clear();
        m_targets.clear();
        return m_memory->Count();
    }

    bool DebugLayerOn() const override { return m_messages != NULL; }

    std::vector<DebugMessage> TakeDebugMessages() override
    {
        std::vector<DebugMessage> result;
        if (!m_messages)
            return result;
        const UINT64 count = m_messages->GetNumStoredMessages();
        for (UINT64 i = 0; i < count; i++)
        {
            SIZE_T size = 0;
            m_messages->GetMessage(i, NULL, &size);
            std::vector<uint64_t> buffer(size / 8 + 1);
            D3D12_MESSAGE* message = (D3D12_MESSAGE*)buffer.data();
            if (FAILED(m_messages->GetMessage(i, message, &size)))
            {
                result.push_back(DebugMessage{ true, "A debug layer message couldn't be read" });
                continue;
            }
            if (message->Severity > D3D12_MESSAGE_SEVERITY_WARNING)
                continue;       // information only
            result.push_back(DebugMessage{ message->Severity < D3D12_MESSAGE_SEVERITY_WARNING,
                                           "#" + std::to_string((int)message->ID) + " " + message->pDescription });
        }
        if (m_messages->GetNumMessagesDiscardedByMessageCountLimit() != 0)
            result.push_back(DebugMessage{ true, "The debug layer had more messages than it could keep" });
        m_messages->ClearStoredMessages();
        return result;
    }

    std::string   CardName() const override { return ToUtf8(m_adapterDesc.Description); }
    bool          IsSoftware() const override { return (m_adapterDesc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0; }
    ID3D12Device* Device() const override { return m_device.Get(); }

    std::wstring WarpPath() const override
    {
        wchar_t path[1024] = {};
        const DWORD length = GetModuleFileNameW(m_warp, path, _countof(path));
        return std::wstring(path, length);
    }

private:
    struct TextureData
    {
        int        width, height;
        Allocation memory;
    };

    // Between calls a target is always ready to draw to, and a texture ready to draw with
    struct TargetData
    {
        int                         width, height, samples;
        D3D12_CLEAR_VALUE           clear = {};
        D3D12_CPU_DESCRIPTOR_HANDLE view;
        Allocation                  memory;
    };

    void Check(HRESULT hr, const char* doing)
    {
        if (SUCCEEDED(hr))
            return;
        char number[16];
        sprintf_s(number, "0x%08X", (unsigned)hr);
        std::string text = std::string("DirectX 12 failed while ") + doing + ": " + number;
        for (const DebugMessage& message : TakeDebugMessages())
            text += "\n" + message.text;
        throw Error(text);
    }

    void StartDevice(const Options& options)
    {
        // Microsoft's rule for its WARP package: load it by full path, from a folder below the program's, before DirectX starts
        if (!options.warpPath.empty())
        {
            m_warp = LoadLibraryExW(options.warpPath.c_str(), NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
            if (!m_warp)
                throw Error("WARP didn't load (Windows error " + std::to_string(GetLastError()) + "): " + ToUtf8(options.warpPath.c_str()));
        }

        if (options.debugLayer)
        {
            // Fails when Windows' optional Graphics Tools aren't installed; DebugLayerOn then says so
            ComPtr<ID3D12Debug> debug;
            const auto getDebugInterface = (PFN_D3D12_GET_DEBUG_INTERFACE)FindFunction(L"d3d12.dll", "D3D12GetDebugInterface");
            if (SUCCEEDED(getDebugInterface(IID_PPV_ARGS(&debug))))
            {
                debug->EnableDebugLayer();
                // Without this it can't see a texture drawn with before it is ready
                ComPtr<ID3D12Debug1> debug1;
                Check(debug.As(&debug1), "starting the debug layer");
                debug1->SetEnableGPUBasedValidation(TRUE);
            }
        }

        typedef HRESULT (WINAPI *PFNCreateFactory)(UINT, REFIID, void**);
        const auto createFactory = (PFNCreateFactory)FindFunction(L"dxgi.dll", "CreateDXGIFactory2");
        ComPtr<IDXGIFactory4> factory;
        Check(createFactory(0, IID_PPV_ARGS(&factory)), "starting");

        // Only ever WARP: the real cards are never listed
        Check(factory->EnumWarpAdapter(IID_PPV_ARGS(&m_adapter)), "finding WARP");
        Check(m_adapter->GetDesc1(&m_adapterDesc), "finding WARP");
        if (!IsSoftware())
            throw Error("Windows offered a real graphics card in place of WARP: " + CardName());

        const auto createDevice = (PFN_D3D12_CREATE_DEVICE)FindFunction(L"d3d12.dll", "D3D12CreateDevice");
        Check(createDevice(m_adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_device)), "starting WARP");
        if (!m_warp)
            m_warp = GetModuleHandleW(L"d3d10warp.dll");

        if (options.debugLayer && SUCCEEDED(m_device.As(&m_messages)))
            m_messages->ClearStoredMessages();
    }

    void CreateQueue()
    {
        D3D12_COMMAND_QUEUE_DESC desc = {};
        desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        Check(m_device->CreateCommandQueue(&desc, IID_PPV_ARGS(&m_queue)), "starting");
        Check(m_device->CreateCommandAllocator(desc.Type, IID_PPV_ARGS(&m_allocator)), "starting");
        Check(m_device->CreateCommandList(0, desc.Type, m_allocator.Get(), NULL, IID_PPV_ARGS(&m_list)), "starting");
        Check(m_device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_fence)), "starting");
        m_event = CreateEventW(NULL, FALSE, FALSE, NULL);
        if (!m_event)
            throw Error("Windows gave no event to wait on");
    }

    void CreateHeaps()
    {
        D3D12_DESCRIPTOR_HEAP_DESC desc = {};
        desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        desc.NumDescriptors = c_maxTextures;
        desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        Check(m_device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&m_textureViews)), "starting");
        desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        desc.NumDescriptors = c_maxTargets;
        desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
        Check(m_device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&m_targetViews)), "starting");
    }

    // What flat.hlsl's shaders are given: PerDraw, one texture, and the two ways to read it
    void CreateRootSignature()
    {
        D3D12_DESCRIPTOR_RANGE range = {};
        range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        range.NumDescriptors = 1;

        D3D12_ROOT_PARAMETER parameters[2] = {};
        parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        parameters[0].Constants.Num32BitValues = sizeof(PerDraw) / 4;
        parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
        parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        parameters[1].DescriptorTable.NumDescriptorRanges = 1;
        parameters[1].DescriptorTable.pDescriptorRanges = &range;
        parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        D3D12_STATIC_SAMPLER_DESC samplers[2] = {};
        for (UINT i = 0; i < 2; i++)
        {
            samplers[i].Filter = i == 0 ? D3D12_FILTER_MIN_MAG_MIP_POINT : D3D12_FILTER_MIN_MAG_MIP_LINEAR;
            samplers[i].AddressU = samplers[i].AddressV = samplers[i].AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
            samplers[i].ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
            samplers[i].MaxLOD = D3D12_FLOAT32_MAX;
            samplers[i].ShaderRegister = i;
            samplers[i].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        }

        D3D12_ROOT_SIGNATURE_DESC desc = {};
        desc.NumParameters = _countof(parameters);
        desc.pParameters = parameters;
        desc.NumStaticSamplers = _countof(samplers);
        desc.pStaticSamplers = samplers;
        desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

        const auto serialize = (PFN_D3D12_SERIALIZE_ROOT_SIGNATURE)FindFunction(L"d3d12.dll", "D3D12SerializeRootSignature");
        ComPtr<ID3DBlob> blob, error;
        Check(serialize(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &error), "describing the shaders");
        Check(m_device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&m_rootSignature)),
              "describing the shaders");
    }

    // DirectX 12 bundles most drawing settings into one object; each combination is made once
    ID3D12PipelineState* FindPipeline(Fill fill, Blend blend, int samples)
    {
        ComPtr<ID3D12PipelineState>& pipeline = m_pipelines[std::make_tuple(fill, blend, samples)];
        if (pipeline)
            return pipeline.Get();

        static const D3D12_INPUT_ELEMENT_DESC layout[] =
        {
            { "POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,  0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "COLOR",    0, DXGI_FORMAT_B8G8R8A8_UNORM,     0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 20, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        };
        static_assert(sizeof(FlatVertex) == 28, "The layout above must match FlatVertex");

        D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = {};
        desc.pRootSignature = m_rootSignature.Get();
        desc.VS = { g_FlatVS, sizeof(g_FlatVS) };
        switch (fill)
        {
            case Fill::Color:   desc.PS = { g_ColorPS,   sizeof(g_ColorPS) };   break;
            case Fill::Nearest: desc.PS = { g_NearestPS, sizeof(g_NearestPS) }; break;
            case Fill::Smooth:  desc.PS = { g_SmoothPS,  sizeof(g_SmoothPS) };  break;
            case Fill::Letters: desc.PS = { g_LettersPS, sizeof(g_LettersPS) }; break;
        }
        D3D12_RENDER_TARGET_BLEND_DESC& target = desc.BlendState.RenderTarget[0];
        target.BlendEnable = blend == Blend::SourceAlpha;
        // DirectX 9 blends alpha with the same factors as color
        target.SrcBlend = target.SrcBlendAlpha = D3D12_BLEND_SRC_ALPHA;
        target.DestBlend = target.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
        target.BlendOp = target.BlendOpAlpha = D3D12_BLEND_OP_ADD;
        target.LogicOp = D3D12_LOGIC_OP_NOOP;
        target.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        desc.SampleMask = UINT_MAX;
        desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        desc.RasterizerState.DepthClipEnable = TRUE;
        desc.RasterizerState.MultisampleEnable = samples > 1;
        desc.InputLayout = { layout, _countof(layout) };
        desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        desc.NumRenderTargets = 1;
        desc.RTVFormats[0] = c_targetFormat;
        desc.SampleDesc.Count = samples;
        Check(m_device->CreateGraphicsPipelineState(&desc, IID_PPV_ARGS(&pipeline)), "preparing a way to draw");
        return pipeline.Get();
    }

    // A buffer the card can read, kept until the frame is drawn
    ID3D12Resource* Upload(const void* data, UINT64 size)
    {
        Allocation memory;
        Check(m_memory->Create(D3D12_HEAP_TYPE_UPLOAD, BufferDesc(size), D3D12_RESOURCE_STATE_GENERIC_READ, NULL, memory), "uploading");
        void* bytes = NULL;
        const D3D12_RANGE none = { 0, 0 };
        Check(memory.resource->Map(0, &none, &bytes), "uploading");
        memcpy(bytes, data, (size_t)size);
        memory.resource->Unmap(0, NULL);
        m_frameMemory.push_back(memory);
        return memory.resource.Get();
    }

    Texture AddTexture(int width, int height, DXGI_FORMAT format, int bytesPerPixel, const void* pixels)
    {
        if (width <= 0 || height <= 0 || !pixels)
            throw Error("A texture needs a size and pixels");
        if (m_textures.size() == c_maxTextures)
            throw Error("Too many textures");

        TextureData texture;
        texture.width = width;
        texture.height = height;
        const D3D12_RESOURCE_DESC desc = PictureDesc(width, height, format, 1, D3D12_RESOURCE_FLAG_NONE);
        Check(m_memory->Create(D3D12_HEAP_TYPE_DEFAULT, desc, D3D12_RESOURCE_STATE_COPY_DEST, NULL, texture.memory), "creating a texture");

        // Rows are spaced out to what the card asks for
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout = {};
        UINT64 size = 0;
        m_device->GetCopyableFootprints(&desc, 0, 1, 0, &layout, NULL, NULL, &size);
        std::vector<uint8_t> spaced((size_t)size);
        for (int y = 0; y < height; y++)
            memcpy(&spaced[(size_t)y * layout.Footprint.RowPitch], (const uint8_t*)pixels + (size_t)y * width * bytesPerPixel,
                   (size_t)width * bytesPerPixel);
        CopyPicture(texture.memory.resource.Get(), NULL, Upload(spaced.data(), size), &layout);
        Move(texture.memory.resource.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);

        D3D12_CPU_DESCRIPTOR_HANDLE view = m_textureViews->GetCPUDescriptorHandleForHeapStart();
        view.ptr += m_textures.size() * m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        m_device->CreateShaderResourceView(texture.memory.resource.Get(), NULL, view);

        m_textures.push_back(texture);
        Texture result;
        result.index = (int)m_textures.size() - 1;
        return result;
    }

    // A side with a layout is a buffer; one without is a texture
    void CopyPicture(ID3D12Resource* to, const D3D12_PLACED_SUBRESOURCE_FOOTPRINT* toLayout,
                     ID3D12Resource* from, const D3D12_PLACED_SUBRESOURCE_FOOTPRINT* fromLayout)
    {
        const D3D12_TEXTURE_COPY_LOCATION destination = Location(to, toLayout);
        const D3D12_TEXTURE_COPY_LOCATION source = Location(from, fromLayout);
        m_list->CopyTextureRegion(&destination, 0, 0, 0, &source, NULL);
    }

    static D3D12_TEXTURE_COPY_LOCATION Location(ID3D12Resource* resource, const D3D12_PLACED_SUBRESOURCE_FOOTPRINT* layout)
    {
        D3D12_TEXTURE_COPY_LOCATION location = {};
        location.pResource = resource;
        location.Type = layout ? D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT : D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        if (layout)
            location.PlacedFootprint = *layout;
        return location;
    }

    void Move(ID3D12Resource* resource, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to)
    {
        D3D12_RESOURCE_BARRIER barrier = {};
        barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition.pResource = resource;
        barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        barrier.Transition.StateBefore = from;
        barrier.Transition.StateAfter = to;
        m_list->ResourceBarrier(1, &barrier);
    }

    TargetData& Find(Target target)
    {
        if (target.index < 0 || target.index >= (int)m_targets.size())
            throw Error("There is no such target");
        return m_targets[target.index];
    }

    HMODULE                             m_warp = NULL;      // never unloaded: DirectX keeps using it
    ComPtr<IDXGIAdapter1>               m_adapter;
    DXGI_ADAPTER_DESC1                  m_adapterDesc = {};
    ComPtr<ID3D12Device>                m_device;
    ComPtr<ID3D12InfoQueue>             m_messages;
    std::unique_ptr<Memory>             m_memory;
    ComPtr<ID3D12CommandQueue>          m_queue;
    ComPtr<ID3D12CommandAllocator>      m_allocator;
    ComPtr<ID3D12GraphicsCommandList>   m_list;             // always open between calls
    ComPtr<ID3D12Fence>                 m_fence;
    UINT64                              m_fenceValue = 0;
    HANDLE                              m_event = NULL;
    ComPtr<ID3D12DescriptorHeap>        m_textureViews;
    ComPtr<ID3D12DescriptorHeap>        m_targetViews;
    ComPtr<ID3D12RootSignature>         m_rootSignature;
    std::map<std::tuple<Fill, Blend, int>, ComPtr<ID3D12PipelineState>> m_pipelines;
    std::vector<TextureData>            m_textures;
    std::vector<TargetData>             m_targets;
    std::vector<Allocation>             m_frameMemory;      // used by the frame being recorded
};

}

std::unique_ptr<Renderer> Renderer::Create(const Options& options)
{
    return std::unique_ptr<Renderer>(new WarpRenderer(options));
}

}
