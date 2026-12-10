#include <Resources/SIRResourceGraph.h>
#include <Resources/SIRResourceViews.h>
#include <Renderer/SIRRenderResourceViews.h>
#include <Physics/SIRPhysicsResourceViews.h>

static_assert( SIRGeometryResourceView::RESOURCE_KIND == SIRResourceKind::ResourceKindGeometry, "Kind mismatch" );
static_assert( SIRRenderMeshView::RESOURCE_KIND == SIRResourceKind::ResourceKindGeometry, "Projection must retain canonical kind" );
static_assert( SIRCollisionMeshView::RESOURCE_KIND == SIRResourceKind::ResourceKindGeometry, "Projection must retain canonical kind" );
static_assert( sizeof( SIRResourceHandle ) == 16, "SIRHandle format changed" );
