#include <Editor/Assets/SIRResourceCatalog.h>
#include <assert.h>

int main( void )
{
	SIRResourceEntry szEntries[5] = {};
	SIRResourceDependency szEdges[5] = {};
	uint32_t szStack[5] = {};
	uint8_t szVisited[5] = {};
	SIRResourceCatalog catalog;
	assert( catalog.initialize( szEntries, 5, szEdges, 5, szStack, szVisited ) == ResourceCatalogOk );
	assert( catalog.addResource( 10, 1, 100, ResourceSourceExternal ) == ResourceCatalogOk );
	assert( catalog.addResource( 11, 1, 0, ResourceSourceEmbedded ) == ResourceCatalogOk );
	assert( catalog.addResource( 12, 2, 120, ResourceSourceExternal ) == ResourceCatalogOk );
	assert( catalog.addResource( 10, 1, 100, ResourceSourceExternal ) == ResourceCatalogDuplicate );
	assert( catalog.addResource( 14, 1, 0, ResourceSourceExternal ) == ResourceCatalogInvalidArgument );
	assert( catalog.addDependency( 10, 11 ) == ResourceCatalogOk );
	assert( catalog.addDependency( 11, 12 ) == ResourceCatalogOk );
	assert( catalog.addDependency( 12, 10 ) == ResourceCatalogCyclic );
	assert( catalog.addDependency( 10, 11 ) == ResourceCatalogDuplicate );
	assert( catalog.addDependency( 10, 77 ) == ResourceCatalogNotFound );
	assert( catalog.addDependency( 12, 12 ) == ResourceCatalogCyclic );
	assert( catalog.getDependencyCount() == 2 );
	SIRResourceDependency edge = {};
	assert( catalog.dependencyAt( 1, &edge ) == ResourceCatalogOk );
	assert( edge.nOwnerId == 11 && edge.nTargetId == 12 );
	uint32_t nOrderCount = 0;
	assert( catalog.buildLoadOrder( nullptr, 0, &nOrderCount ) == ResourceCatalogOk );
	assert( nOrderCount == 3 );
	uint64_t szOrder[3] = { 999, 999, 999 };
	assert( catalog.buildLoadOrder( szOrder, 2, &nOrderCount ) == ResourceCatalogOutOfCapacity );
	assert( szOrder[0] == 999 && nOrderCount == 3 );
	assert( catalog.buildLoadOrder( szOrder, 3, &nOrderCount ) == ResourceCatalogOk );
	assert( szOrder[0] == 12 && szOrder[1] == 11 && szOrder[2] == 10 );
	const uint64_t nPreviousTarget = szEdges[0].nTargetId;
	szEdges[0].nTargetId = 9999;
	szOrder[0] = 111;
	assert( catalog.buildLoadOrder( szOrder, 3, &nOrderCount ) == ResourceCatalogNotFound );
	assert( szOrder[0] == 111 );
	szEdges[0].nTargetId = nPreviousTarget;
	const uint64_t nOriginalCycleTarget = szEdges[1].nTargetId;
	szEdges[1].nTargetId = 10;
	szOrder[0] = 444;
	assert( catalog.buildLoadOrder( szOrder, 3, &nOrderCount ) == ResourceCatalogCyclic );
	assert( szOrder[0] == 444 );
	szEdges[1].nTargetId = nOriginalCycleTarget;
	assert( catalog.buildLoadOrder( szOrder, 3, &nOrderCount ) == ResourceCatalogOk );
	assert( catalog.seal() == ResourceCatalogOk );
	assert( catalog.addResource( 17, 1, 170, ResourceSourceExternal ) == ResourceCatalogSealed );
	catalog.shutdown();
	return 0;
}
