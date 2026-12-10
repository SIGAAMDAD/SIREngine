// BEGINNER'S GUIDE: fixed vertex/index pages live in DEFAULT-pool buffers and
// are written through Lock/copy/Unlock. Dynamic streams are separate; DISCARD
// must never erase resident cache contents. SIRDevice loss destroys these buffers,
// so restoration recreates them and the original data must be uploaded again.
//
// D3d8: distinct fixed resident-cache and append-only dynamic IA pools.
// DEFAULT-pool resources are reconstructed after device reset/loss.
// SIRGPUPageCache owns logical residency for the fixed cache; dynamic stream
// allocations are separate and must never discard resident-cache contents.
/*
#include "SIRGPUMemoryManager.h"
#include <d3d8.h>
#include <cstring>

class SIRD3D8MemoryManager final : public SIRGPUMemoryManager
{
public:
    explicit SIRD3D8MemoryManager(IDirect3DDevice8* device) : m_device(device) {}
    ~SIRD3D8MemoryManager() override { DestroyArena(); }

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
                            usage, 0, D3DPOOL_DEFAULT, &m_vertex);
        } else {
            const D3DFORMAT format = desc.indexBytes == 4 ? D3DFMT_INDEX32 : D3DFMT_INDEX16;
            result = m_device->CreateIndexBuffer(static_cast<UINT>(desc.capacityBytes),
                            usage, format, D3DPOOL_DEFAULT, &m_index);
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

    SIRGPUMemoryResult DiscardAndWrite(SIRMemoryRange range, const void* bytes)
    {
        if (!m_desc.dynamicStreaming || range.offsetBytes != 0) {
            return SIRGPUMemoryResult::InvalidState;
        }
        return WriteRange(range, bytes, D3DLOCK_DISCARD);
    }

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
        BYTE* mapped = nullptr; // D3d8 Lock requires BYTE**.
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

    IDirect3DDevice8* m_device = nullptr;
    IDirect3DVertexBuffer8* m_vertex = nullptr;
    IDirect3DIndexBuffer8* m_index = nullptr;
    SIRMemoryArenaDesc m_desc{};
    SIRMemoryArenaDesc m_restore{};
    bool m_restorePending = false;
};
*/