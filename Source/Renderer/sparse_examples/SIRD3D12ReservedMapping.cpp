// D3d12 ONLY. Reserved resource and physical backing heap are constructed
// and owned elsewhere. UpdateTileMappings is a queue operation (void return).
#include <d3d12.h>

bool SIRD3D12MapOneTile( ID3D12CommandQueue *queue, ID3D12Resource *reservedResource, ID3D12Heap *physicalHeap, UINT virtualTile, UINT physicalTile, bool map )
{
	if ( !queue || !reservedResource || ( map && !physicalHeap ) )
		return false;
	D3D12_TILED_RESOURCE_COORDINATE position{};
	position.X = virtualTile;
	D3D12_TILE_REGION_SIZE region{};
	region.UseBox = FALSE;
	region.NumTiles = 1;
	const D3D12_TILE_RANGE_FLAGS flags = map ? D3D12_TILE_RANGE_FLAG_NONE : D3D12_TILE_RANGE_FLAG_NULL;
	const UINT count = 1;
	// The caller serializes tile mapping against in-flight GPU accesses.
	queue->UpdateTileMappings(
		reservedResource, 1, &position, &region, map ? physicalHeap : nullptr, 1, &flags, map ? &physicalTile : nullptr, &count, D3D12_TILE_MAPPING_FLAG_NONE
	);
	return true;
}
