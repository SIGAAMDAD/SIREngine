/* MPL-2.0; see repository LICENSE. */
#ifndef SIR_EDITOR_VIEWPORT_MODEL_H
#define SIR_EDITOR_VIEWPORT_MODEL_H

#include <Core/VFS/SIRVFSPath.h>
#include <Editor/Services/SIREditorServiceTypes.h>

constexpr uint32_t SIR_EDITOR_VIEWPORT_MAX_BOOKMARKS = 16;

enum class SIREditorViewPreset : uint8_t
{
	Perspective,
	Orthographic,
	Top,
	Front,
	Side
};
enum class SIREditorViewportProjection : uint8_t
{
	Perspective,
	Orthographic
};
enum class SIREditorViewportCoordinates : uint8_t
{
	World,
	Local
};
enum class SIREditorViewportPivot : uint8_t
{
	Individual,
	Median,
	Cursor,
	BoundsCenter
};
enum class SIREditorViewportActionKind : uint8_t
{
	FrameSelection,
	FrameAll,
	SetPreset,
	RestoreBookmark,
	SurfaceSnap,
	Measure,
	DebugPreset,
	Screenshot
};

enum SIREditorViewportCapability : uint64_t
{
	SIREditorViewportCapabilityCamera = UINT64_C( 1 ) << 0,
	SIREditorViewportCapabilityFrame = UINT64_C( 1 ) << 1,
	SIREditorViewportCapabilitySurface = UINT64_C( 1 ) << 2,
	SIREditorViewportCapabilityMeasurement = UINT64_C( 1 ) << 3,
	SIREditorViewportCapabilityDebug = UINT64_C( 1 ) << 4,
	SIREditorViewportCapabilityScreenshot = UINT64_C( 1 ) << 5
};

struct SIREditorViewportTarget
{
	uint64_t nProjectEpoch{};
	uint64_t nViewportId{};
	uint32_t nGeneration{};
	uint64_t nRevision{};
};

struct SIREditorViewportPoint
{
	double x{}, y{}, z{};
};

struct SIREditorViewportSample
{
	double x{}, y{};
};

struct SIREditorViewportRect
{
	double X{}, Y{}, Width{}, Height{};
};

struct SIREditorViewportBounds
{
	SIREditorViewportPoint Min{};
	SIREditorViewportPoint Max{};
	bool bValid{};
};

// Eye = Center + Outward * Distance. Outward and Up are orthogonal unit vectors.
struct SIREditorCameraPose
{
	SIREditorViewportPoint Center{};
	SIREditorViewportPoint Outward{ 0.5773502691896258, 0.5773502691896258, 0.5773502691896258 };
	SIREditorViewportPoint Up{ -0.4082482904638631, 0.8164965809277261, -0.4082482904638631 };
	double Distance{ 5.0 };
	double VerticalFovDegrees{ 60.0 };
	double OrthoHeight{ 5.0 };
	SIREditorViewportProjection Projection{ SIREditorViewportProjection::Perspective };
};

struct SIREditorViewportSnapSettings
{
	double Translation{ 1.0 };
	double RotationDegrees{ 15.0 };
	double Scale{ 0.1 };
	bool bTranslate{};
	bool bRotate{};
	bool bScale{};
};

struct SIREditorViewportOptions
{
	SIREditorViewportSnapSettings Snap{};
	SIREditorViewportCoordinates Coordinates{ SIREditorViewportCoordinates::World };
	SIREditorViewportPivot Pivot{ SIREditorViewportPivot::Median };
	double CameraSpeed{ 1.0 };
	double AspectRatio{ 16.0 / 9.0 };
};

struct SIREditorViewportAction
{
	SIREditorViewportTarget Target{};
	uint64_t nSequence{};
	uint64_t nSceneRevision{};
	SIREditorViewportActionKind Kind{};
	SIREditorViewPreset Preset{};
	uint32_t iBookmark{};
	uint64_t nDebugPreset{};
	SIREditorViewportSample Sample{};
	SIREditorViewportSample MeasureEnd{};
	// A logical, already authorized screenshot destination.
	SIRVFSPath Destination{};
};

struct SIREditorViewportProviderRequest
{
	SIREditorViewportAction Action{};
	SIREditorViewportOptions Options{};
	SIREditorCameraPose ProposedCamera{};
	bool bHasCamera{};
};

struct SIREditorViewportProviderReply
{
	// A successful, changed camera action must set bHasCamera and return the applied pose.
	SIREditorCameraPose Camera{};
	SIREditorViewportPoint FirstHit{}, SecondHit{};
	// Picking supplies bHasFirstHit. Measurement also supplies a second hit
	// and the number of metres represented by a world unit.
	double MetresPerUnit{};
	bool bHasCamera{};
	bool bHasFirstHit{};
	bool bHasSecondHit{};
	bool bChanged{};
};

struct SIREditorViewportReceipt
{
	SIREditorViewportTarget Target{};
	uint64_t nSequence{};
	SIREditorViewportPoint FirstHit{}, SecondHit{};
	double MeasuredMetres{};
	bool bHasFirstHit{};
	bool bHasSecondHit{};
	bool bChanged{};
};

struct SIREditorViewportPort
{
	void *pUser{};
	// Read-only, synchronous, and must not call back into the model.
	uint64_t ( *pfnCapabilities )( const void *, const SIREditorViewportTarget& ) noexcept {};
	// Revalidate target identity, scene revision, focus/capabilities and permissions at the authority.
	// FrameSelection with empty selection succeeds with bChanged=false. Picking/measurement must
	// return NotFound for a missing hit. Screenshot I/O and debug preset support belong to this port.
	SIREditorServiceResult ( *pfnApply )( void *, const SIREditorViewportProviderRequest&, SIREditorViewportProviderReply& ) noexcept {};
};

// One instance per viewport on the editor owner thread. A live port and its context
// are borrowed for this instance's lifetime. A new binding requires a new generation.
class SIREditorViewportModel final
{
public:
	SIREditorViewportModel() noexcept = default;
	SIREditorViewportModel( const SIREditorViewportModel& ) = delete;
	SIREditorViewportModel& operator=( const SIREditorViewportModel& ) = delete;

	[[nodiscard]] SIREditorServiceResult initializeFixture( uint64_t nProjectEpoch, uint64_t nViewportId, uint32_t nGeneration ) noexcept;
	[[nodiscard]] SIREditorServiceResult initializeLive(
		uint64_t nProjectEpoch,
		uint64_t nViewportId,
		uint32_t nGeneration,
		SIREditorViewportPort port,
		const SIREditorCameraPose *pInitialCamera = nullptr
	) noexcept;

	[[nodiscard]] SIREditorViewportTarget target() const noexcept
	{
		return m_Target;
	}

	[[nodiscard]] bool isFixture() const noexcept
	{
		return m_bFixture;
	}

	[[nodiscard]] bool hasCamera() const noexcept
	{
		return m_bHasCamera;
	}

	[[nodiscard]] uint64_t capabilities() const noexcept;

	[[nodiscard]] const SIREditorCameraPose& camera() const noexcept
	{
		return m_Camera;
	}

	[[nodiscard]] const SIREditorViewportOptions& options() const noexcept
	{
		return m_Options;
	}

	[[nodiscard]] SIREditorServiceResult setPoseFromProvider( SIREditorViewportTarget target, const SIREditorCameraPose& pose ) noexcept;
	[[nodiscard]] SIREditorServiceResult setFixtureBounds(
		SIREditorViewportTarget target,
		const SIREditorViewportBounds& selection,
		const SIREditorViewportBounds& scene
	) noexcept;
	[[nodiscard]] SIREditorServiceResult setSnap( SIREditorViewportTarget target, const SIREditorViewportSnapSettings& snap ) noexcept;
	[[nodiscard]] SIREditorServiceResult setGizmoOptions(
		SIREditorViewportTarget target,
		SIREditorViewportCoordinates coordinates,
		SIREditorViewportPivot pivot
	) noexcept;
	[[nodiscard]] SIREditorServiceResult setCameraSpeed( SIREditorViewportTarget target, double speed, bool bFocused ) noexcept;
	[[nodiscard]] SIREditorServiceResult setAspectRatio( SIREditorViewportTarget target, double aspect ) noexcept;
	[[nodiscard]] SIREditorServiceResult setPreset( SIREditorViewportTarget target, uint64_t sequence, SIREditorViewPreset preset ) noexcept;
	[[nodiscard]] SIREditorServiceResult saveBookmark( SIREditorViewportTarget target, uint32_t slot ) noexcept;
	[[nodiscard]] SIREditorServiceResult restoreBookmark( SIREditorViewportTarget target, uint64_t sequence, uint32_t slot ) noexcept;
	[[nodiscard]] SIREditorServiceResult execute( const SIREditorViewportAction& action, SIREditorViewportReceipt& receipt ) noexcept;
	[[nodiscard]] static SIREditorServiceResult safeFrame( double width, double height, double aspect, SIREditorViewportRect& out ) noexcept;

private:
	struct Bookmark
	{
		SIREditorCameraPose Pose{};
		bool bOccupied{};
	};

	[[nodiscard]] SIREditorServiceResult checkTarget( SIREditorViewportTarget target ) const noexcept;
	[[nodiscard]] SIREditorServiceResult initialize( uint64_t nProjectEpoch, uint64_t nViewportId, uint32_t nGeneration ) noexcept;

	SIREditorViewportTarget m_Target{};
	SIREditorViewportPort m_Port{};
	SIREditorCameraPose m_Camera{};
	SIREditorViewportOptions m_Options{};
	SIREditorViewportBounds m_Selection{}, m_Scene{};
	Bookmark m_Bookmarks[SIR_EDITOR_VIEWPORT_MAX_BOOKMARKS]{};
	uint64_t m_nLastSequence{};
	bool m_bFixture{};
	bool m_bHasCamera{};
	bool m_bExecuting{};
};

#endif
