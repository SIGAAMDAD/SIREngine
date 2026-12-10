// BEGINNER'S GUIDE: fixed cache data is copied with UpdateSubresource. Dynamic
// vertex/index streams use NO_OVERWRITE mapping and are separate from the page
// cache. The executor supplies GPU ordering and completion evidence.
//
// D3d10: fixed suballocated buffers and separate dynamic IA streaming rings.
// Fixed storage is shared by VBO/IBO/typed SRV interpretation when legal.
// SIRGPUPageCache owns logical residency; this manager supplies native storage
// and copies, while the executor supplies submission/completion ordering.
/*
#include "SIRGPUMemoryManager.h"
#include <d3d10.h>
#include <cstring>

class SIRD3D10MemoryManager final : public SIRGPUMemoryManager
{
public:
    explicit SIRD3D10MemoryManager(ID3D10Device* device) : m_device(device) {}
    ~SIRD3D10MemoryManager() override { DestroyArena(); }

    SIRMemoryCapabilities Capabilities() const override
    {
        SIRMemoryCapabilities caps{};
        caps.supportsShaderAddressing = true;
        caps.supportsDynamicStreaming = true;
        return caps;
    }

    SIRGPUMemoryResult CreateArena(const SIRMemoryArenaDesc& desc) override
    {
        if (!m_device || m_buffer || desc.capacityBytes == 0 ||
            desc.capacityBytes > UINT32_MAX || desc.backing != SIRMemoryBacking::Fixed) {
            return SIRGPUMemoryResult::InvalidArgument;
        }
        if (desc.dynamicStreaming && desc.kind != SIRMemoryArenaKind::Vertex &&
            desc.kind != SIRMemoryArenaKind::Index) {
            return SIRGPUMemoryResult::Unsupported;
        }
        D3D10_BUFFER_DESC native{};
        native.ByteWidth = static_cast<UINT>(desc.capacityBytes);
        native.Usage = desc.dynamicStreaming ? D3D10_USAGE_DYNAMIC : D3D10_USAGE_DEFAULT;
        native.CPUAccessFlags = desc.dynamicStreaming ? D3D10_CPU_ACCESS_WRITE : 0;
        switch (desc.kind) {
        case SIRMemoryArenaKind::Vertex:
            native.BindFlags = D3D10_BIND_VERTEX_BUFFER;
            break;
        case SIRMemoryArenaKind::Index:
            native.BindFlags = D3D10_BIND_INDEX_BUFFER;
            break;
        case SIRMemoryArenaKind::Storage:
            native.BindFlags = D3D10_BIND_VERTEX_BUFFER | D3D10_BIND_INDEX_BUFFER |
                               D3D10_BIND_SHADER_RESOURCE;
            break;
        case SIRMemoryArenaKind::Upload:
        case SIRMemoryArenaKind::Transient:
            return SIRGPUMemoryResult::Unsupported;
        }
        if (Failed(m_device->CreateBuffer(&native, nullptr, &m_buffer))) {
            return SIRGPUMemoryResult::OutOfMemory;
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
        if (!m_buffer || !m_device || !bytes || !SIRRangeInside(m_desc.capacityBytes, range)) {
            return SIRGPUMemoryResult::InvalidArgument;
        }
        if (m_desc.dynamicStreaming) {
            void* mapped = nullptr;
            if (Failed(m_buffer->Map(D3D10_MAP_WRITE_NO_OVERWRITE, 0, &mapped))) {
                return SIRGPUMemoryResult::BackendFailure;
            }
            std::memcpy(static_cast<uint8_t*>(mapped) + range.offsetBytes,
                        bytes, static_cast<size_t>(range.sizeBytes));
            m_buffer->Unmap();
            return SIRGPUMemoryResult::Ok;
        }
        D3D10_BOX box{};
        box.left = static_cast<UINT>(range.offsetBytes);
        box.right = static_cast<UINT>(range.offsetBytes + range.sizeBytes);
        box.bottom = box.back = 1;
        m_device->UpdateSubresource(m_buffer, 0, &box, bytes, 0, 0);
        return SIRGPUMemoryResult::Ok;
    }

    SIRGPUMemoryResult DiscardDynamicContents()
    {
        if (!m_buffer || !m_desc.dynamicStreaming) {
            return SIRGPUMemoryResult::InvalidState;
        }
        void* mapped = nullptr;
        if (Failed(m_buffer->Map(D3D10_MAP_WRITE_DISCARD, 0, &mapped))) {
            return SIRGPUMemoryResult::BackendFailure;
        }
        m_buffer->Unmap();
        return SIRGPUMemoryResult::Ok;
    }

    SIRMemoryPoolStats GetStats() const override
    {
        return {m_desc.capacityBytes, m_desc.capacityBytes, m_desc.capacityBytes, 0};
    }

    void DestroyArena() override
    {
        if (m_buffer) {
            m_buffer->Release();
        }
        m_buffer = nullptr;
        m_desc = {};
    }

    ID3D10Buffer* Buffer() const { return m_buffer; }

private:
    ID3D10Device* m_device = nullptr;
    ID3D10Buffer* m_buffer = nullptr;
    SIRMemoryArenaDesc m_desc{};
};
*/