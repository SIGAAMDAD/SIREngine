/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://www.mozilla.org/MPL/2.0/.
===========================================================================
*/

#ifndef __SIR_EDITOR_SIREDITORWIDGETTYPES_H__
#define __SIR_EDITOR_SIREDITORWIDGETTYPES_H__

#include <Core/SIRPCH.h>

// clang-format off
#ifndef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
// clang-format on

#include "SIREditorWidgetTree.h"
#include <Core/VFS/SIRVFSPath.h>

enum class SIREditorControlKind : uint32_t
{
	Action = 0,
	Value,
	Text,
	Display,
	Resource,
	Collection,
	Gizmo,
	Graph,
	Timeline,
	Plot,
	HierarchyPanel,
	FileSystemPanel,
	ViewportPanel,
	InspectorPanel,
	BottomPanel,
	SettingsDialog,
	Preview,
	Code,
	Log,
	Breadcrumb,
	CommandPalette,
	FolderTree,
	PinnedLocations,
	ContentItems,
	SceneTree,
	PickerDialog,
	MessageDialog,
	SearchResultsPanel,
	UndoHistoryPanel,
	NotificationPanel,
	TaskMonitorPanel,
	AssetAuditPanel,
	SystemInspectorPanel,
	DocumentTabs,
	BrowserTabs,
	BrowserSplit,
	BrowserCollections,
	PropertyMatrix,
	BulkRenameDialog,
	ShortcutSettings,
	Help
};

enum class SIREditorActionKind : uint32_t
{
	Button = 0,
	IconButton,
	ImageButton,
	MenuItem,
	Link,
	ToggleButton,
	RadioButton,
	SegmentedControl,
	ShortcutAction,
	PlaybackButton,
	PinButton,
	HistoryButton
};
enum class SIREditorValueKind : uint32_t
{
	Checkbox = 0,
	ToggleSwitch,
	Integer,
	UnsignedInteger,
	Float,
	Double,
	DragScalar,
	Slider,
	VerticalSlider,
	RangeSlider,
	SpinBox,
	ComboBox,
	EnumField,
	Bitmask,
	LayerMask,
	Vector2,
	Vector3,
	Vector4,
	Quaternion,
	Matrix,
	Rect,
	AABB,
	OBB,
	Transform,
	ColorField,
	ColorPicker,
	Timecode,
	ZoomSlider,
	Knob,
	Fader,
	Pan,
	Exposure
};
enum class SIREditorTextKind : uint32_t
{
	TextField = 0,
	Multiline,
	SearchField,
	FilterField,
	Password,
	PathField,
	ConsoleInput,
	AutocompleteField,
	KeybindingField,
	TagField
};
enum class SIREditorDisplayKind : uint32_t
{
	Label = 0,
	FormattedText,
	RichText,
	Icon,
	Image,
	Separator,
	Spacer,
	ProgressBar,
	Spinner,
	Badge,
	Tooltip,
	NotificationToast,
	StatusIndicator,
	Counter,
	ImagePreview,
	ViewportImage,
	AxisIndicator,
	ColorSwatch
};
enum class SIREditorResourceKind : uint32_t
{
	ResourceField = 0,
	EntityField,
	ComponentField,
	MaterialField,
	TextureField,
	MeshField,
	ShaderField,
	AudioField,
	FontField,
	FilePathField,
	DirectoryField,
	DragSource,
	DropTarget
};
enum class SIREditorCollectionKind : uint32_t
{
	ListBox = 0,
	SelectableList,
	TreeView,
	TreeNode,
	TableView,
	ArrayEditor,
	DictionaryEditor,
	StructEditor,
	PropertyList,
	PropertyReset,
	PropertyOverride,
	PropertyKeyframe,
	AssetList,
	AssetGrid,
	AssetTile,
	AssetThumbnail,
	TrackHierarchy,
	SymbolBrowser,
	DiagnosticList
};
enum class SIREditorGizmoKind : uint32_t
{
	Translate = 0,
	Rotate,
	Scale,
	Bounds,
	Universal,
	OrientationCube,
	WorldGrid,
	Axis,
	LightRig,
	Marquee,
	Lasso,
	CameraFrustum,
	LightVolume,
	CollisionShape,
	Spline,
	Bone,
	IK,
	BrushIndicator,
	NavigationOverlay,
	Measurement,
	SnapControls
};
enum class SIREditorGraphKind : uint32_t
{
	NodeGraph = 0,
	Node,
	InputPin,
	OutputPin,
	Connection,
	GraphGrid,
	GraphSelection,
	Minimap,
	CommentNode,
	RerouteNode,
	NodePreview,
	MaterialGraph,
	BehaviorTree,
	AnimationStateMachine,
	AudioRoutingGraph,
	RenderGraph,
	TaskGraph
};
enum class SIREditorTimelineKind : uint32_t
{
	Timeline = 0,
	Sequencer,
	Playhead,
	Track,
	Clip,
	Keyframe,
	CurveEditor,
	BezierEditor,
	VectorPathEditor,
	GradientEditor,
	Marker,
	LoopRegion,
	BlendSpace,
	DopeSheet,
	OnionSkin,
	ADSREnvelope
};
enum class SIREditorPlotKind : uint32_t
{
	LinePlot = 0,
	Histogram,
	BarChart,
	ScatterPlot,
	FrameTime,
	MemoryUsage,
	FlameGraph,
	FlameChart,
	ThreadTimeline,
	GPUTimeline,
	AllocationMap,
	ResidencyMap,
	EventTrace,
	Waveform,
	Spectrum,
	Spectrogram,
	VUMeter,
	PeakMeter,
	Equalizer,
	AttenuationCurve,
	ToneCurve,
	ColorGradingCurve
};
enum class SIREditorPreviewKind : uint32_t
{
	TexturePreview = 0,
	MeshPreview,
	MaterialPreview,
	AudioPreview,
	FontPreview,
	CubemapPreview,
	VolumeSlice,
	RenderTarget,
	DepthBuffer,
	UVEditor,
	AtlasEditor,
	MipmapSelector,
	ChannelSelector,
	LUTPreview,
	VirtualTextureViewer,
	GeometryLODViewer,
	ColorGradingWheels
};
enum class SIREditorCodeKind : uint32_t
{
	SourceEditor = 0,
	SyntaxHighlight,
	LineNumberGutter,
	Folding,
	Minimap,
	CompletionPopup,
	SignatureTooltip,
	DiagnosticMarker,
	FindReplace,
	DiffViewer,
	BreakpointGutter,
	HexViewer,
	CallStack,
	VariableInspector,
	WatchExpression,
	BreakpointMarker
};
enum class SIREditorLogKind : uint32_t
{
	LogViewer = 0,
	LogFilter,
	ConsoleOutput,
	StatisticsTable
};
enum class SIREditorBreadcrumbKind : uint32_t
{
	Breadcrumb = 0,
	FolderBreadcrumb,
	EditableAddress
};
enum class SIREditorCommandPaletteKind : uint32_t
{
	CommandPalette = 0,
	NodeSearch,
	HistorySearch
};

struct SIREditorValueDesc
{
	const char *pszLabel;
	double fMinimum;
	double fMaximum;
	double fSpeed;
	const char *pszFormat;
	uint32_t nComponentCount;
	bool bHasRange;
};

struct SIREditorControlState
{
	uint64_t nObjectId;
	uint64_t nPropertyId;
	uint64_t nRevision;
	uint64_t nSelectionId;
	int64_t nSignedValue;
	uint64_t nUnsignedValue;
	double fValues[4];
	char *pszText;
	uint32_t nTextCapacity;
	uint32_t nItemCount;
	uint32_t nSelectedIndex;
	float fProgress;
	bool bValue;
	bool bReadOnly;
};

struct SIREditorWidgetDescriptor
{
	const char *pszLabel;
	const char *pszFormat;
	const char *pszHelp;
	const char *const *ppszOptions;
	uint32_t nOptionCount;
	uint32_t nFlags;
	double fMinimum;
	double fMaximum;
	double fSpeed;
};

enum class SIREditorWorkspaceKind : uint32_t
{
	TwoD = 0,
	ThreeD,
	Script,
	Assets
};
enum class SIREditorShellResult : uint32_t
{
	Ok = 0,
	InvalidState,
	TreeFailure,
	CapacityExceeded
};

#endif // __SIR_EDITOR_SIREDITORWIDGETTYPES_H__
