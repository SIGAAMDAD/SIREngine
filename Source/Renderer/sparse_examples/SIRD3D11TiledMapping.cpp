// D3d11.2 ONLY. A tiled shader resource plus tile pool must already exist.
// This demonstrates the method an optional SIRD3D11 tiled strategy would use.
#include <d3d11_2.h>

HRESULT SIRD3D11MapOneTile(
	ID3D11DeviceContext2 *context,
	ID3D11Resource *tiledResource,
	ID3D11Buffer *tilePool,
	UINT virtualTile,
	UINT physicalTile,
	bool map
)
{
	if ( !context || !tiledResource || ( map && !tilePool ) )
		return E_INVALIDARG;
	D3D11_TILED_RESOURCE_COORDINATE position{};
	position.X = virtualTile; // For buffer resources, the tile index.
	position.Subresource = 0;
	D3D11_TILE_REGION_SIZE size{};
	size.bUseBox = FALSE;
	size.NumTiles = 1;
	const UINT flags = map ? 0u : D3D11_TILE_MAPPING_NULL;
	const UINT count = 1;
	// Caller must establish that previous tile users have retired.
	return context->UpdateTileMappings( tiledResource, 1, &position, &size, map ? tilePool : nullptr, 1, &flags, map ? &physicalTile : nullptr, &count, 0 );
}
