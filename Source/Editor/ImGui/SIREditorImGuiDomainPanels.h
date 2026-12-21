/* MPL-2.0; see repository LICENSE. */
#pragma once
#include <Editor/Services/SIREditorPropertyEditorFixture.h>
#include <Editor/Services/SIREditorGraphEditorModel.h>
#include <Editor/Services/SIREditorViewportModel.h>
#include <Editor/Services/SIREditorDiagnosticsFixture.h>

struct SIREditorDemoModel;
class SIREditorServices;

// Models and callback context are borrowed until shell shutdown. A host updates its inspector
// projection before draw and supplies sequences from the project authority for model commands.
struct SIREditorImGuiDomainBindings
{
	SIREditorPropertyEditorModel *inspector{};
	SIREditorGraphEditorModel *graph{};
	SIREditorViewportModel *viewport{};
	SIREditorDiagnosticsPort *diagnostics{};
	void *context{};
	uint64_t ( *nextSequence )( void * ) noexcept {};
	uint64_t ( *sceneRevision )( void * ) noexcept {};
	const SIREditorGraphTemplate *graphTemplate{};
	// Change this ID whenever the host projects a different target set at the same revision.
	uint64_t ( *propertySelectionRevision )( void * ) noexcept {};
};

struct SIREditorImGuiDomainFixture;

class SIREditorImGuiDomainPanels final
{
public:
	~SIREditorImGuiDomainPanels() noexcept;

	bool initialize( const SIREditorImGuiDomainBindings *models, uint64_t epoch ) noexcept;
	void inspector( SIREditorDemoModel& demo, SIREditorServices *services ) noexcept;
	void viewport( SIREditorDemoModel& demo ) noexcept;
	void graph() noexcept;
	void diagnostics() noexcept;
	void undoHistory() noexcept;

private:
	SIREditorImGuiDomainBindings m_Bindings{};
	SIREditorImGuiDomainFixture *m_Fixture{};
	SIREditorDiagnosticLease m_Lease{};
	uint64_t m_GraphSelected{}, m_PropertyTarget{};
	char m_CVarValue[160]{}, m_DiagnosticCategory[32]{};
	int m_Severity{};
	int m_DiagnosticKind{ static_cast<int>( SIREditorDiagnosticKind::History ) }, m_Bookmark{ 1 }, m_AxisMode{};
	bool m_LockInspector{}, m_ModifiedOnly{}, m_Relative{}, m_EditAll{};
	char m_Expression[96]{}, m_Filter[96]{}, m_Message[128]{};

	void report( SIREditorPersistenceResult ) noexcept;
	void report( SIREditorServiceResult ) noexcept;
	void status() const noexcept;
};
