// Where Direct3D 12 textures and buffers get their memory. The renderer asks only this interface, never the allocator behind it.
#pragma once

#include <d3d12.h>
#include <wrl/client.h>
#include <memory>

struct IDXGIAdapter;

namespace render12 {

struct Allocation
{
    Microsoft::WRL::ComPtr<IUnknown>       owner;       // the allocator's hold on the memory; let go after the resource
    Microsoft::WRL::ComPtr<ID3D12Resource> resource;
};

class Memory
{
public:
    // Every Allocation must be gone first
    virtual ~Memory() {}
    // The memory may hold anything at first, so a target must be cleared before it is drawn to
    virtual HRESULT Create(D3D12_HEAP_TYPE heap, const D3D12_RESOURCE_DESC& desc, D3D12_RESOURCE_STATES state,
                           const D3D12_CLEAR_VALUE* clear, Allocation& result) = 0;
    // How many Allocations are held right now
    virtual unsigned Count() const = 0;
};

// Shares out large blocks, with AMD's D3D12 Memory Allocator (D3D12MemoryAllocator\). NULL if it can't start.
std::unique_ptr<Memory> CreatePooledMemory(ID3D12Device* device, IDXGIAdapter* adapter);

// One piece from Windows for each texture or buffer ("committed" resources), without AMD's allocator
std::unique_ptr<Memory> CreatePlainMemory(ID3D12Device* device);

}
