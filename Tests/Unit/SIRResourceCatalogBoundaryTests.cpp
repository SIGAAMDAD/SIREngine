/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v2. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#include <Editor/Assets/SIRResourceCatalog.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static void sirCatalogRequire( bool bCondition, uint32_t nLine ) noexcept
{
	if ( !bCondition ) {
		fprintf( stderr, "catalog boundary test failed at line %u\n", nLine );
		abort();
	}
}

#define REQUIRE( condition ) sirCatalogRequire( ( condition ), __LINE__ )

int main( void )
{
	SIRResourceEntry entries[3] = {};
	SIRResourceDependency edges[3] = {};
	uint32_t scratch[3] = {};
	uint8_t seen[3] = {};
	SIRResourceCatalog catalog;
	SIRResourceEntry found = {};
	SIRResourceDependency foundEdge = {};
	uint32_t nCount = 0;
	uint64_t order[3] = { 99, 99, 99 };

	REQUIRE( catalog.addResource( 1, 1, 1, ResourceSourceExternal ) == ResourceCatalogUninitialized );
	REQUIRE( catalog.addDependency( 1, 2 ) == ResourceCatalogUninitialized );
	REQUIRE( catalog.findResource( 1, &found ) == ResourceCatalogUninitialized );
	REQUIRE( catalog.dependencyAt( 0, &foundEdge ) == ResourceCatalogUninitialized );
	REQUIRE( catalog.buildLoadOrder( order, 3, &nCount ) == ResourceCatalogUninitialized );
	REQUIRE( catalog.seal() == ResourceCatalogUninitialized );
	REQUIRE( catalog.initialize( nullptr, 3, edges, 3, scratch, seen ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.initialize( entries, 0, edges, 3, scratch, seen ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.initialize( entries, 3, nullptr, 3, scratch, seen ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.initialize( entries, 3, edges, 0, scratch, seen ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.initialize( entries, 3, edges, 3, nullptr, seen ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.initialize( entries, 3, edges, 3, scratch, nullptr ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.initialize( entries, UINT32_MAX, edges, 3, scratch, seen ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.initialize( entries, 3, edges, UINT32_MAX, scratch, seen ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.initialize( entries, 3, edges, 3, scratch, seen ) == ResourceCatalogOk );
	REQUIRE( catalog.initialize( entries, 3, edges, 3, scratch, seen ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.getResourceCount() == 0 && catalog.getDependencyCount() == 0 );
	REQUIRE( catalog.buildLoadOrder( nullptr, 0, &nCount ) == ResourceCatalogOk && nCount == 0 );
	REQUIRE( catalog.buildLoadOrder( nullptr, 0, nullptr ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.buildLoadOrder( nullptr, 1, &nCount ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.findResource( 0, &found ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.findResource( 1, nullptr ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.findResource( 1, &found ) == ResourceCatalogNotFound );
	REQUIRE( catalog.dependencyAt( 0, nullptr ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.dependencyAt( 0, &foundEdge ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.addResource( 0, 1, 1, ResourceSourceExternal ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.addResource( 1, 0, 1, ResourceSourceExternal ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.addResource( 1, 1, 0, ResourceSourceExternal ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.addResource( 1, 1, 1, ( sirResourceSource_t )0 ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.addResource( 1, 1, 0, ResourceSourceEmbedded ) == ResourceCatalogOk );
	REQUIRE( catalog.addResource( 1, 1, 1, ResourceSourceExternal ) == ResourceCatalogDuplicate );
	REQUIRE( catalog.addResource( 2, 1, 20, ResourceSourceExternal ) == ResourceCatalogOk );
	REQUIRE( catalog.addResource( 3, 1, 30, ResourceSourceExternal ) == ResourceCatalogOk );
	REQUIRE( catalog.addResource( 4, 1, 40, ResourceSourceExternal ) == ResourceCatalogOutOfCapacity );
	REQUIRE( catalog.findResource( 2, &found ) == ResourceCatalogOk && found.nId == 2 );
	REQUIRE( catalog.addDependency( 0, 1 ) == ResourceCatalogNotFound );
	REQUIRE( catalog.addDependency( 1, 0 ) == ResourceCatalogNotFound );
	REQUIRE( catalog.addDependency( 10, 1 ) == ResourceCatalogNotFound );
	REQUIRE( catalog.addDependency( 1, 10 ) == ResourceCatalogNotFound );
	REQUIRE( catalog.addDependency( 1, 1 ) == ResourceCatalogCyclic );
	REQUIRE( catalog.addDependency( 1, 2 ) == ResourceCatalogOk );
	REQUIRE( catalog.addDependency( 1, 2 ) == ResourceCatalogDuplicate );
	REQUIRE( catalog.addDependency( 2, 1 ) == ResourceCatalogCyclic );
	REQUIRE( catalog.addDependency( 2, 3 ) == ResourceCatalogOk );
	REQUIRE( catalog.addDependency( 3, 1 ) == ResourceCatalogCyclic );
	REQUIRE( catalog.addDependency( 1, 3 ) == ResourceCatalogOk );
	REQUIRE( catalog.addDependency( 3, 2 ) == ResourceCatalogOutOfCapacity );
	REQUIRE( catalog.getDependencyCount() == 3 );
	REQUIRE( catalog.dependencyAt( 2, &foundEdge ) == ResourceCatalogOk && foundEdge.nTargetId == 3 );
	REQUIRE( catalog.dependencyAt( 3, &foundEdge ) == ResourceCatalogInvalidArgument );
	REQUIRE( catalog.buildLoadOrder( nullptr, 0, &nCount ) == ResourceCatalogOk && nCount == 3 );
	REQUIRE( catalog.buildLoadOrder( order, 2, &nCount ) == ResourceCatalogOutOfCapacity );
	REQUIRE( order[0] == 99 && order[1] == 99 );
	REQUIRE( catalog.buildLoadOrder( order, 3, &nCount ) == ResourceCatalogOk );
	REQUIRE( order[0] == 3 && order[1] == 2 && order[2] == 1 );

	const uint64_t nTarget = edges[0].nTargetId;
	edges[0].nTargetId = 400;
	order[0] = 77;
	REQUIRE( catalog.buildLoadOrder( order, 3, &nCount ) == ResourceCatalogNotFound );
	REQUIRE( order[0] == 77 );
	edges[0].nTargetId = nTarget;
	// Manually corrupt a caller-owned edge array to create an impossible cycle.
	edges[2].nOwnerId = 3;
	edges[2].nTargetId = 1;
	REQUIRE( catalog.buildLoadOrder( order, 3, &nCount ) == ResourceCatalogCyclic );
	REQUIRE( order[0] == 77 );
	REQUIRE( catalog.seal() == ResourceCatalogOk );
	REQUIRE( catalog.addResource( 4, 1, 40, ResourceSourceExternal ) == ResourceCatalogSealed );
	REQUIRE( catalog.addDependency( 2, 1 ) == ResourceCatalogSealed );
	catalog.shutdown();
	REQUIRE( catalog.getResourceCount() == 0 && catalog.getDependencyCount() == 0 );
	REQUIRE( catalog.seal() == ResourceCatalogUninitialized );
	return 0;
}
