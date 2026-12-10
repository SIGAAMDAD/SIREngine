// BEGINNER'S GUIDE: fixed cache data is copied with UpdateSubresource. Dynamic
// vertex/index streams instead use NO_OVERWRITE mapping; they are a separate
// append-only system and are not pages in the resident cache. The executor must
// still provide real GPU completion before a copied page becomes usable.
//
// D3d11: fixed GPU cache or a SEPARATE append-only dynamic IA pool.
// D3d11.2 tiled resources require a distinct SRV/UAV-backed resource strategy;
// the native tiled API example remains under sparse_examples/.
// SIRGPUPageCache owns logical residency. UpdateSubresource only enqueues the
// copy; the executor supplies completion evidence before exposing the page.
/*
#include "SIRGPUMemoryManager.h"
#include <d3d11.h>
#include <dxgi1_4.h>
#include <limits>
#include <cstring>

class SIRD3D11MemoryManager final : public SIRGPUMemoryManager
{
public:
    SIRD3D11MemoryManager(ID3D11Device* device, ID3D11DeviceContext* context,
                           IDXGIAdapter3* budgetAdapter = nullptr, UINT nodeIndex = 0)
        : m_device(device), m_context(context), m_adapter(budgetAdapter),
          m_nodeIndex(nodeIndex) {}
    ~SIRD3D11MemoryManager() override { DestroyArena(); }

    SIRMemoryCapabilities Capabilities() const override
    {
        SIRMemoryCapabilities caps{};
        caps.supportsShaderAddressing = true;
        caps.supportsDynamicStreaming = true;
        caps.supportsBudgetQuery = m_adapter != nullptr;
        return caps;
    }

    SIRGPUMemoryResult CreateArena(const SIRMemoryArenaDesc& desc) override
    {
        if (!m_device || !m_context || m_buffer || desc.capacityBytes == 0 ||
            desc.capacityBytes > UINT32_MAX || desc.backing != SIRMemoryBacking::Fixed) {
            return SIRGPUMemoryResult::InvalidArgument;
        }
        if (desc.dynamicStreaming && desc.kind != SIRMemoryArenaKind::Vertex &&
            desc.kind != SIRMemoryArenaKind::Index) {
            return SIRGPUMemoryResult::Unsupported;
        }
        D3D11_BUFFER_DESC native{};
        native.ByteWidth = static_cast<UINT>(desc.capacityBytes);
        native.Usage = desc.dynamicStreaming ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_DEFAULT;
        native.CPUAccessFlags = desc.dynamicStreaming ? D3D11_CPU_ACCESS_WRITE : 0;
        switch (desc.kind) {
        case SIRMemoryArenaKind::Vertex:
            native.BindFlags = D3D11_BIND_VERTEX_BUFFER;
            break;
        case SIRMemoryArenaKind::Index:
            native.BindFlags = D3D11_BIND_INDEX_BUFFER;
            break;
        case SIRMemoryArenaKind::Storage:
            native.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_VERTEX_BUFFER |
                               D3D11_BIND_INDEX_BUFFER;
            if (m_device->GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0) {
                native.BindFlags |= D3D11_BIND_UNORDERED_ACCESS;
                native.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;
            }
            // Feature level 10 uses a typed SRV instead of a raw ByteAddress view.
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
        if (!m_buffer || !m_context || !bytes || !SIRRangeInside(m_desc.capacityBytes, range)) {
            return SIRGPUMemoryResult::InvalidArgument;
        }
        if (m_desc.dynamicStreaming) {
            // NO_OVERWRITE must only update a GPU-unread range of this dynamic
            // ring. The stream owner is responsible for the range lifetime.
            D3D11_MAPPED_SUBRESOURCE mapped{};
            if (Failed(m_context->Map(m_buffer, 0, D3D11_MAP_WRITE_NO_OVERWRITE, 0, &mapped))) {
                return SIRGPUMemoryResult::BackendFailure;
            }
            std::memcpy(static_cast<uint8_t*>(mapped.pData) + range.offsetBytes,
                        bytes, static_cast<size_t>(range.sizeBytes));
            m_context->Unmap(m_buffer, 0);
            return SIRGPUMemoryResult::Ok;
        }
        D3D11_BOX box{};
        box.left = static_cast<UINT>(range.offsetBytes);
        box.right = static_cast<UINT>(range.offsetBytes + range.sizeBytes);
        box.bottom = box.back = 1;
        m_context->UpdateSubresource(m_buffer, 0, &box, bytes, 0, 0);
        // The command is enqueued. GPU-side completion is tracked by the frame
        // executor (D3d11 event query or other reliable completion evidence).
        return SIRGPUMemoryResult::Ok;
    }

    SIRGPUMemoryResult DiscardDynamicContents()
    {
        if (!m_desc.dynamicStreaming || !m_buffer || !m_context) {
            return SIRGPUMemoryResult::InvalidState;
        }
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (Failed(m_context->Map(m_buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            return SIRGPUMemoryResult::BackendFailure;
        }
        m_context->Unmap(m_buffer, 0);
        return SIRGPUMemoryResult::Ok;
    }

    SIRMemoryPoolStats GetStats() const override
    {
        return {m_desc.capacityBytes, m_desc.capacityBytes,
                m_desc.capacityBytes, 0};
    }

    void DestroyArena() override
    {
        if (m_buffer) {
            m_buffer->Release();
        }
        m_buffer = nullptr;
        m_desc = {};
    }

    ID3D11Buffer* Buffer() const { return m_buffer; }

    bool QueryLocalMemoryBudget(DXGI_QUERY_VIDEO_MEMORY_INFO& info) const
    {
        return m_adapter && SUCCEEDED(m_adapter->QueryVideoMemoryInfo(
            m_nodeIndex, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info));
    }

private:
    ID3D11Device* m_device = nullptr;         // Borrowed
    ID3D11DeviceContext* m_context = nullptr; // Borrowed
    ID3D11Buffer* m_buffer = nullptr;         // Owned
    IDXGIAdapter3* m_adapter = nullptr;       // Borrowed
    UINT m_nodeIndex = 0;
    SIRMemoryArenaDesc m_desc{};
};
*/