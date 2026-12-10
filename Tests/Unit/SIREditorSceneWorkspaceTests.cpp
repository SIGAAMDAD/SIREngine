#include <Editor/Host/SIREditorSceneWorkspace.h>

#include <Core/Memory/SIRMemoryManager.h>
#include <Core/Memory/SIRMemorySegment.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void sirTestSceneWorkspace( void )
{
	constexpr uint64_t N_MIB = UINT64_C( 1024 ) * 1024;
	SIRMemoryManager memory;
	const SIRMemoryConfig config = { 128 * N_MIB, 64 * N_MIB, 2 * N_MIB, 2 };
	assert( memory.init( config ) );
	SIRMemorySegment *pSegment = memory.createSegment( "EditorTest", 96 * N_MIB, 56 * N_MIB, MemoryDomainEditor );
	assert( pSegment != nullptr );

	SIREditorSceneWorkspace workspace;
	assert( workspace.openTextSource( nullptr, 4 ) == EditorWorkspaceNotInitialized );
	assert( workspace.initialize( pSegment ) );
	assert( !workspace.initialize( pSegment ) );
	assert( workspace.openTextSource( nullptr, 3 ) == EditorWorkspaceInvalidArgument );
	assert( workspace.openTextSource( "", 0 ) == EditorWorkspaceInvalidArgument );

	const char szInvalidScene[] = "[gd_scene format=3]\n[node name=\"Root\" type=\"SIRNode\"]\n"
	                              "[node name=\"Orphan\" type=\"SIRNode\" parent=\"Missing\"]\n";
	assert( workspace.openTextSource( szInvalidScene, sizeof( szInvalidScene ) - 1 ) == EditorWorkspaceInvalidScene );
	assert( !workspace.isOpen() );
	assert( workspace.getSource() == nullptr );
	assert( workspace.getErrorLine() > 0 );

	const char szInvalidResource[] = "[gd_scene format=3]\n[node name=\"Root\" type=\"SIRNode\"]\n"
	                                 "script = ExtResource(\"absent\")\n";
	assert( workspace.openTextSource( szInvalidResource, sizeof( szInvalidResource ) - 1 ) == EditorWorkspaceInvalidResources );
	assert( !workspace.isOpen() );
	assert( workspace.getErrorLine() > 0 );

	const char szValid[] = "[gd_scene format=3]\n"
	                       "[ext_resource type=\"Script\" path=\"res://script.gd\" id=\"1_a\"]\n"
	                       "[node name=\"Root\" type=\"SIRNode\" unique_id=1]\n"
	                       "script = ExtResource(\"1_a\")\n"
	                       "[node name=\"Child\" type=\"Node2D\" parent=\".\" unique_id=2]\n";
	assert( workspace.openTextSource( szValid, sizeof( szValid ) - 1 ) == EditorWorkspaceOk );
	assert( workspace.isOpen() );
	assert( workspace.getSourceBytes() == sizeof( szValid ) - 1 );
	assert( workspace.getSceneIndex().nNodeCount == 2 );
	assert( workspace.getResourceIndex().nCount == 1 );
	assert( workspace.getResourceReferenceCount() == 1 );
	assert( workspace.getResourceReferences() != nullptr );
	assert( workspace.getResourceReferences()[0].nOwnerKey == 0 );
	assert( workspace.getResourceReferences()[0].iTargetResource == 0 );
	assert( workspace.getResourceReferences()[0].nTargetKey == workspace.getResourceIndex().pResources[0].nStableKey );
	assert( workspace.getHierarchy().getVisibleCount() == 2 );
	assert( workspace.getDocument().getRevision() == 2 );
	assert( workspace.getSceneIndex().storage.pNodes[1].node.nParentId == workspace.getSceneIndex().storage.pNodes[0].node.nId );
	assert( workspace.openTextSource( szValid, sizeof( szValid ) - 1 ) == EditorWorkspaceAlreadyOpen );

	const uint64_t nRoot = workspace.getSceneIndex().storage.pNodes[0].node.nId;
	const uint64_t nChild = workspace.getSceneIndex().storage.pNodes[1].node.nId;
	assert( workspace.getHierarchy().setSelected( workspace.getDocument(), nChild ) == EditorHierarchyOk );
	assert( workspace.getHierarchy().getSelectedId() == nChild );
	assert( workspace.getHierarchy().setExpanded( workspace.getDocument(), nRoot, false ) == EditorHierarchyOk );
	assert( workspace.getHierarchy().getVisibleCount() == 1 );

	// Source-backed editor nodes now have native typed property journal storage.
	SIRObjectTypeDescriptor szTypes[1] = {};
	SIRObjectPropertyDescriptor szDescriptors[1] = {};
	SIRObjectRegistry registry;
	assert( registry.initialize( szTypes, 1, szDescriptors, 1 ) == ObjectOk );
	SIREditorNode root = {};
	assert( workspace.getDocument().findNode( nRoot, &root ) == EditorOk );
	assert( registry.registerType( { root.nTypeId, 0, 11 } ) == ObjectOk );
	assert( registry.registerProperty( { 17, root.nTypeId, 17, PropertyUint64, {} } ) == ObjectOk );
	assert( registry.seal() == ObjectOk );
	assert( workspace.getDocument().setPropertyRegistry( &registry ) == EditorOk );
	SIREditorProperty property = {};
	property.nNodeId = nRoot;
	property.nPropertyId = 17;
	property.value.eKind = PropertyUint64;
	property.value.nPayload = 123;
	assert( workspace.getDocument().beginEdit( workspace.getDocument().getRevision() ) == EditorOk );
	assert( workspace.getDocument().queueSetProperty( property ) == EditorOk );
	assert( workspace.getDocument().commitEdit() == EditorOk );
	SIRPropertyValue found = {};
	assert( workspace.getDocument().findProperty( nRoot, 17, &found ) == EditorOk );
	assert( found.nPayload == 123 );
	assert( workspace.getDocument().undo() == EditorOk );
	assert( workspace.getDocument().findProperty( nRoot, 17, &found ) == EditorNotFound );
	assert( workspace.getDocument().redo() == EditorOk );
	assert( workspace.getDocument().findProperty( nRoot, 17, &found ) == EditorOk );
	workspace.close();
	registry.shutdown();
	assert( !workspace.isOpen() );
	assert( workspace.getSource() == nullptr );
	assert( workspace.getResourceIndex().nCount == 0 );
	assert( workspace.getResourceReferenceCount() == 0 );
	assert( workspace.getResourceReferences() == nullptr );
	assert( workspace.getHierarchy().getVisibleCount() == 0 );

	// Embedded-resource references carry their owning resource identity.
	const char szDependencies[] = "[gd_scene format=3]\n"
	                              "[ext_resource type=\"Script\" path=\"res://script.gd\" id=\"external\"]\n"
	                              "[sub_resource type=\"Resource\" id=\"embedded\"]\n"
	                              "script = ExtResource(\"external\")\n"
	                              "[node name=\"Root\" type=\"SIRNode\"]\n"
	                              "material = SubResource(\"embedded\")\n";
	assert( workspace.openTextSource( szDependencies, sizeof( szDependencies ) - 1 ) == EditorWorkspaceOk );
	assert( workspace.getResourceIndex().nCount == 2 );
	assert( workspace.getResourceReferenceCount() == 2 );
	const SIREditorResourceReference *pRefs = workspace.getResourceReferences();
	assert( pRefs != nullptr );
	assert( pRefs[0].nOwnerKey == workspace.getResourceIndex().pResources[1].nStableKey );
	assert( pRefs[0].nTargetKey == workspace.getResourceIndex().pResources[0].nStableKey );
	assert( pRefs[1].nOwnerKey == 0 );
	assert( pRefs[1].nTargetKey == workspace.getResourceIndex().pResources[1].nStableKey );
	// Import the workspace's real source records through the sole resource
	// catalog. Caller identities remain authoritative and survive scene close.
	SIREditorCatalogIdentity szIdentities[2] = { { 101, 501, 7 }, { 202, 0, 8 } };
	SIRResourceEntry szEntries[2] = {};
	SIRResourceDependency szCatalogDependencies[2] = {};
	uint32_t szCatalogScratch[2] = {};
	uint8_t szCatalogSeen[2] = {};
	SIRResourceCatalog catalog;
	SIREditorCatalogBuildRequest importRequest = {};
	importRequest.pIdentities = szIdentities;
	importRequest.nIdentityCount = 2;
	importRequest.pCatalog = &catalog;
	importRequest.pEntries = szEntries;
	importRequest.pDependencies = szCatalogDependencies;
	importRequest.pScratch = szCatalogScratch;
	importRequest.pSeen = szCatalogSeen;
	importRequest.nEntryCapacity = 2;
	importRequest.nDependencyCapacity = 2;

	importRequest.nIdentityCount = 1;
	assert( workspace.buildResourceCatalog( importRequest ) == EditorCatalogInvalidSource );
	importRequest.nIdentityCount = 2;
	szIdentities[1].nCanonicalId = 101;
	assert( workspace.buildResourceCatalog( importRequest ) == EditorCatalogInvalidIdentity );
	szIdentities[1].nCanonicalId = 202;
	importRequest.nDependencyCapacity = 0;
	assert( workspace.buildResourceCatalog( importRequest ) == EditorCatalogOutOfCapacity );
	importRequest.nDependencyCapacity = 2;
	assert( workspace.buildResourceCatalog( importRequest ) == EditorCatalogOk );
	assert( catalog.getResourceCount() == 2 );
	assert( catalog.getDependencyCount() == 1 );
	uint64_t szLoadOrder[2] = {};
	uint32_t nLoadCount = 0;
	assert( catalog.buildLoadOrder( szLoadOrder, 2, &nLoadCount ) == ResourceCatalogOk );
	assert( nLoadCount == 2 && szLoadOrder[0] == 101 && szLoadOrder[1] == 202 );
	assert( pRefs[0].nCallOffset < pRefs[1].nCallOffset );
	workspace.close();
	assert( workspace.getResourceReferenceCount() == 0 );
	assert( workspace.getResourceReferences() == nullptr );
	assert( workspace.buildResourceCatalog( importRequest ) == EditorCatalogInvalidSource );
	assert( catalog.buildLoadOrder( szLoadOrder, 2, &nLoadCount ) == ResourceCatalogOk );
	assert( nLoadCount == 2 && szLoadOrder[0] == 101 && szLoadOrder[1] == 202 );
	catalog.shutdown();

	// Bracketed source inside a multiline property is data, not a node or
	// resource declaration. The allocation pre-scan must match the parser.
	const char szQuotedTags[] = "[gd_scene format=3]\n[node name=\"Root\" type=\"SIRNode\"]\n"
	                            "description = \"first line\n"
	                            "[node name=\\\"Phantom\\\" type=\\\"SIRNode\\\"]\n"
	                            "[ext_resource type=\\\"Script\\\" path=\\\"res://phantom.gd\\\" id=\\\"fake\\\"]\n"
	                            "last line\"\n";
	assert( workspace.openTextSource( szQuotedTags, sizeof( szQuotedTags ) - 1 ) == EditorWorkspaceOk );
	assert( workspace.getSceneIndex().nNodeCount == 1 );
	assert( workspace.getSceneIndex().storage.nNodeCapacity == 1 );
	assert( workspace.getResourceIndex().nCount == 0 );
	assert( workspace.getResourceIndex().nCapacity == 1 );
	workspace.close();

	// A resource-free scene has no reference-array allocation.
	const char szWithoutResources[] = "[gd_scene format=3]\n[node name=\"Root\" type=\"SIRNode\"]\n";
	assert( workspace.openTextSource( szWithoutResources, sizeof( szWithoutResources ) - 1 ) == EditorWorkspaceOk );
	assert( workspace.getResourceReferenceCount() == 0 );
	assert( workspace.getResourceReferences() == nullptr );
	workspace.close();

	assert( workspace.openTextFile( SIR_EDITOR_TEST_UI_SCENE ) == EditorWorkspaceOk );
	assert( workspace.getSceneIndex().nNodeCount == 5 );
	assert( workspace.getResourceIndex().nCount == 1 );
	assert( workspace.getHierarchy().getVisibleCount() == 2 );
	assert( workspace.getErrorLine() == 0 );
	assert( workspace.getSourceBytes() > 0 );
	assert( workspace.getSource()[workspace.getSourceBytes()] == '\0' );
	assert( workspace.openTextFile( SIR_EDITOR_TEST_UI_SCENE ) == EditorWorkspaceAlreadyOpen );
	workspace.close();

	// Platform reader rejects missing, malformed and nonregular scene sources.
	assert( workspace.openTextFile( nullptr ) == EditorWorkspaceInvalidArgument );
	assert( workspace.openTextFile( "" ) == EditorWorkspaceInvalidArgument );
	assert( workspace.openTextFile( "." ) == EditorWorkspaceFileIo );
	assert( !workspace.isOpen() );
	assert( workspace.getSource() == nullptr );
	assert( workspace.openTextFile( "SIREditor/nonexistent_scene_9802.tscn" ) == EditorWorkspaceFileIo );
	assert( !workspace.isOpen() );
	assert( workspace.getSourceBytes() == 0 );
	assert( workspace.getResourceReferenceCount() == 0 );
	assert( workspace.getResourceReferences() == nullptr );
	assert( workspace.getDocument().getRevision() == 0 );
	assert( workspace.openTextFile( SIR_EDITOR_TEST_UI_SCENE ) == EditorWorkspaceOk );
	workspace.close();

	assert( workspace.shutdown() );
	assert( workspace.shutdown() );
	memory.shutdown();
}

int main( void )
{
	sirTestSceneWorkspace();
	puts( "PASS: editor scene workspace integration" );
	return 0;
}
