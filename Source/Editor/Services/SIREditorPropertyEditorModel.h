/* MPL-2.0; see repository LICENSE. */
#ifndef SIR_EDITOR_PROPERTY_EDITOR_MODEL_H
#define SIR_EDITOR_PROPERTY_EDITOR_MODEL_H

#include "SIREditorClipboard.h"
#include "SIREditorHistory.h"
#include <Core/Objects/SIRObjectRegistry.h>

enum class SIREditorPropertyUnit : uint8_t
{
	None,
	Meters,
	Centimeters,
	Seconds,
	Milliseconds,
	Degrees,
	Radians
};
enum class SIREditorPropertyProvider : uint8_t
{
	Unavailable,
	Fixture,
	Live
};
enum class SIREditorPropertyAxisMode : uint8_t
{
	Independent,
	Uniform,
	Ratio
};

struct SIREditorPropertyKey
{
	uint32_t nSchema{};
	uint32_t nProperty{};
	SIRPropertyKind Kind{};
	SIREditorPropertyUnit Unit{};
	uint8_t nComponents{ 1 };
};

// Scalar payloads use the SIRPropertyValue representation. Real vectors occupy up to four lanes.
struct SIREditorPropertyData
{
	uint64_t Lanes[4]{};
	static SIREditorPropertyData real( double x, double y = 0, double z = 0, double w = 0 ) noexcept;
	double component( uint32_t axis ) const noexcept;
};

struct SIREditorPropertyField
{
	SIREditorPropertyKey Key{};
	uint32_t nCategory{};
	char Label[64]{};
	SIREditorPropertyData Value{};
	SIREditorPropertyData Default{};
	bool bWritable{};
	bool bHasDefault{};
};

struct SIREditorPropertyObject
{
	uint64_t nStableId{};
	const SIREditorPropertyField *pFields{};
	uint32_t nCount{};
};

// Borrowed immutable input, used only during build(). Zero fields is a valid, present object.
struct SIREditorPropertyView
{
	SIREditorDocumentKey Document{};
	uint64_t nRevision{};
	SIREditorPropertyProvider Provider{};
	const SIREditorPropertyObject *pObjects{};
	uint32_t nCount{};
};

struct SIREditorPropertyRow
{
	SIREditorPropertyKey Key{};
	uint32_t nCategory{};
	char Label[64]{};
	SIREditorPropertyData Value{};
	bool bMixed{};
	bool bWritable{};
	bool bHasDefaults{};
	bool bModified{};
};

// In-process, pointer-free journal representation. Both forward and inverse records carry the
// expected old value so the authority can revalidate every cell before publishing the batch.
struct SIREditorPropertyChange
{
	uint64_t nObject{};
	SIREditorPropertyKey Key{};
	SIREditorPropertyData Before{};
	SIREditorPropertyData After{};
};

class SIREditorPropertyEditorModel final
{
public:
	static constexpr uint32_t MaxTargets = 16;
	static constexpr uint32_t MaxRows = 128;
	static constexpr uint32_t MaxCells = 256;

	// On failure the previous complete projection is retained. Call clear() when a locked
	// target disappears so the panel can present a missing-target state.
	SIREditorPersistenceResult build( const SIREditorPropertyView&, const uint64_t *pTargets, uint32_t nTargets, SIREditorHistory *pHistory ) noexcept;
	void clear() noexcept;
	const SIREditorPropertyRow *row( uint32_t index ) const noexcept;

	uint32_t rowCount() const noexcept
	{
		return m_nRows;
	}

	uint64_t revision() const noexcept
	{
		return m_nRevision;
	}

	SIREditorPropertyProvider provider() const noexcept
	{
		return m_Provider;
	}

	bool canEdit() const noexcept
	{
		return m_pHistory != nullptr && m_Provider != SIREditorPropertyProvider::Unavailable && !m_bNeedsRefresh;
	}

	bool needsRefresh() const noexcept
	{
		return m_bNeedsRefresh;
	}

	SIREditorPersistenceResult edit( const SIREditorPropertyKey&, const SIREditorPropertyData& ) noexcept;
	SIREditorPersistenceResult editNumber(
		const SIREditorPropertyKey&,
		uint32_t axis,
		const char *pszExpression,
		bool relative,
		SIREditorPropertyAxisMode
	) noexcept;
	SIREditorPersistenceResult reset( const SIREditorPropertyKey& ) noexcept;
	SIREditorPersistenceResult resetCategory( uint32_t category ) noexcept;
	SIREditorPersistenceResult copy( const SIREditorPropertyKey&, SIREditorClipboard& ) const noexcept;
	SIREditorPersistenceResult paste( const SIREditorPropertyKey&, const SIREditorClipboard& ) noexcept;
	SIREditorPersistenceResult copyCategory( uint32_t category, SIREditorClipboard& ) const noexcept;
	SIREditorPersistenceResult pasteCategory( uint32_t category, const SIREditorClipboard& ) noexcept;

private:
	struct Cell
	{
		SIREditorPropertyData Value, Default;
	};

	int32_t findRow( const SIREditorPropertyKey& ) const noexcept;
	SIREditorPersistenceResult append( uint32_t row, uint32_t target, const SIREditorPropertyData&, uint32_t& count ) noexcept;
	SIREditorPersistenceResult commit( uint32_t count ) noexcept;
	SIREditorPropertyRow m_Rows[MaxRows]{};
	Cell m_Cells[MaxCells]{};
	SIREditorPropertyChange m_Forward[MaxCells]{}, m_Inverse[MaxCells]{};
	uint64_t m_Targets[MaxTargets]{};
	uint32_t m_nRows{}, m_nTargets{};
	uint64_t m_nRevision{};
	SIREditorDocumentKey m_Document{};
	SIREditorHistory *m_pHistory{};
	SIREditorPropertyProvider m_Provider{};
	bool m_bNeedsRefresh{};
};
#endif
