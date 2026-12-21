# Native editor authoring and scene intake tests.
add_executable(SIREditorGraphEditorModelTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorGraphEditorModelTests.cpp)
target_link_libraries(SIREditorGraphEditorModelTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.graph.fixture-transactions-and-arrangement COMMAND SIREditorGraphEditorModelTests)
sir_configure_owned_target(SIREditorGraphEditorModelTests)

add_executable(SIREditorViewportModelTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorViewportModelTests.cpp)
target_link_libraries(SIREditorViewportModelTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.viewport.camera-and-provider-validation COMMAND SIREditorViewportModelTests)
sir_configure_owned_target(SIREditorViewportModelTests)

add_executable(SIREditorAuthoringTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorAuthoringTests.cpp)
target_link_libraries(SIREditorAuthoringTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.authoring.transactions-and-virtual-list COMMAND SIREditorAuthoringTests)
sir_configure_owned_target(SIREditorAuthoringTests)

add_executable(SIREditorDrawPacketTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorDrawPacketTests.cpp)
target_link_libraries(SIREditorDrawPacketTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.rendering.draw-packet-abi COMMAND SIREditorDrawPacketTests)
sir_configure_owned_target(SIREditorDrawPacketTests)

add_executable(SIREditorWidgetTreeTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorWidgetTreeTests.cpp)
target_link_libraries(SIREditorWidgetTreeTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.ui.widget-tree-lifetime COMMAND SIREditorWidgetTreeTests)
sir_configure_owned_target(SIREditorWidgetTreeTests)

add_executable(SIREditorWidgetCatalogTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorWidgetCatalogTests.cpp)
target_link_libraries(SIREditorWidgetCatalogTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.ui.complete-widget-catalog COMMAND SIREditorWidgetCatalogTests)
sir_configure_owned_target(SIREditorWidgetCatalogTests)

add_executable(SIREditorServicesTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorServicesTests.cpp)
target_link_libraries(SIREditorServicesTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.services.command-search-selection-and-notices COMMAND SIREditorServicesTests)
sir_configure_owned_target(SIREditorServicesTests)

add_executable(SIREditorPersistenceTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorPersistenceTests.cpp)
target_link_libraries(SIREditorPersistenceTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.services.workspace-session-persistence COMMAND SIREditorPersistenceTests)
sir_configure_owned_target(SIREditorPersistenceTests)

add_executable(SIREditorDocumentServicesTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorDocumentServicesTests.cpp)
target_link_libraries(SIREditorDocumentServicesTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.services.document-clipboard-history-recovery COMMAND SIREditorDocumentServicesTests)
sir_configure_owned_target(SIREditorDocumentServicesTests)

add_executable(SIREditorAssetAuditTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorAssetAuditTests.cpp)
target_link_libraries(SIREditorAssetAuditTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.assets.audit-completeness-and-references COMMAND SIREditorAssetAuditTests)
sir_configure_owned_target(SIREditorAssetAuditTests)

add_executable(SIREditorContentBrowserModelTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorContentBrowserModelTests.cpp)
target_link_libraries(SIREditorContentBrowserModelTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.browser.model-navigation-and-capabilities COMMAND SIREditorContentBrowserModelTests)
sir_configure_owned_target(SIREditorContentBrowserModelTests)

add_executable(SIREditorBrowserCollectionsTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorBrowserCollectionsTests.cpp)
target_link_libraries(SIREditorBrowserCollectionsTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.browser.manual-and-smart-collections COMMAND SIREditorBrowserCollectionsTests)
sir_configure_owned_target(SIREditorBrowserCollectionsTests)

add_executable(SIREditorAssetIndexTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorAssetIndexTests.cpp)
target_link_libraries(SIREditorAssetIndexTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.browser.asset-index-query-and-revision COMMAND SIREditorAssetIndexTests)
sir_configure_owned_target(SIREditorAssetIndexTests)

add_executable(SIREditorDiagnosticsPortTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorDiagnosticsPortTests.cpp)
target_link_libraries(SIREditorDiagnosticsPortTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.diagnostics.snapshot-port COMMAND SIREditorDiagnosticsPortTests)
sir_configure_owned_target(SIREditorDiagnosticsPortTests)

add_executable(SIREditorBulkRenameModelTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorBulkRenameModelTests.cpp)
target_link_libraries(SIREditorBulkRenameModelTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.browser.bulk-rename-validation-and-receipts COMMAND SIREditorBulkRenameModelTests)
sir_configure_owned_target(SIREditorBulkRenameModelTests)

add_executable(SIREditorBackendStubTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorBackendStubTests.cpp)
target_link_libraries(SIREditorBackendStubTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.rendering.cpu-backend-stubs COMMAND SIREditorBackendStubTests)
sir_configure_owned_target(SIREditorBackendStubTests)

add_executable(SIREditorImGuiAllocatorTests
    ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorImGuiAllocatorTests.cpp
    ${PROJECT_SOURCE_DIR}/Source/Editor/ImGui/SIREditorImGuiAllocator.cpp)
target_link_libraries(SIREditorImGuiAllocatorTests PRIVATE SIR::Core)
add_test(NAME editor.ui.imgui-sir-allocator COMMAND SIREditorImGuiAllocatorTests)
sir_configure_owned_target(SIREditorImGuiAllocatorTests)

# Native Godot-scene hierarchy intake for the editor-only authoring bridge.
add_executable(SIREditorTextSceneTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorTextSceneTests.cpp)
target_link_libraries(SIREditorTextSceneTests PRIVATE SIR::EditorAuthoring)
target_compile_definitions(SIREditorTextSceneTests PRIVATE
    SIR_EDITOR_TEST_SCENE="${PROJECT_SOURCE_DIR}/Tests/Fixtures/Editor/SourceGodotGetNode.tscn"
    SIR_EDITOR_TEST_UI_SCENE="${PROJECT_SOURCE_DIR}/Tests/Fixtures/Editor/SourceGodotUI.tscn")
add_test(NAME editor.authoring.godot-text-scene COMMAND SIREditorTextSceneTests)
sir_configure_owned_target(SIREditorTextSceneTests)

# Read-only external and embedded resource-dependency validation.
add_executable(SIREditorTextResourcesTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorTextResourcesTests.cpp)
target_link_libraries(SIREditorTextResourcesTests PRIVATE SIR::EditorAuthoring)
target_compile_definitions(SIREditorTextResourcesTests PRIVATE
    SIR_EDITOR_TEST_UI_SCENE="${PROJECT_SOURCE_DIR}/Tests/Fixtures/Editor/SourceGodotUI.tscn")
add_test(NAME editor.authoring.godot-text-resources COMMAND SIREditorTextResourcesTests)
sir_configure_owned_target(SIREditorTextResourcesTests)

# Editor-only scene tree projection, source ordering and virtualized layout.
add_executable(SIREditorHierarchyModelTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorHierarchyModelTests.cpp)
target_link_libraries(SIREditorHierarchyModelTests PRIVATE SIR::EditorAuthoring)
target_compile_definitions(SIREditorHierarchyModelTests PRIVATE
    SIR_EDITOR_TEST_UI_SCENE="${PROJECT_SOURCE_DIR}/Tests/Fixtures/Editor/SourceGodotUI.tscn")
add_test(NAME editor.authoring.hierarchy-view-model COMMAND SIREditorHierarchyModelTests)
sir_configure_owned_target(SIREditorHierarchyModelTests)

# Bounded scene-tree presentation over immutable revisioned node views.
add_executable(SIREditorSceneTreePresentationTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorSceneTreePresentationTests.cpp)
target_link_libraries(SIREditorSceneTreePresentationTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.authoring.scene-tree-presentation COMMAND SIREditorSceneTreePresentationTests)
sir_configure_owned_target(SIREditorSceneTreePresentationTests)

# Native editor workspace and executable bootstrap over the Godot text-scene intake.
add_executable(SIREditorSceneWorkspaceTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorSceneWorkspaceTests.cpp)
target_link_libraries(SIREditorSceneWorkspaceTests PRIVATE SIR::EditorAuthoring)
target_compile_definitions(SIREditorSceneWorkspaceTests PRIVATE
    SIR_EDITOR_TEST_UI_SCENE="${PROJECT_SOURCE_DIR}/Tests/Fixtures/Editor/SourceGodotUI.tscn")
add_test(NAME editor.host.scene-workspace COMMAND SIREditorSceneWorkspaceTests)
sir_configure_owned_target(SIREditorSceneWorkspaceTests)

add_test(NAME editor.host.version COMMAND SIREditor --version)
set_tests_properties(editor.host.version PROPERTIES PASS_REGULAR_EXPRESSION "SIREditor native scene host")
add_test(NAME editor.host.inspect-scene COMMAND SIREditor --inspect-scene
    "${PROJECT_SOURCE_DIR}/Tests/Fixtures/Editor/SourceGodotUI.tscn")
set_tests_properties(editor.host.inspect-scene PROPERTIES PASS_REGULAR_EXPRESSION "Nodes: 5")
add_test(NAME editor.host.missing-scene COMMAND SIREditor --inspect-scene
    "${PROJECT_SOURCE_DIR}/Tests/Fixtures/Editor/does-not-exist.tscn")
set_tests_properties(editor.host.missing-scene PROPERTIES WILL_FAIL TRUE)

# Source-backed node-property index feeding the read-only native Details dock.
add_executable(SIREditorTextPropertiesTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorTextPropertiesTests.cpp)
target_link_libraries(SIREditorTextPropertiesTests PRIVATE SIR::EditorAuthoring)
target_compile_definitions(SIREditorTextPropertiesTests PRIVATE
    SIR_EDITOR_TEST_UI_SCENE="${PROJECT_SOURCE_DIR}/Tests/Fixtures/Editor/SourceGodotUI.tscn")
add_test(NAME editor.authoring.source-properties COMMAND SIREditorTextPropertiesTests)
sir_configure_owned_target(SIREditorTextPropertiesTests)


# SIREngine native object/type/property reflection and generation-safe handles.
add_executable(SIRObjectRegistryTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIRObjectRegistryTests.cpp)
target_link_libraries(SIRObjectRegistryTests PRIVATE SIR::Core)
add_test(NAME core.objects.registry-and-lifetime COMMAND SIRObjectRegistryTests)
sir_configure_owned_target(SIRObjectRegistryTests)

# Typed authored property changes share the scene document's undo/redo journal.
add_executable(SIREditorPropertyEditorModelTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorPropertyEditorModelTests.cpp)
target_link_libraries(SIREditorPropertyEditorModelTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.inspector.multi-object-property-history COMMAND SIREditorPropertyEditorModelTests)
sir_configure_owned_target(SIREditorPropertyEditorModelTests)

add_executable(SIREditorTypedPropertyTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorTypedPropertyTests.cpp)
target_link_libraries(SIREditorTypedPropertyTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.authoring.typed-property-transactions COMMAND SIREditorTypedPropertyTests)
sir_configure_owned_target(SIREditorTypedPropertyTests)

# Deterministic differential property-state machine: 2500 mixed valid/invalid transactions.
add_executable(SIREditorPropertyStressTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorPropertyStressTests.cpp)
target_link_libraries(SIREditorPropertyStressTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.authoring.property-journal-stress COMMAND SIREditorPropertyStressTests)
sir_configure_owned_target(SIREditorPropertyStressTests)

# Native SIREngine resource identity and dependency DAG without a foreign loader.
add_executable(SIRResourceCatalogTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIRResourceCatalogTests.cpp)
target_link_libraries(SIRResourceCatalogTests PRIVATE SIR::Resources)
add_test(NAME resources.catalog.dependency-validation COMMAND SIRResourceCatalogTests)
sir_configure_owned_target(SIRResourceCatalogTests)

# Allocation-free typed text-scene scalar conversion and precision roundtrips.
add_executable(SIREditorScalarCodecTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorScalarCodecTests.cpp)
target_link_libraries(SIREditorScalarCodecTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.scene.typed-scalar-codec COMMAND SIREditorScalarCodecTests)
sir_configure_owned_target(SIREditorScalarCodecTests)

# Bound native typed-property edit import, undo and lossless text-scene export.
add_executable(SIREditorScalarBindingTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorScalarBindingTests.cpp)
target_link_libraries(SIREditorScalarBindingTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.scene.typed-scalar-binding COMMAND SIREditorScalarBindingTests)
sir_configure_owned_target(SIREditorScalarBindingTests)

# Independent reference graph validates resource DAG, duplicate, and cycle checks.
add_executable(SIRResourceCatalogDifferentialTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIRResourceCatalogDifferentialTests.cpp)
target_link_libraries(SIRResourceCatalogDifferentialTests PRIVATE SIR::Resources)
add_test(NAME resources.catalog.differential-dag COMMAND SIRResourceCatalogDifferentialTests)
sir_configure_owned_target(SIRResourceCatalogDifferentialTests)

# Full source fixture: reflect, import, edit, undo/redo, losslessly serialize and reopen.
add_executable(SIREditorRealSceneScalarRoundtripTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorRealSceneScalarRoundtripTests.cpp)
target_link_libraries(SIREditorRealSceneScalarRoundtripTests PRIVATE SIR::EditorAuthoring)
target_compile_definitions(SIREditorRealSceneScalarRoundtripTests PRIVATE
    SIR_EDITOR_TEST_UI_SCENE="${PROJECT_SOURCE_DIR}/Tests/Fixtures/Editor/SourceGodotUI.tscn")
add_test(NAME editor.scene.real-fixture-scalar-roundtrip COMMAND SIREditorRealSceneScalarRoundtripTests)
sir_configure_owned_target(SIREditorRealSceneScalarRoundtripTests)

# Real crash-conscious scene file replacement, staging collisions and failed rename.
add_executable(SIREditorFileSaveTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorFileSaveTests.cpp)
target_link_libraries(SIREditorFileSaveTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.scene.atomic-file-save COMMAND SIREditorFileSaveTests)
sir_configure_owned_target(SIREditorFileSaveTests)

# Source-format scalar edit preservation and fail-closed writer.
add_executable(SIREditorTextWriterTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorTextWriterTests.cpp)
target_link_libraries(SIREditorTextWriterTests PRIVATE SIR::EditorAuthoring)
target_compile_definitions(SIREditorTextWriterTests PRIVATE
    SIR_EDITOR_TEST_UI_SCENE="${PROJECT_SOURCE_DIR}/Tests/Fixtures/Editor/SourceGodotUI.tscn")
add_test(NAME editor.scene.text-scalar-writer COMMAND SIREditorTextWriterTests)
sir_configure_owned_target(SIREditorTextWriterTests)

# Retained SIREngine-native control hierarchy, focus, layout, clipping and input.
add_executable(SIRControlTreeTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIRControlTreeTests.cpp)
target_link_libraries(SIRControlTreeTests PRIVATE SIR::UI)
add_test(NAME ui.controls.layout-and-focus COMMAND SIRControlTreeTests)
sir_configure_owned_target(SIRControlTreeTests)

# Platform-owned bounded binary file reading, regular-file rejection and capacity gates.
add_executable(SIRFileSystemReadTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIRFileSystemReadTests.cpp)
target_link_libraries(SIRFileSystemReadTests PRIVATE SIR::Core)
add_test(NAME core.platform.file-read COMMAND SIRFileSystemReadTests)
sir_configure_owned_target(SIRFileSystemReadTests)

# Source-backed resource references and embedded-resource dependency ownership.
add_executable(SIREditorResourceReferencesTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorResourceReferencesTests.cpp)
target_link_libraries(SIREditorResourceReferencesTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.scene.resource-reference-index COMMAND SIREditorResourceReferencesTests)
sir_configure_owned_target(SIREditorResourceReferencesTests)

# Canonical scene resource identity and dependency import into SIRResourceCatalog.
add_executable(SIREditorCatalogBridgeTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorCatalogBridgeTests.cpp)
target_link_libraries(SIREditorCatalogBridgeTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.scene.resource-catalog-bridge COMMAND SIREditorCatalogBridgeTests)
sir_configure_owned_target(SIREditorCatalogBridgeTests)

add_executable(SIREditorApplicationTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorApplicationTests.cpp)
target_link_libraries(SIREditorApplicationTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.system.lifecycle COMMAND SIREditorApplicationTests)
sir_configure_owned_target(SIREditorApplicationTests)

add_test(NAME editor.host.headless-loop COMMAND SIREditor --headless-frames 3)
set_tests_properties(editor.host.headless-loop PROPERTIES PASS_REGULAR_EXPRESSION "SIREditor frames: 3")
add_test(NAME editor.host.reject-unbounded-loop COMMAND SIREditor --headless-frames 0)
set_tests_properties(editor.host.reject-unbounded-loop PROPERTIES WILL_FAIL TRUE)

add_executable(SIREditorDockLayoutTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorDockLayoutTests.cpp)
target_link_libraries(SIREditorDockLayoutTests PRIVATE SIR::EditorAuthoring SIR::UI)
add_test(NAME editor.ui.dock-layout COMMAND SIREditorDockLayoutTests)
sir_configure_owned_target(SIREditorDockLayoutTests)

add_executable(SIREditorWorkflowTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorWorkflowTests.cpp)
target_link_libraries(SIREditorWorkflowTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.workflow.standard-actions COMMAND SIREditorWorkflowTests)
sir_configure_owned_target(SIREditorWorkflowTests)

add_executable(SIREditorResourceGraphBridgeTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorResourceGraphBridgeTests.cpp ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorResourceGraphCatalogFixture.cpp)
target_link_libraries(SIREditorResourceGraphBridgeTests PRIVATE SIR::EditorAuthoring SIR::Resources)
add_test(NAME editor.resources.grdg-bridge COMMAND SIREditorResourceGraphBridgeTests)
sir_configure_owned_target(SIREditorResourceGraphBridgeTests)

add_executable(SIREditorObjectInspectorTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorObjectInspectorTests.cpp)
target_link_libraries(SIREditorObjectInspectorTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.objects.inherited-inspector COMMAND SIREditorObjectInspectorTests)
sir_configure_owned_target(SIREditorObjectInspectorTests)

if(EXISTS "${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorAuthoringSessionTests.cpp")
add_executable(SIREditorAuthoringSessionTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorAuthoringSessionTests.cpp)
target_link_libraries(SIREditorAuthoringSessionTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.authoring.bound-session COMMAND SIREditorAuthoringSessionTests)
sir_configure_owned_target(SIREditorAuthoringSessionTests)
else()
    message(WARNING "SIREditorAuthoringSessionTests not registered: test source is missing")
endif()

add_executable(SIREditorComplexWriterTests ${PROJECT_SOURCE_DIR}/Tests/Unit/SIREditorComplexWriterTests.cpp)
target_link_libraries(SIREditorComplexWriterTests PRIVATE SIR::EditorAuthoring)
add_test(NAME editor.scene.complex-source-writer COMMAND SIREditorComplexWriterTests)
sir_configure_owned_target(SIREditorComplexWriterTests)

add_test(NAME editor.host.headless-scene-loop COMMAND SIREditor --headless-scene
    "${PROJECT_SOURCE_DIR}/Tests/Fixtures/Editor/SourceGodotUI.tscn" 4)
set_tests_properties(editor.host.headless-scene-loop PROPERTIES PASS_REGULAR_EXPRESSION "SIREditor scene frames: 4, nodes: 5")
add_test(NAME editor.host.headless-scene-missing COMMAND SIREditor --headless-scene
    "${PROJECT_SOURCE_DIR}/Tests/Fixtures/Editor/does-not-exist.tscn" 4)
set_tests_properties(editor.host.headless-scene-missing PROPERTIES WILL_FAIL TRUE)
