#include "Memory.h"
#include "D3D12MemoryAllocator/D3D12MemAlloc.h"

#include <wrl/implements.h>

namespace render12 {

namespace {

class PooledMemory : public Memory
{
public:
    explicit PooledMemory(D3D12MA::Allocator* allocator) { m_allocator.Attach(allocator); }

    HRESULT Create(D3D12_HEAP_TYPE heap, const D3D12_RESOURCE_DESC& desc, D3D12_RESOURCE_STATES state,
                   const D3D12_CLEAR_VALUE* clear, Allocation& result) override
    {
        D3D12MA::ALLOCATION_DESC where = {};
        where.HeapType = heap;
        Microsoft::WRL::ComPtr<D3D12MA::Allocation> owner;
        result = Allocation();
        const HRESULT hr = m_allocator->CreateResource(&where, &desc, state, clear, &owner, IID_PPV_ARGS(&result.resource));
        result.owner = owner;
        return hr;
    }

    unsigned Count() const override
    {
        D3D12MA::TotalStatistics statistics = {};
        m_allocator->CalculateStatistics(&statistics);
        return statistics.Total.Stats.AllocationCount;
    }

private:
    Microsoft::WRL::ComPtr<D3D12MA::Allocator> m_allocator;
};

class PlainMemory : public Memory
{
public:
    explicit PlainMemory(ID3D12Device* device) : m_device(device), m_count(std::make_shared<unsigned>(0)) {}

    HRESULT Create(D3D12_HEAP_TYPE heap, const D3D12_RESOURCE_DESC& desc, D3D12_RESOURCE_STATES state,
                   const D3D12_CLEAR_VALUE* clear, Allocation& result) override
    {
        D3D12_HEAP_PROPERTIES properties = {};
        properties.Type = heap;
        result = Allocation();
        const HRESULT hr = m_device->CreateCommittedResource(&properties, D3D12_HEAP_FLAG_NONE, &desc, state, clear,
                                                             IID_PPV_ARGS(&result.resource));
        if (SUCCEEDED(hr))
            result.owner = Microsoft::WRL::Make<Held>(m_count);
        return hr;
    }

    unsigned Count() const override { return *m_count; }

private:
    // Windows frees the memory with the resource, so the owner only keeps the count
    class Held : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, IUnknown>
    {
    public:
        explicit Held(const std::shared_ptr<unsigned>& count) : m_count(count) { ++*m_count; }
        ~Held() { --*m_count; }

    private:
        std::shared_ptr<unsigned> m_count;
    };

    Microsoft::WRL::ComPtr<ID3D12Device> m_device;
    std::shared_ptr<unsigned>            m_count;
};

}

std::unique_ptr<Memory> CreatePooledMemory(ID3D12Device* device, IDXGIAdapter* adapter)
{
    D3D12MA::ALLOCATOR_DESC desc = {};
    desc.Flags = D3D12MA_RECOMMENDED_ALLOCATOR_FLAGS;
    desc.pDevice = device;
    desc.pAdapter = adapter;
    D3D12MA::Allocator* allocator = NULL;
    if (FAILED(D3D12MA::CreateAllocator(&desc, &allocator)))
        return NULL;
    return std::unique_ptr<Memory>(new PooledMemory(allocator));
}

std::unique_ptr<Memory> CreatePlainMemory(ID3D12Device* device)
{
    return std::unique_ptr<Memory>(new PlainMemory(device));
}

}
