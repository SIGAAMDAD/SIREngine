/* MPL-2.0; see repository LICENSE. */
#include "SIREditorViewportModel.h"

#include <cmath>

namespace
{
constexpr double SIR_VIEWPORT_MIN_CAMERA_SPEED = 0.01;
constexpr double SIR_VIEWPORT_MAX_CAMERA_SPEED = 1000.0;
constexpr double SIR_VIEWPORT_FRAME_MARGIN = 1.1;
constexpr double SIR_VIEWPORT_MIN_FRAME_RADIUS = 0.05;
constexpr double SIR_HALF_DEGREES_TO_RADIANS = 0.008726646259971648;

bool positive( double value ) noexcept
{
	return std::isfinite( value ) && value > 0.0;
}

bool finitePoint( const SIREditorViewportPoint& point ) noexcept
{
	return std::isfinite( point.x ) && std::isfinite( point.y ) && std::isfinite( point.z );
}

bool samePoint( const SIREditorViewportPoint& lhs, const SIREditorViewportPoint& rhs ) noexcept
{
	return lhs.x == rhs.x && lhs.y == rhs.y && lhs.z == rhs.z;
}

bool samePose( const SIREditorCameraPose& lhs, const SIREditorCameraPose& rhs ) noexcept
{
	return samePoint( lhs.Center, rhs.Center ) && samePoint( lhs.Outward, rhs.Outward ) && samePoint( lhs.Up, rhs.Up ) && lhs.Distance == rhs.Distance &&
		   lhs.VerticalFovDegrees == rhs.VerticalFovDegrees && lhs.OrthoHeight == rhs.OrthoHeight && lhs.Projection == rhs.Projection;
}

double dot( const SIREditorViewportPoint& lhs, const SIREditorViewportPoint& rhs ) noexcept
{
	return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z;
}

bool validPose( const SIREditorCameraPose& pose ) noexcept
{
	if ( !finitePoint( pose.Center ) || !finitePoint( pose.Outward ) || !finitePoint( pose.Up ) || !positive( pose.Distance ) ||
		 !positive( pose.OrthoHeight ) || !positive( pose.VerticalFovDegrees ) || pose.VerticalFovDegrees >= 180.0 ||
		 pose.Projection > SIREditorViewportProjection::Orthographic ) {
		return false;
	}
	constexpr double epsilon = 1e-5;
	const SIREditorViewportPoint eye{
		pose.Center.x + pose.Outward.x * pose.Distance, pose.Center.y + pose.Outward.y * pose.Distance, pose.Center.z + pose.Outward.z * pose.Distance };
	return finitePoint( eye ) && std::abs( dot( pose.Outward, pose.Outward ) - 1.0 ) < epsilon && std::abs( dot( pose.Up, pose.Up ) - 1.0 ) < epsilon &&
		   std::abs( dot( pose.Outward, pose.Up ) ) < epsilon;
}

bool validBounds( const SIREditorViewportBounds& bounds ) noexcept
{
	return !bounds.bValid || ( finitePoint( bounds.Min ) && finitePoint( bounds.Max ) && bounds.Min.x <= bounds.Max.x && bounds.Min.y <= bounds.Max.y &&
								 bounds.Min.z <= bounds.Max.z );
}

bool validSample( const SIREditorViewportSample& sample ) noexcept
{
	return std::isfinite( sample.x ) && std::isfinite( sample.y ) && sample.x >= 0.0 && sample.x <= 1.0 && sample.y >= 0.0 && sample.y <= 1.0;
}

bool validScreenshotDestination( const SIRVFSPath& path ) noexcept
{
	return path.isValid() && !path.isRoot() && !isProjectPrivatePath( path ) && sirVFSWritableNamespace( path.getNamespace(), true ) &&
		   !path.getNamespace().equals( "editor" );
}

void applyPreset( SIREditorCameraPose& pose, SIREditorViewPreset preset ) noexcept
{
	switch ( preset ) {
	case SIREditorViewPreset::Perspective:
		pose.Projection = SIREditorViewportProjection::Perspective;
		pose.Outward = SIREditorCameraPose{}.Outward;
		pose.Up = SIREditorCameraPose{}.Up;
		return;
	case SIREditorViewPreset::Orthographic:
		break;
	case SIREditorViewPreset::Top:
		pose.Outward = { 0.0, 1.0, 0.0 };
		pose.Up = { 0.0, 0.0, -1.0 };
		break;
	case SIREditorViewPreset::Front:
		pose.Outward = { 0.0, 0.0, 1.0 };
		pose.Up = { 0.0, 1.0, 0.0 };
		break;
	case SIREditorViewPreset::Side:
		pose.Outward = { 1.0, 0.0, 0.0 };
		pose.Up = { 0.0, 1.0, 0.0 };
		break;
	}
	pose.Projection = SIREditorViewportProjection::Orthographic;
}

bool frameBounds( const SIREditorViewportBounds& bounds, double aspect, SIREditorCameraPose& pose ) noexcept
{
	// Fit the bounding sphere to both axes, independent of camera orientation.
	const double halfX = bounds.Max.x * 0.5 - bounds.Min.x * 0.5;
	const double halfY = bounds.Max.y * 0.5 - bounds.Min.y * 0.5;
	const double halfZ = bounds.Max.z * 0.5 - bounds.Min.z * 0.5;
	const double radius = std::hypot( std::hypot( halfX, halfY ), halfZ );
	const double padded = ( radius < SIR_VIEWPORT_MIN_FRAME_RADIUS ? SIR_VIEWPORT_MIN_FRAME_RADIUS : radius ) * SIR_VIEWPORT_FRAME_MARGIN;
	pose.Center = { bounds.Min.x * 0.5 + bounds.Max.x * 0.5, bounds.Min.y * 0.5 + bounds.Max.y * 0.5, bounds.Min.z * 0.5 + bounds.Max.z * 0.5 };
	const double narrowAxis = aspect < 1.0 ? aspect : 1.0;
	if ( pose.Projection == SIREditorViewportProjection::Orthographic ) {
		pose.OrthoHeight = ( padded / narrowAxis ) * 2.0;
		if ( pose.Distance < padded ) {
			pose.Distance = padded;
		}
	} else {
		const double halfFov = std::atan( std::tan( pose.VerticalFovDegrees * SIR_HALF_DEGREES_TO_RADIANS ) * narrowAxis );
		pose.Distance = padded / std::sin( halfFov );
	}
	return validPose( pose );
}

uint64_t capabilityFor( SIREditorViewportActionKind kind ) noexcept
{
	switch ( kind ) {
	case SIREditorViewportActionKind::SetPreset:
	case SIREditorViewportActionKind::RestoreBookmark:
		return SIREditorViewportCapabilityCamera;
	case SIREditorViewportActionKind::FrameSelection:
	case SIREditorViewportActionKind::FrameAll:
		return SIREditorViewportCapabilityFrame;
	case SIREditorViewportActionKind::SurfaceSnap:
		return SIREditorViewportCapabilitySurface;
	case SIREditorViewportActionKind::Measure:
		return SIREditorViewportCapabilityMeasurement;
	case SIREditorViewportActionKind::DebugPreset:
		return SIREditorViewportCapabilityDebug;
	case SIREditorViewportActionKind::Screenshot:
		return SIREditorViewportCapabilityScreenshot;
	}
	return 0;
}
}

SIREditorServiceResult SIREditorViewportModel::initialize( uint64_t nProjectEpoch, uint64_t nViewportId, uint32_t nGeneration ) noexcept
{
	if ( m_Target.nRevision != 0 ) {
		return SIREditorServiceResult::InvalidState;
	}
	if ( nProjectEpoch == 0 || nViewportId == 0 || nGeneration == 0 ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	m_Target = { nProjectEpoch, nViewportId, nGeneration, 1 };
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorViewportModel::initializeFixture( uint64_t nProjectEpoch, uint64_t nViewportId, uint32_t nGeneration ) noexcept
{
	const SIREditorServiceResult result = initialize( nProjectEpoch, nViewportId, nGeneration );
	if ( result == SIREditorServiceResult::Ok ) {
		m_bFixture = true;
		m_bHasCamera = true;
	}
	return result;
}

SIREditorServiceResult SIREditorViewportModel::initializeLive(
	uint64_t nProjectEpoch,
	uint64_t nViewportId,
	uint32_t nGeneration,
	SIREditorViewportPort port,
	const SIREditorCameraPose *pInitialCamera
) noexcept
{
	if ( ( port.pfnCapabilities == nullptr ) != ( port.pfnApply == nullptr ) || ( pInitialCamera != nullptr && !validPose( *pInitialCamera ) ) ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	const SIREditorServiceResult result = initialize( nProjectEpoch, nViewportId, nGeneration );
	if ( result != SIREditorServiceResult::Ok ) {
		return result;
	}
	m_Port = port;
	if ( pInitialCamera != nullptr ) {
		m_Camera = *pInitialCamera;
		m_bHasCamera = true;
	}
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorViewportModel::checkTarget( SIREditorViewportTarget target ) const noexcept
{
	if ( m_bExecuting ) {
		return SIREditorServiceResult::Busy;
	}
	if ( m_Target.nRevision == 0 ) {
		return SIREditorServiceResult::InvalidState;
	}
	if ( target.nProjectEpoch != m_Target.nProjectEpoch || target.nViewportId != m_Target.nViewportId || target.nGeneration != m_Target.nGeneration ||
		 target.nRevision != m_Target.nRevision ) {
		return SIREditorServiceResult::Stale;
	}
	return m_Target.nRevision == UINT64_MAX ? SIREditorServiceResult::CapacityExceeded : SIREditorServiceResult::Ok;
}

uint64_t SIREditorViewportModel::capabilities() const noexcept
{
	if ( m_bFixture ) {
		return SIREditorViewportCapabilityCamera | SIREditorViewportCapabilityFrame;
	}
	return m_Port.pfnCapabilities == nullptr ? 0 : m_Port.pfnCapabilities( m_Port.pUser, m_Target );
}

SIREditorServiceResult SIREditorViewportModel::setPoseFromProvider( SIREditorViewportTarget target, const SIREditorCameraPose& pose ) noexcept
{
	const SIREditorServiceResult result = checkTarget( target );
	if ( result != SIREditorServiceResult::Ok ) {
		return result;
	}
	if ( m_bFixture || m_Port.pfnApply == nullptr ) {
		return SIREditorServiceResult::Unsupported;
	}
	if ( !validPose( pose ) ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	if ( m_bHasCamera && samePose( m_Camera, pose ) ) {
		return SIREditorServiceResult::Ok;
	}
	m_Camera = pose;
	m_bHasCamera = true;
	++m_Target.nRevision;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorViewportModel::setFixtureBounds(
	SIREditorViewportTarget target,
	const SIREditorViewportBounds& selection,
	const SIREditorViewportBounds& scene
) noexcept
{
	const SIREditorServiceResult result = checkTarget( target );
	if ( result != SIREditorServiceResult::Ok ) {
		return result;
	}
	if ( !m_bFixture ) {
		return SIREditorServiceResult::Unsupported;
	}
	if ( !validBounds( selection ) || !validBounds( scene ) ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	m_Selection = selection;
	m_Scene = scene;
	++m_Target.nRevision;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorViewportModel::setSnap( SIREditorViewportTarget target, const SIREditorViewportSnapSettings& snap ) noexcept
{
	const SIREditorServiceResult result = checkTarget( target );
	if ( result != SIREditorServiceResult::Ok ) {
		return result;
	}
	if ( !positive( snap.Translation ) || !positive( snap.RotationDegrees ) || !positive( snap.Scale ) ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	m_Options.Snap = snap;
	++m_Target.nRevision;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorViewportModel::setGizmoOptions(
	SIREditorViewportTarget target,
	SIREditorViewportCoordinates coordinates,
	SIREditorViewportPivot pivot
) noexcept
{
	const SIREditorServiceResult result = checkTarget( target );
	if ( result != SIREditorServiceResult::Ok ) {
		return result;
	}
	if ( coordinates > SIREditorViewportCoordinates::Local || pivot > SIREditorViewportPivot::BoundsCenter ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	m_Options.Coordinates = coordinates;
	m_Options.Pivot = pivot;
	++m_Target.nRevision;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorViewportModel::setCameraSpeed( SIREditorViewportTarget target, double speed, bool bFocused ) noexcept
{
	const SIREditorServiceResult result = checkTarget( target );
	if ( result != SIREditorServiceResult::Ok ) {
		return result;
	}
	if ( !bFocused ) {
		return SIREditorServiceResult::Forbidden;
	}
	if ( !std::isfinite( speed ) || speed < SIR_VIEWPORT_MIN_CAMERA_SPEED || speed > SIR_VIEWPORT_MAX_CAMERA_SPEED ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	m_Options.CameraSpeed = speed;
	++m_Target.nRevision;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorViewportModel::setAspectRatio( SIREditorViewportTarget target, double aspect ) noexcept
{
	const SIREditorServiceResult result = checkTarget( target );
	if ( result != SIREditorServiceResult::Ok ) {
		return result;
	}
	if ( !positive( aspect ) ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	if ( m_Options.AspectRatio == aspect ) {
		return SIREditorServiceResult::Ok;
	}
	m_Options.AspectRatio = aspect;
	++m_Target.nRevision;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorViewportModel::setPreset( SIREditorViewportTarget target, uint64_t sequence, SIREditorViewPreset preset ) noexcept
{
	SIREditorViewportAction action{};
	action.Target = target;
	action.nSequence = sequence;
	action.Kind = SIREditorViewportActionKind::SetPreset;
	action.Preset = preset;
	SIREditorViewportReceipt receipt{};
	return execute( action, receipt );
}

SIREditorServiceResult SIREditorViewportModel::saveBookmark( SIREditorViewportTarget target, uint32_t slot ) noexcept
{
	const SIREditorServiceResult result = checkTarget( target );
	if ( result != SIREditorServiceResult::Ok ) {
		return result;
	}
	if ( slot >= SIR_EDITOR_VIEWPORT_MAX_BOOKMARKS ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	if ( !m_bHasCamera ) {
		return SIREditorServiceResult::Unsupported;
	}
	m_Bookmarks[slot] = { m_Camera, true };
	++m_Target.nRevision;
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorViewportModel::restoreBookmark( SIREditorViewportTarget target, uint64_t sequence, uint32_t slot ) noexcept
{
	SIREditorViewportAction action{};
	action.Target = target;
	action.nSequence = sequence;
	action.Kind = SIREditorViewportActionKind::RestoreBookmark;
	action.iBookmark = slot;
	SIREditorViewportReceipt receipt{};
	return execute( action, receipt );
}

SIREditorServiceResult SIREditorViewportModel::execute( const SIREditorViewportAction& action, SIREditorViewportReceipt& receipt ) noexcept
{
	const SIREditorServiceResult result = checkTarget( action.Target );
	if ( result != SIREditorServiceResult::Ok ) {
		return result;
	}
	const uint64_t required = capabilityFor( action.Kind );
	if ( required == 0 || action.nSequence == 0 ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	if ( action.nSequence <= m_nLastSequence ) {
		return SIREditorServiceResult::Stale;
	}
	if ( ( capabilities() & required ) == 0 ) {
		return SIREditorServiceResult::Unsupported;
	}

	const bool bCameraAction = required == SIREditorViewportCapabilityCamera || required == SIREditorViewportCapabilityFrame;
	SIREditorViewportProviderRequest request{ action, m_Options, m_Camera, m_bHasCamera };
	switch ( action.Kind ) {
	case SIREditorViewportActionKind::SetPreset:
		if ( action.Preset > SIREditorViewPreset::Side ) {
			return SIREditorServiceResult::InvalidArgument;
		}
		if ( !m_bHasCamera ) {
			return SIREditorServiceResult::Unsupported;
		}
		applyPreset( request.ProposedCamera, action.Preset );
		if ( !validPose( request.ProposedCamera ) ) {
			return SIREditorServiceResult::InvalidArgument;
		}
		break;
	case SIREditorViewportActionKind::RestoreBookmark:
		if ( action.iBookmark >= SIR_EDITOR_VIEWPORT_MAX_BOOKMARKS ) {
			return SIREditorServiceResult::InvalidArgument;
		}
		if ( !m_Bookmarks[action.iBookmark].bOccupied ) {
			return SIREditorServiceResult::NotFound;
		}
		request.ProposedCamera = m_Bookmarks[action.iBookmark].Pose;
		request.bHasCamera = true;
		break;
	case SIREditorViewportActionKind::SurfaceSnap:
		if ( !validSample( action.Sample ) ) {
			return SIREditorServiceResult::InvalidArgument;
		}
		break;
	case SIREditorViewportActionKind::Measure:
		if ( !validSample( action.Sample ) || !validSample( action.MeasureEnd ) ) {
			return SIREditorServiceResult::InvalidArgument;
		}
		break;
	case SIREditorViewportActionKind::Screenshot:
		if ( !validScreenshotDestination( action.Destination ) ) {
			return SIREditorServiceResult::InvalidArgument;
		}
		break;
	case SIREditorViewportActionKind::DebugPreset:
		if ( action.nDebugPreset == 0 ) {
			return SIREditorServiceResult::InvalidArgument;
		}
		break;
	case SIREditorViewportActionKind::FrameSelection:
	case SIREditorViewportActionKind::FrameAll:
		break;
	}

	SIREditorViewportProviderReply reply{};
	double measuredMetres = 0.0;
	const bool bMeasure = action.Kind == SIREditorViewportActionKind::Measure;
	const bool bPicking = bMeasure || action.Kind == SIREditorViewportActionKind::SurfaceSnap;
	if ( m_bFixture ) {
		reply.Camera = request.ProposedCamera;
		reply.bChanged = true;
		if ( required == SIREditorViewportCapabilityFrame ) {
			const SIREditorViewportBounds& bounds = action.Kind == SIREditorViewportActionKind::FrameSelection ? m_Selection : m_Scene;
			reply.bChanged = bounds.bValid;
			if ( bounds.bValid && !frameBounds( bounds, m_Options.AspectRatio, reply.Camera ) ) {
				return SIREditorServiceResult::InvalidArgument;
			}
		}
		m_nLastSequence = action.nSequence;
	} else {
		// Consume the sequence before entering the authority. A failed or ambiguous
		// provider response cannot cause this exact request to be applied again.
		m_nLastSequence = action.nSequence;
		m_bExecuting = true;
		const SIREditorServiceResult applied = m_Port.pfnApply( m_Port.pUser, request, reply );
		m_bExecuting = false;
		if ( applied != SIREditorServiceResult::Ok ) {
			return applied;
		}
		if ( bCameraAction && reply.bChanged && ( !reply.bHasCamera || !validPose( reply.Camera ) ) ) {
			return SIREditorServiceResult::InvalidState;
		}
		if ( bPicking && !reply.bHasFirstHit ) {
			return SIREditorServiceResult::NotFound;
		}
		if ( bPicking && !finitePoint( reply.FirstHit ) ) {
			return SIREditorServiceResult::InvalidState;
		}
		if ( bMeasure ) {
			if ( !reply.bHasSecondHit ) {
				return SIREditorServiceResult::NotFound;
			}
			if ( !finitePoint( reply.SecondHit ) || !positive( reply.MetresPerUnit ) ) {
				return SIREditorServiceResult::InvalidState;
			}
			const double dx = reply.SecondHit.x - reply.FirstHit.x;
			const double dy = reply.SecondHit.y - reply.FirstHit.y;
			const double dz = reply.SecondHit.z - reply.FirstHit.z;
			measuredMetres = std::hypot( std::hypot( dx, dy ), dz ) * reply.MetresPerUnit;
			if ( !std::isfinite( measuredMetres ) ) {
				return SIREditorServiceResult::InvalidState;
			}
		}
	}

	if ( reply.bChanged ) {
		if ( bCameraAction ) {
			m_Camera = reply.Camera;
			m_bHasCamera = true;
		}
		++m_Target.nRevision;
	}
	receipt = { m_Target, action.nSequence, reply.FirstHit, reply.SecondHit, measuredMetres, bPicking, bMeasure, reply.bChanged };
	return SIREditorServiceResult::Ok;
}

SIREditorServiceResult SIREditorViewportModel::safeFrame( double width, double height, double aspect, SIREditorViewportRect& out ) noexcept
{
	if ( !positive( width ) || !positive( height ) || !positive( aspect ) ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	const bool bConstrainHeight = width / height <= aspect;
	const double frameWidth = bConstrainHeight ? width : height * aspect;
	const double frameHeight = bConstrainHeight ? width / aspect : height;
	if ( !positive( frameWidth ) || !positive( frameHeight ) ) {
		return SIREditorServiceResult::InvalidArgument;
	}
	out = { ( width - frameWidth ) * 0.5, ( height - frameHeight ) * 0.5, frameWidth, frameHeight };
	return SIREditorServiceResult::Ok;
}
