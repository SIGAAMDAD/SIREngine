#include <Editor/Assets/SIRResourceCatalog.h>
#include <assert.h>

SIRResourceCatalog *sirEditorTestCatalog( void ) noexcept
{
	static SIRResourceEntry szEntries[4] = {};
	static SIRResourceDependency szDependencies[4] = {};
	static uint32_t szScratch[4] = {};
	static uint8_t szSeen[4] = {};
	static SIRResourceCatalog catalog;
	assert( catalog.initialize( szEntries, 4, szDependencies, 4, szScratch, szSeen ) == ResourceCatalogOk );
	assert( catalog.addResource( 11, 2, 101, ResourceSourceExternal ) == ResourceCatalogOk );
	assert( catalog.addResource( 22, 2, 102, ResourceSourceExternal ) == ResourceCatalogOk );
	assert( catalog.addDependency( 22, 11 ) == ResourceCatalogOk );
	assert( catalog.seal() == ResourceCatalogOk );
	return &catalog;
}
void sirEditorTestCatalogShutdown( SIRResourceCatalog *pCatalog ) noexcept
{
	pCatalog->shutdown();
}
