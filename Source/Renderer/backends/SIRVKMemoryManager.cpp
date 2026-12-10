// BEGINNER'S GUIDE: this is the Vulkan implementation of the common memory
// interface. The CPU writes into a small reusable staging buffer, and a Vulkan
// copy command moves those bytes into device-local GPU storage. A staging range
// cannot be reused until its submitted copy has finished.
//
// Vulkan fixed-cache arena. SIRDevice-local destination buffer, independently
// selected host-visible staging memory, bounded upload ring, noncoherent
// flushes and per-upload completion tokens. Sparse memory is optional and
// implemented by a different native resource policy (see sparse_examples).
// SIRGPUPageCache translates logical pages into offsets/slots in this arena;
// this class knows nothing about logical-page residency or eviction policy.
/*
#include "SIRGPUMemoryManager.h"
#include "SIRGPUUploadRing.h"
#include <vulkan/vulkan.h>
#include <cstring>
#include <memory>

class SIRVKMemoryManager final : public SIRGPUMemoryManager
{
public:
    SIRVKMemoryManager(VkPhysicalDevice physicalDevice, VkDevice device,
                       VkCommandBuffer copyCommands, bool hasMemoryBudget = false)
        : m_physicalDevice(physicalDevice), m_device(device), m_commands(copyCommands),
          m_hasMemoryBudget(hasMemoryBudget)
    {
        if (m_physicalDevice) {
            vkGetPhysicalDeviceMemoryProperties(m_physicalDevice, &m_memoryProperties);
            VkPhysicalDeviceProperties properties{};
            vkGetPhysicalDeviceProperties(m_physicalDevice, &properties);
            m_nonCoherentAtom = properties.limits.nonCoherentAtomSize;
        }
    }

    ~SIRVKMemoryManager() override { DestroyArena(); }

    SIRMemoryCapabilities Capabilities() const override
    {
        SIRMemoryCapabilities caps{};
        caps.supportsShaderAddressing = true;
        caps.supportsPersistentCPUMap = true;
        caps.supportsNativeAliasing = true;
        caps.supportsDynamicStreaming = true;
        caps.supportsBudgetQuery = m_hasMemoryBudget;
        return caps;
    }

    SIRGPUMemoryResult CreateArena(const SIRMemoryArenaDesc& desc) override
    {
        if (!m_physicalDevice || !m_device || !m_commands || m_gpu ||
            desc.capacityBytes == 0 || desc.backing != SIRMemoryBacking::Fixed) {
            return SIRGPUMemoryResult::InvalidArgument;
        }
        m_desc = desc;
        constexpr VkBufferUsageFlags usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT |
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT;
        BufferAllocation gpuAllocation{};
        if (!CreateBuffer({desc.capacityBytes, usage, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0},
                          gpuAllocation)) {
            DestroyArena();
            return SIRGPUMemoryResult::OutOfMemory;
        }
        m_gpu = gpuAllocation.buffer;
        m_gpuMemory = gpuAllocation.memory;
        m_gpuAllocationBytes = gpuAllocation.allocated;
        m_gpuTypeFlags = gpuAllocation.properties;
        const uint64_t ringBytes = desc.uploadRingBytes == 0 ?
            (desc.capacityBytes < 8ull * 1024 * 1024 ? desc.capacityBytes : 8ull * 1024 * 1024) :
            desc.uploadRingBytes;
        BufferAllocation uploadAllocation{};
        if (!CreateBuffer({ringBytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
                           VK_MEMORY_PROPERTY_HOST_COHERENT_BIT}, uploadAllocation)) {
            DestroyArena();
            return SIRGPUMemoryResult::OutOfMemory;
        }
        m_upload = uploadAllocation.buffer;
        m_uploadMemory = uploadAllocation.memory;
        m_uploadAllocationBytes = uploadAllocation.allocated;
        m_uploadTypeFlags = uploadAllocation.properties;
        if (vkMapMemory(m_device, m_uploadMemory, 0, m_uploadAllocationBytes, 0,
                        reinterpret_cast<void**>(&m_mapped)) != VK_SUCCESS) {
            DestroyArena();
            return SIRGPUMemoryResult::BackendFailure;
        }
        m_ring.reset(new SIRGPUUploadRing(ringBytes));
        return SIRGPUMemoryResult::Ok;
    }

    SIRGPUMemoryResult UploadRange(SIRMemoryRange range, const void* bytes,
                                    SIRGPUTransferTicket* ticket) override
    {
        if (ticket) {
            *ticket = {};
        }
        if (!m_gpu || !m_ring || !m_mapped || !ticket || !bytes ||
            !SIRRangeInside(m_desc.capacityBytes, range) || range.sizeBytes > SIZE_MAX ||
            !SIRIsAligned(range.offsetBytes, 4) || !SIRIsAligned(range.sizeBytes, 4)) {
            return SIRGPUMemoryResult::InvalidArgument;
        }
        SIRGPUUploadRing::SIRReservation reservation{};
        const uint64_t stagingAlignment =
            (m_uploadTypeFlags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) ? 4 :
            (m_nonCoherentAtom > 4 ? m_nonCoherentAtom : 4);
        const SIRGPUMemoryResult result =
            m_ring->Reserve(range.sizeBytes, stagingAlignment, reservation);
        if (result != SIRGPUMemoryResult::Ok) {
            return result;
        }
        std::memcpy(m_mapped + reservation.range.offsetBytes, bytes,
                    static_cast<size_t>(range.sizeBytes));
        if (!(m_uploadTypeFlags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) {
            const VkDeviceSize begin = (reservation.range.offsetBytes / m_nonCoherentAtom) *
                                       m_nonCoherentAtom;
            const VkDeviceSize end = reservation.range.offsetBytes + reservation.range.sizeBytes;
            VkDeviceSize alignedEnd = end;
            if (end % m_nonCoherentAtom != 0) {
                alignedEnd += m_nonCoherentAtom - end % m_nonCoherentAtom;
            }
            VkMappedMemoryRange flush{VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE};
            flush.memory = m_uploadMemory;
            flush.offset = begin;
            flush.size = alignedEnd > m_uploadAllocationBytes ? VK_WHOLE_SIZE : alignedEnd - begin;
            if (vkFlushMappedMemoryRanges(m_device, 1, &flush) != VK_SUCCESS) {
                m_ring->Cancel(reservation.ticket);
                return SIRGPUMemoryResult::BackendFailure;
            }
        }
        VkBufferCopy copy{};
        copy.srcOffset = reservation.range.offsetBytes;
        copy.dstOffset = range.offsetBytes;
        copy.size = range.sizeBytes;
        vkCmdCopyBuffer(m_commands, m_upload, m_gpu, 1, &copy);
        // The executor handles transfer->shader barriers, queue-family
        // ownership, command buffer submission, and observed completion.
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
        return {m_desc.capacityBytes, m_gpuAllocationBytes + m_uploadAllocationBytes,
                m_gpuAllocationBytes, m_uploadAllocationBytes};
    }

    void DestroyArena() override
    {
        // External executor must wait for all submitted queue work first.
        m_ring.reset();
        if (m_mapped) {
            vkUnmapMemory(m_device, m_uploadMemory);
        }
        m_mapped = nullptr;
        if (m_gpu) {
            vkDestroyBuffer(m_device, m_gpu, nullptr);
        }
        if (m_upload) {
            vkDestroyBuffer(m_device, m_upload, nullptr);
        }
        if (m_gpuMemory) {
            vkFreeMemory(m_device, m_gpuMemory, nullptr);
        }
        if (m_uploadMemory) {
            vkFreeMemory(m_device, m_uploadMemory, nullptr);
        }
        m_gpu = VK_NULL_HANDLE;
        m_upload = VK_NULL_HANDLE;
        m_gpuMemory = VK_NULL_HANDLE;
        m_uploadMemory = VK_NULL_HANDLE;
        m_gpuAllocationBytes = 0;
        m_uploadAllocationBytes = 0;
        m_desc = {};
    }

    VkBuffer GPUBuffer() const { return m_gpu; }

#ifdef VK_EXT_memory_budget
    bool QueryMemoryBudget(VkPhysicalDeviceMemoryBudgetPropertiesEXT& budget) const
    {
        if (!m_physicalDevice || !m_hasMemoryBudget) {
            return false;
        }
        VkPhysicalDeviceMemoryBudgetPropertiesEXT native{
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT};
        VkPhysicalDeviceMemoryProperties2 properties{
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2};
        properties.pNext = &native;
        vkGetPhysicalDeviceMemoryProperties2(m_physicalDevice, &properties);
        budget = native;
        budget.pNext = nullptr;
        return true;
    }
#endif

private:
    struct BufferRequest
    {
        VkDeviceSize bytes = 0;
        VkBufferUsageFlags usage = 0;
        VkMemoryPropertyFlags required = 0;
        VkMemoryPropertyFlags preferred = 0;
    };

    struct BufferAllocation
    {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        VkDeviceSize allocated = 0;
        VkMemoryPropertyFlags properties = 0;
    };

    bool CreateBuffer(const BufferRequest& request, BufferAllocation& output)
    {
        output = {};
        VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        info.size = request.bytes;
        info.usage = request.usage;
        info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        if (vkCreateBuffer(m_device, &info, nullptr, &output.buffer) != VK_SUCCESS) {
            return false;
        }
        VkMemoryRequirements requirements{};
        vkGetBufferMemoryRequirements(m_device, output.buffer, &requirements);
        uint32_t best = UINT32_MAX;
        for (uint32_t i = 0; i < m_memoryProperties.memoryTypeCount; ++i) {
            const VkMemoryPropertyFlags flags = m_memoryProperties.memoryTypes[i].propertyFlags;
            if (!(requirements.memoryTypeBits & (uint32_t(1) << i)) ||
                (flags & request.required) != request.required) {
                continue;
            }
            if (best == UINT32_MAX) {
                best = i;
            }
            if ((flags & request.preferred) == request.preferred) {
                best = i;
                break;
            }
        }
        if (best == UINT32_MAX) {
            vkDestroyBuffer(m_device, output.buffer, nullptr);
            output = {};
            return false;
        }
        VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        alloc.allocationSize = requirements.size;
        alloc.memoryTypeIndex = best;
        if (vkAllocateMemory(m_device, &alloc, nullptr, &output.memory) != VK_SUCCESS) {
            vkDestroyBuffer(m_device, output.buffer, nullptr);
            output = {};
            return false;
        }
        if (vkBindBufferMemory(m_device, output.buffer, output.memory, 0) != VK_SUCCESS) {
            vkFreeMemory(m_device, output.memory, nullptr);
            vkDestroyBuffer(m_device, output.buffer, nullptr);
            output = {};
            return false;
        }
        output.allocated = requirements.size;
        output.properties = m_memoryProperties.memoryTypes[best].propertyFlags;
        return true;
    }

    bool m_hasMemoryBudget = false;
    VkPhysicalDevice m_physicalDevice = VK_NULL_HANDLE;
    VkDevice m_device = VK_NULL_HANDLE;
    VkCommandBuffer m_commands = VK_NULL_HANDLE;
    VkPhysicalDeviceMemoryProperties m_memoryProperties{};
    VkDeviceSize m_nonCoherentAtom = 1;
    VkBuffer m_gpu = VK_NULL_HANDLE;
    VkBuffer m_upload = VK_NULL_HANDLE;
    VkDeviceMemory m_gpuMemory = VK_NULL_HANDLE;
    VkDeviceMemory m_uploadMemory = VK_NULL_HANDLE;
    VkDeviceSize m_gpuAllocationBytes = 0;
    VkDeviceSize m_uploadAllocationBytes = 0;
    VkMemoryPropertyFlags m_gpuTypeFlags = 0;
    VkMemoryPropertyFlags m_uploadTypeFlags = 0;
    uint8_t* m_mapped = nullptr;
    SIRMemoryArenaDesc m_desc{};
    std::unique_ptr<SIRGPUUploadRing> m_ring;
};
*/