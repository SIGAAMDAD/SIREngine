// BEGINNER'S GUIDE: this is the D3d12 implementation of the common memory
// interface. A default heap is the GPU-accessible arena; an upload heap is the
// CPU-writable staging area. Copy commands move bytes from staging to the arena.
// The executor handles resource-state barriers, submission, and completion.
//
// D3d12 fixed-pool arena backed by an explicit heap and placed buffer.
// A bounded, fence-retired upload ring replaces the old full-size upload
// duplication. Sparse reserved resource mapping is a separate optional path.
// SIRGPUPageCache translates logical pages into offsets/slots in this arena;
// this class owns native storage, not page residency or eviction decisions.
/*
#include "SIRGPUMemoryManager.h"
#include "SIRGPUUploadRing.h"
#include <d3d12.h>
#include <dxgi1_4.h>
#include <cstring>
#include <memory>
#include <limits>

class SIRD3D12MemoryManager final : public SIRGPUMemoryManager
{
public:
    SIRD3D12MemoryManager(ID3D12Device* device, ID3D12GraphicsCommandList* copyList,
                          IDXGIAdapter3* budgetAdapter = nullptr, UINT nodeIndex = 0)
        : m_device(device), m_copyList(copyList), m_adapter(budgetAdapter), m_nodeIndex(nodeIndex) {}
    ~SIRD3D12MemoryManager() override { DestroyArena(); }

    SIRMemoryCapabilities Capabilities() const override
    {
        SIRMemoryCapabilities caps{};
        caps.supportsShaderAddressing = true;
        caps.supportsPersistentCPUMap = true;
        caps.supportsBudgetQuery = m_adapter != nullptr;
        caps.supportsNativeAliasing = true;
        caps.supportsDynamicStreaming = true;
        return caps;
    }

    SIRGPUMemoryResult CreateArena(const SIRMemoryArenaDesc& desc) override
    {
        if (!m_device || !m_copyList || m_gpu || desc.capacityBytes == 0 ||
            desc.backing != SIRMemoryBacking::Fixed) {
            return SIRGPUMemoryResult::InvalidArgument;
        }
        m_desc = desc;
        const D3D12_RESOURCE_DESC resource =
            BufferDescription(desc.capacityBytes, desc.kind == SIRMemoryArenaKind::Storage);
        const D3D12_RESOURCE_ALLOCATION_INFO alloc =
            m_device->GetResourceAllocationInfo(0, 1, &resource);
        if (alloc.SizeInBytes == 0 || alloc.SizeInBytes == UINT64_MAX) {
            DestroyArena();
            return SIRGPUMemoryResult::BackendFailure;
        }
        D3D12_HEAP_DESC heap{};
        heap.SizeInBytes = alloc.SizeInBytes;
        heap.Alignment = alloc.Alignment;
        heap.Properties.Type = D3D12_HEAP_TYPE_DEFAULT;
        heap.Flags = D3D12_HEAP_FLAG_ALLOW_ONLY_BUFFERS;
        if (Failed(m_device->CreateHeap(&heap, IID_PPV_ARGS(&m_heap)))) {
            DestroyArena();
            return SIRGPUMemoryResult::OutOfMemory;
        }
        if (Failed(m_device->CreatePlacedResource(m_heap, 0, &resource,
                      D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&m_gpu)))) {
            DestroyArena();
            return SIRGPUMemoryResult::BackendFailure;
        }
        m_heapBytes = alloc.SizeInBytes;

        // The ring can be much smaller than the GPU arena. The caller sets a
        // capacity based on upload bandwidth/in-flight frames, not GPU size.
        const uint64_t ringBytes = desc.uploadRingBytes == 0 ?
            (desc.capacityBytes < 8ull * 1024 * 1024 ? desc.capacityBytes : 8ull * 1024 * 1024) :
            desc.uploadRingBytes;
        if (ringBytes == 0) {
            DestroyArena();
            return SIRGPUMemoryResult::InvalidArgument;
        }
        D3D12_HEAP_PROPERTIES uploadProps{};
        uploadProps.Type = D3D12_HEAP_TYPE_UPLOAD;
        const D3D12_RESOURCE_DESC uploadDesc = BufferDescription(ringBytes, false);
        if (Failed(m_device->CreateCommittedResource(&uploadProps, D3D12_HEAP_FLAG_NONE,
                      &uploadDesc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                      IID_PPV_ARGS(&m_upload)))) {
            DestroyArena();
            return SIRGPUMemoryResult::OutOfMemory;
        }
        const D3D12_RANGE noCPUReads{0, 0};
        if (Failed(m_upload->Map(0, &noCPUReads, reinterpret_cast<void**>(&m_uploadMemory)))) {
            DestroyArena();
            return SIRGPUMemoryResult::BackendFailure;
        }
        m_uploadBytes = ringBytes;
        m_ring.reset(new SIRGPUUploadRing(ringBytes));
        return SIRGPUMemoryResult::Ok;
    }

    SIRGPUMemoryResult UploadRange(SIRMemoryRange range, const void* bytes,
                                    SIRGPUTransferTicket* ticket) override
    {
        if (ticket) {
            *ticket = {};
        }
        if (!m_gpu || !m_copyList || !m_ring || !ticket || !bytes ||
            !SIRRangeInside(m_desc.capacityBytes, range) || range.sizeBytes > SIZE_MAX) {
            return SIRGPUMemoryResult::InvalidArgument;
        }
        SIRGPUUploadRing::SIRReservation reservation{};
        const SIRGPUMemoryResult result = m_ring->Reserve(range.sizeBytes, 4, reservation);
        if (result != SIRGPUMemoryResult::Ok) {
            return result;
        }
        std::memcpy(m_uploadMemory + reservation.range.offsetBytes,
                    bytes, static_cast<size_t>(range.sizeBytes));
        // The caller must ensure the destination is in COPY_DEST state and
        // subsequently transition/barrier it for shader/IA access.
        m_copyList->CopyBufferRegion(m_gpu, range.offsetBytes, m_upload,
                                     reservation.range.offsetBytes, range.sizeBytes);
        *ticket = reservation.ticket;
        return SIRGPUMemoryResult::Queued;
    }

    SIRGPUMemoryResult MarkUploadSubmitted(SIRGPUTransferTicket ticket,
                                           SIRGPUFencePoint completion) override
    {
        return m_ring ? m_ring->MarkSubmitted(ticket, completion) :
                        SIRGPUMemoryResult::InvalidState;
    }

    void CollectUploads(const SIRGPUQueueProgress& completed) override
    {
        if (m_ring) {
            m_ring->Collect(completed);
        }
    }

    SIRMemoryPoolStats GetStats() const override
    {
        return {m_desc.capacityBytes, m_heapBytes + m_uploadBytes,
                m_heapBytes, m_uploadBytes};
    }

    bool QueryLocalMemoryBudget(DXGI_QUERY_VIDEO_MEMORY_INFO& info) const
    {
        return m_adapter && SUCCEEDED(m_adapter->QueryVideoMemoryInfo(
            m_nodeIndex, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info));
    }

    void DestroyArena() override
    {
        // The frame executor must wait for all GPU users, including uploads.
        m_ring.reset();
        if (m_upload && m_uploadMemory) {
            m_upload->Unmap(0, nullptr);
        }
        m_uploadMemory = nullptr;
        if (m_upload) {
            m_upload->Release();
        }
        if (m_gpu) {
            m_gpu->Release();
        }
        if (m_heap) {
            m_heap->Release();
        }
        m_upload = nullptr;
        m_gpu = nullptr;
        m_heap = nullptr;
        m_heapBytes = 0;
        m_uploadBytes = 0;
        m_desc = {};
    }

    ID3D12Resource* GPUResource() const { return m_gpu; }
    ID3D12Heap* BackingHeap() const { return m_heap; }

private:
    static D3D12_RESOURCE_DESC BufferDescription(uint64_t bytes, bool writableStorage)
    {
        D3D12_RESOURCE_DESC desc{};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        desc.Width = bytes;
        desc.Height = 1;
        desc.DepthOrArraySize = 1;
        desc.MipLevels = 1;
        desc.SampleDesc.Count = 1;
        desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        desc.Format = DXGI_FORMAT_UNKNOWN;
        desc.Flags = writableStorage ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS :
                                       D3D12_RESOURCE_FLAG_NONE;
        return desc;
    }

    ID3D12Device* m_device = nullptr;                   // Borrowed
    ID3D12GraphicsCommandList* m_copyList = nullptr;   // Borrowed
    IDXGIAdapter3* m_adapter = nullptr;                 // Borrowed
    UINT m_nodeIndex = 0;
    ID3D12Heap* m_heap = nullptr;                       // Owned
    ID3D12Resource* m_gpu = nullptr;                    // Owned
    ID3D12Resource* m_upload = nullptr;                 // Owned
    uint8_t* m_uploadMemory = nullptr;
    uint64_t m_heapBytes = 0;
    uint64_t m_uploadBytes = 0;
    SIRMemoryArenaDesc m_desc{};
    std::unique_ptr<SIRGPUUploadRing> m_ring;
};
*.