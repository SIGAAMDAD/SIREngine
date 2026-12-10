// Vulkan ONLY. Caller creates a SPARSE_BINDING | SPARSE_RESIDENCY VkBuffer,
// allocates aligned VkDeviceMemory, and supplies a sparse-capable VkQueue.
#include <vulkan/vulkan.h>

VkResult SIRVKBindSparsePage(
	VkQueue sparseQueue,
	VkBuffer sparseBuffer,
	VkDeviceMemory backingMemory,
	VkDeviceSize virtualOffset,
	VkDeviceSize backingOffset,
	VkDeviceSize pageBytes,
	VkFence completionFence
)
{
	VkSparseMemoryBind memoryBind{};
	memoryBind.resourceOffset = virtualOffset;
	memoryBind.size = pageBytes;
	memoryBind.memory = backingMemory; // VK_NULL_HANDLE unmaps the page.
	memoryBind.memoryOffset = backingMemory == VK_NULL_HANDLE ? 0 : backingOffset;

	VkSparseBufferMemoryBindInfo bufferBind{};
	bufferBind.buffer = sparseBuffer;
	bufferBind.bindCount = 1;
	bufferBind.pBinds = &memoryBind;

	VkBindSparseInfo submit{ VK_STRUCTURE_TYPE_BIND_SPARSE_INFO };
	submit.bufferBindCount = 1;
	submit.pBufferBinds = &bufferBind;

	// SIRFence is optional; a production implementation also coordinates
	// wait/signal semaphores and transfer/render queue dependencies.
	return vkQueueBindSparse( sparseQueue, 1, &submit, completionFence );
}
