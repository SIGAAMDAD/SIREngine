// BEGINNER'S GUIDE: this backend stores fixed vertex/index pages in DEFAULT-
// pool buffers. Uploads lock, copy, and unlock a range. Dynamic streams are a
// separate system: DISCARD throws away old contents, so it must never be used
// on a resident cache. SIRDevice loss requires recreating and reuploading buffers.
//
// D3d9 physical cache: static DEFAULT-pool vertex/index storage or a separate
// dynamic NOOVERWRITE/DISCARD stream ring. Never DISCARD a resident cache pool.
// SIRGPUPageCache controls which logical page owns each resident-cache range;
// the separate dynamic stream is not part of that residency lifecycle.
/*
#include "SIRGPUMemoryManager.h"
#include <d3d9.h>
#include <cstring>

class SIRD3D9MemoryManager final : public SIRGPUMemoryManager
{
public:
    explicit SIRD3D9MemoryManager(IDirect3DDevice9* device) : m_device(device) {}
    ~SIRD3D9MemoryManager() override { DestroyArena(); }

    SIRMemoryCapabilities Capabilities() const override
    {
        SIRMemoryCapabilities caps{};
        caps.supportsDynamicStreaming = true;
        return caps;
    }

    SIRGPUMemoryResult CreateArena(const SIRMemoryArenaDesc& desc) override
    {
        if (!m_device || m_vertex || m_index || desc.capacityBytes == 0 ||
            desc.capacityBytes > UINT32_MAX || desc.backing != SIRMemoryBacking::Fixed ||
            (desc.kind != SIRMemoryArenaKind::Vertex && desc.kind != SIRMemoryArenaKind::Index)) {
            return SIRGPUMemoryResult::InvalidArgument;
        }
        if (desc.kind == SIRMemoryArenaKind::Index && desc.indexBytes != 2 && desc.indexBytes != 4) {
            return SIRGPUMemoryResult::InvalidArgument;
        }
        const DWORD usage = D3DUSAGE_WRITEONLY | (desc.dynamicStreaming ? D3DUSAGE_DYNAMIC : 0);
        HRESULT result = E_FAIL;
        if (desc.kind == SIRMemoryArenaKind::Vertex) {
            result = m_device->CreateVertexBuffer(static_cast<UINT>(desc.capacityBytes),
                            usage, 0, D3DPOOL_DEFAULT, &m_vertex, nullptr);
        } else {
            const D3DFORMAT format = desc.indexBytes == 4 ? D3DFMT_INDEX32 : D3DFMT_INDEX16;
            result = m_device->CreateIndexBuffer(static_cast<UINT>(desc.capacityBytes),
                            usage, format, D3DPOOL_DEFAULT, &m_index, nullptr);
        }
        if (Failed(result)) {
            return SIRGPUMemoryResult::BackendFailure;
        }
        m_desc = desc;
        return SIRGPUMemoryResult::Ok;
    }

    SIRGPUMemoryResult UploadRange(SIRMemoryRange range, const void* bytes,
                                    SIRGPUTransferTicket* ticket) override
    {
        if (ticket) {
            *ticket = {};
        }
        return WriteRange(range, bytes, m_desc.dynamicStreaming ? D3DLOCK_NOOVERWRITE : 0);
    }

    // Caller must invalidate all prior dynamic allocations before DISCARD.
    SIRGPUMemoryResult DiscardAndWrite(SIRMemoryRange range, const void* bytes)
    {
        if (!m_desc.dynamicStreaming || range.offsetBytes != 0) {
            return SIRGPUMemoryResult::InvalidState;
        }
        return WriteRange(range, bytes, D3DLOCK_DISCARD);
    }

    // SIRDevice reset requires DEFAULT-pool release and reupload from CPU/disk.
    void OnDeviceLost()
    {
        m_restore = m_desc;
        m_restorePending = m_vertex || m_index;
        DestroyArena();
    }

    SIRGPUMemoryResult RestoreAfterReset()
    {
        if (!m_restorePending) {
            return SIRGPUMemoryResult::InvalidState;
        }
        const SIRGPUMemoryResult result = CreateArena(m_restore);
        if (result == SIRGPUMemoryResult::Ok) {
            m_restorePending = false;
        }
        return result;
    }

    SIRMemoryPoolStats GetStats() const override
    {
        return {m_desc.capacityBytes, m_desc.capacityBytes, m_desc.capacityBytes, 0};
    }

    void DestroyArena() override
    {
        if (m_vertex) {
            m_vertex->Release();
        }
        if (m_index) {
            m_index->Release();
        }
        m_vertex = nullptr;
        m_index = nullptr;
        m_desc = {};
    }

private:
    SIRGPUMemoryResult WriteRange(SIRMemoryRange range, const void* bytes, DWORD flags)
    {
        if (!bytes || !SIRRangeInside(m_desc.capacityBytes, range)) {
            return SIRGPUMemoryResult::InvalidArgument;
        }
        void* mapped = nullptr;
        const UINT offset = static_cast<UINT>(range.offsetBytes);
        const UINT size = static_cast<UINT>(range.sizeBytes);
        HRESULT result = m_vertex ? m_vertex->Lock(offset, size, &mapped, flags) :
                          m_index ? m_index->Lock(offset, size, &mapped, flags) : E_FAIL;
        if (Failed(result) || !mapped) {
            return SIRGPUMemoryResult::BackendFailure;
        }
        std::memcpy(mapped, bytes, size);
        result = m_vertex ? m_vertex->Unlock() : m_index->Unlock();
        return SUCCEEDED(result) ? SIRGPUMemoryResult::Ok : SIRGPUMemoryResult::BackendFailure;
    }

    IDirect3DDevice9* m_device = nullptr; // Borrowed
    IDirect3DVertexBuffer9* m_vertex = nullptr;
    IDirect3DIndexBuffer9* m_index = nullptr;
    SIRMemoryArenaDesc m_desc{};
    SIRMemoryArenaDesc m_restore{};
    bool m_restorePending = false;
};
*/