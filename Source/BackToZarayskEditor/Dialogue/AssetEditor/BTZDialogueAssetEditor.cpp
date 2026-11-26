// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/AssetEditor/BTZDialogueAssetEditor.h"

#include "BackToZarayskEditor/Dialogue/AssetEditor/BTZDialogueAssetEditorCommands.h"
#include "BackToZarayskEditor/Dialogue/AssetEditor/SBTZDialogueValidationPanel.h"
#include "BackToZarayskEditor/Dialogue/AssetEditor/SBTZDialogueLocalizationPanel.h"
#include "BackToZarayskEditor/Dialogue/AssetEditor/SBTZDialogueCompileDiffPanel.h"
#include "BackToZarayskEditor/Dialogue/AssetEditor/SBTZDialoguePreviewPanel.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphCompiler.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphContent.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphCompileDiff.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphEditorUtils.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphLayout.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphLocalization.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphNavigation.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphKeyGeneration.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphValidator.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraph.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphSchema.h"

#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Choice.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphNode_Start.h"
#include "BackToZarayskEditor/Dialogue/Graph/BTZDialogueGraphTypes.h"

#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueAsset.h"

#include "Editor/UnrealEdEngine.h"
#include "Framework/Docking/TabManager.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Commands/GenericCommands.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "GraphEditorActions.h"
#include "GraphEditor.h"
#include "IDetailsView.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "PropertyEditorModule.h"
#include "SGraphPanel.h"
#include "Styling/AppStyle.h"
#include "Toolkits/AssetEditorToolkit.h"
#include "ScopedTransaction.h"
#include "UnrealEdGlobals.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Widgets/Text/STextBlock.h"
#include "Framework/Notifications/NotificationManager.h"

#define LOCTEXT_NAMESPACE "BTZDialogueAssetEditor"

const FName FBTZDialogueAssetEditor::GraphTabId(TEXT("BTZDialogueAssetEditor_Graph"));
const FName FBTZDialogueAssetEditor::DetailsTabId(TEXT("BTZDialogueAssetEditor_Details"));
const FName FBTZDialogueAssetEditor::ValidationTabId(TEXT("BTZDialogueAssetEditor_Validation"));
const FName FBTZDialogueAssetEditor::LocalizationTabId(TEXT("BTZDialogueAssetEditor_Localization"));
const FName FBTZDialogueAssetEditor::CompileDiffTabId(TEXT("BTZDialogueAssetEditor_CompileDiff"));
const FName FBTZDialogueAssetEditor::PreviewTabId(TEXT("BTZDialogueAssetEditor_Preview"));

namespace
{
void NotifyStubResult(const FText& SuccessFormat, const FBTZDialogueLocalizationStubResult& Result)
{
	if (!Result.ErrorMessage.IsEmpty())
	{
		FNotificationInfo Info(FText::FromString(Result.ErrorMessage));
		Info.ExpireDuration = 4.f;
		FSlateNotificationManager::Get().AddNotification(Info);
		return;
	}

	if (Result.AddedCount == 0)
	{
		FNotificationInfo Info(FText::Format(
			LOCTEXT("StubNone", "No new rows added ({0} already present)."),
			FText::AsNumber(Result.SkippedExistingCount)));
		Info.ExpireDuration = 4.f;
		FSlateNotificationManager::Get().AddNotification(Info);
		return;
	}

	FNotificationInfo Info(FText::Format(SuccessFormat, FText::AsNumber(Result.AddedCount)));
	Info.ExpireDuration = 4.f;
	FSlateNotificationManager::Get().AddNotification(Info);
}

UBTZDialogueGraphNode* FindDialogueGraphNodeById(UBTZDialogueGraph* Graph, const FName NodeId)
{
	if (!Graph || NodeId.IsNone())
	{
		return nullptr;
	}

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (UBTZDialogueGraphNode* DialogueNode = Cast<UBTZDialogueGraphNode>(Node))
		{
			if (DialogueNode->NodeId == NodeId)
			{
				return DialogueNode;
			}
		}
	}
	return nullptr;
}

FBTZDialogueNodeId ResolvePreviewStartNodeId(UBTZDialogueGraph* Graph, UBTZDialogueGraphNode* SelectedNode)
{
	if (!SelectedNode)
	{
		return FBTZDialogueNodeId();
	}

	if (const UBTZDialogueGraphNode_Start* StartNode = Cast<UBTZDialogueGraphNode_Start>(SelectedNode))
	{
		const UEdGraphPin* OutPin = StartNode->FindPin(BTZDialogueGraphPin::Out, EEdGraphPinDirection::EGPD_Output);
		if (!OutPin)
		{
			return FBTZDialogueNodeId();
		}

		for (const UEdGraphPin* Linked : OutPin->LinkedTo)
		{
			if (Linked && Linked->Direction == EGPD_Input)
			{
				if (const UBTZDialogueGraphNode* TargetNode = Cast<UBTZDialogueGraphNode>(Linked->GetOwningNode()))
				{
					FBTZDialogueNodeId NodeId;
					NodeId.Value = TargetNode->NodeId;
					return NodeId;
				}
			}
		}
		return FBTZDialogueNodeId();
	}

	FBTZDialogueNodeId NodeId;
	NodeId.Value = SelectedNode->NodeId;
	return NodeId;
}
}

FBTZDialogueAssetEditor::~FBTZDialogueAssetEditor()
{
	if (DialogueGraph && GraphChangedHandle.IsValid())
	{
		DialogueGraph->RemoveOnGraphChangedHandler(GraphChangedHandle);
		GraphChangedHandle.Reset();
	}
}

void FBTZDialogueAssetEditor::InitDialogueAssetEditor(
	const EToolkitMode::Type Mode,
	const TSharedPtr<IToolkitHost>& InitToolkitHost,
	UBTZDialogueAsset* InAsset)
{
	DialogueAsset = InAsset;
	DialogueGraph = BTZDialogueGraphEditorUtils::EnsureEditorGraph(InAsset);
	if (DialogueGraph)
	{
		if (DialogueGraph->Nodes.Num() == 0 && InAsset->Nodes.Num() > 0)
		{
			FBTZDialogueGraphValidationResult ImportResult;
			if (BTZDialogueGraphCompiler::RebuildGraphFromFlat(InAsset, ImportResult))
			{
				BTZDialogueGraphEditorUtils::ShowValidationFeedback(
					LOCTEXT("ImportFlatTitle", "Import Flat Dialogue"),
					ImportResult);
			}
		}
		else if (DialogueGraph->Nodes.Num() == 0)
		{
			BTZDialogueGraphEditorUtils::CreateDefaultGraph(InAsset);
		}

		BTZDialogueGraphEditorUtils::EnsureGraphNodesHavePins(DialogueGraph);
	}

	FBTZDialogueAssetEditorCommands::Register();
	BindCommands();
	CreateInternalWidgets();
	RefreshValidation();
	RefreshLocalization();

	const TSharedRef<FTabManager::FLayout> StandaloneLayout = FTabManager::NewLayout("Standalone_BTZDialogueAssetEditor_Layout_v5")
		->AddArea
		(
			FTabManager::NewPrimaryArea()
			->SetOrientation(Orient_Horizontal)
			->Split
			(
				FTabManager::NewStack()
				->SetSizeCoefficient(0.7f)
				->AddTab(GraphTabId, ETabState::OpenedTab)
			)
			->Split
			(
				FTabManager::NewStack()
				->SetSizeCoefficient(0.3f)
				->AddTab(DetailsTabId, ETabState::OpenedTab)
				->AddTab(ValidationTabId, ETabState::OpenedTab)
				->AddTab(LocalizationTabId, ETabState::OpenedTab)
				->AddTab(CompileDiffTabId, ETabState::OpenedTab)
				->AddTab(PreviewTabId, ETabState::OpenedTab)
			)
		);

	InitAssetEditor(
		Mode,
		InitToolkitHost,
		FName(TEXT("BTZDialogueAssetEditorApp")),
		StandaloneLayout,
		true,
		true,
		InAsset);

	if (InAsset && DialogueGraph && DialogueGraph->Nodes.Num() > 0)
	{
		if (!InAsset->bGraphCompiled)
		{
			FNotificationInfo Info(LOCTEXT(
				"GraphNotCompiledOnOpen",
				"Dialogue graph is not compiled. Press F7 before playtest — saved runtime data may be outdated."));
			Info.ExpireDuration = 6.f;
			FSlateNotificationManager::Get().AddNotification(Info);
		}
		else if (InAsset->Nodes.Num() > 0 && !BTZDialogueGraphCompiler::DoesGraphMatchFlat(InAsset))
		{
			FNotificationInfo Info(LOCTEXT(
				"GraphFlatDesyncOnOpen",
				"Dialogue graph and compiled runtime data are out of sync. Press F7 to recompile."));
			Info.ExpireDuration = 8.f;
			Info.Image = FAppStyle::GetBrush(TEXT("Icons.Warning"));
			FSlateNotificationManager::Get().AddNotification(Info);
		}
	}
}

FName FBTZDialogueAssetEditor::GetToolkitFName() const
{
	return FName(TEXT("BTZDialogueAssetEditor"));
}

FText FBTZDialogueAssetEditor::GetBaseToolkitName() const
{
	return LOCTEXT("ToolkitName", "Dialogue Graph");
}

FString FBTZDialogueAssetEditor::GetWorldCentricTabPrefix() const
{
	return TEXT("Dialogue");
}

FLinearColor FBTZDialogueAssetEditor::GetWorldCentricTabColorScale() const
{
	return FLinearColor(0.2f, 0.45f, 0.2f, 1.f);
}

bool FBTZDialogueAssetEditor::CanSaveAsset() const
{
	if (!DialogueAsset)
	{
		return false;
	}

	FBTZDialogueGraphValidationResult Result;
	return BTZDialogueGraphEditorUtils::CanSaveDialogueAsset(DialogueAsset, Result);
}

void FBTZDialogueAssetEditor::RegisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
{
	WorkspaceMenuCategory = InTabManager->AddLocalWorkspaceMenuCategory(LOCTEXT("WorkspaceCategory", "Dialogue Editor"));
	const TSharedRef<FWorkspaceItem> WorkspaceCategoryRef = WorkspaceMenuCategory.ToSharedRef();

	FAssetEditorToolkit::RegisterTabSpawners(InTabManager);

	InTabManager->RegisterTabSpawner(GraphTabId, FOnSpawnTab::CreateSP(this, &FBTZDialogueAssetEditor::SpawnTab_Graph))
		.SetDisplayName(LOCTEXT("GraphTab", "Graph"))
		.SetGroup(WorkspaceCategoryRef)
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "GraphEditor.EventGraph_16x"));

	InTabManager->RegisterTabSpawner(DetailsTabId, FOnSpawnTab::CreateSP(this, &FBTZDialogueAssetEditor::SpawnTab_Details))
		.SetDisplayName(LOCTEXT("DetailsTab", "Details"))
		.SetGroup(WorkspaceCategoryRef)
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Details"));

	InTabManager->RegisterTabSpawner(ValidationTabId, FOnSpawnTab::CreateSP(this, &FBTZDialogueAssetEditor::SpawnTab_Validation))
		.SetDisplayName(LOCTEXT("ValidationTab", "Validation"))
		.SetGroup(WorkspaceCategoryRef)
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Warning"));

	InTabManager->RegisterTabSpawner(LocalizationTabId, FOnSpawnTab::CreateSP(this, &FBTZDialogueAssetEditor::SpawnTab_Localization))
		.SetDisplayName(LOCTEXT("LocalizationTab", "Localization"))
		.SetGroup(WorkspaceCategoryRef)
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Translate"));

	InTabManager->RegisterTabSpawner(CompileDiffTabId, FOnSpawnTab::CreateSP(this, &FBTZDialogueAssetEditor::SpawnTab_CompileDiff))
		.SetDisplayName(LOCTEXT("CompileDiffTab", "Compile Diff"))
		.SetGroup(WorkspaceCategoryRef)
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.List"));

	InTabManager->RegisterTabSpawner(PreviewTabId, FOnSpawnTab::CreateSP(this, &FBTZDialogueAssetEditor::SpawnTab_Preview))
		.SetDisplayName(LOCTEXT("PreviewTab", "Preview"))
		.SetGroup(WorkspaceCategoryRef)
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Viewports"));
}

void FBTZDialogueAssetEditor::UnregisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
{
	FAssetEditorToolkit::UnregisterTabSpawners(InTabManager);
	InTabManager->UnregisterTabSpawner(GraphTabId);
	InTabManager->UnregisterTabSpawner(DetailsTabId);
	InTabManager->UnregisterTabSpawner(ValidationTabId);
	InTabManager->UnregisterTabSpawner(LocalizationTabId);
	InTabManager->UnregisterTabSpawner(CompileDiffTabId);
	InTabManager->UnregisterTabSpawner(PreviewTabId);
}

void FBTZDialogueAssetEditor::AddReferencedObjects(FReferenceCollector& Collector)
{
	Collector.AddReferencedObject(DialogueAsset);
	Collector.AddReferencedObject(DialogueGraph);
}

FString FBTZDialogueAssetEditor::GetReferencerName() const
{
	return TEXT("FBTZDialogueAssetEditor");
}

void FBTZDialogueAssetEditor::BindCommands()
{
	const FBTZDialogueAssetEditorCommands& Commands = FBTZDialogueAssetEditorCommands::Get();
	const TSharedRef<FUICommandList> CommandList = GetToolkitCommands();

	CommandList->MapAction(
		Commands.CompileGraph,
		FExecuteAction::CreateSP(this, &FBTZDialogueAssetEditor::CompileGraph),
		FCanExecuteAction::CreateLambda([this]() { return DialogueAsset != nullptr && DialogueGraph != nullptr; }));

	CommandList->MapAction(
		Commands.RebuildFromFlat,
		FExecuteAction::CreateSP(this, &FBTZDialogueAssetEditor::RebuildFromFlat),
		FCanExecuteAction::CreateLambda([this]() { return DialogueAsset != nullptr && DialogueAsset->Nodes.Num() > 0; }));

	CommandList->MapAction(
		Commands.AutoLayout,
		FExecuteAction::CreateSP(this, &FBTZDialogueAssetEditor::AutoLayoutGraph),
		FCanExecuteAction::CreateLambda([this]() { return DialogueGraph != nullptr; }));

	CommandList->MapAction(
		Commands.RefreshValidation,
		FExecuteAction::CreateLambda([this]() { RefreshValidation(true); }),
		FCanExecuteAction::CreateLambda([this]() { return DialogueGraph != nullptr; }));

	CommandList->MapAction(
		Commands.CopyMissingLocalizationKeys,
		FExecuteAction::CreateSP(this, &FBTZDialogueAssetEditor::CopyMissingLocalizationKeys),
		FCanExecuteAction::CreateLambda([this]() { return DialogueGraph != nullptr; }));

	CommandList->MapAction(
		Commands.AddMissingLocalizationStubs,
		FExecuteAction::CreateSP(this, &FBTZDialogueAssetEditor::AddMissingLocalizationStubs),
		FCanExecuteAction::CreateLambda([this]() { return DialogueGraph != nullptr; }));

	CommandList->MapAction(
		Commands.FindNext,
		FExecuteAction::CreateSP(this, &FBTZDialogueAssetEditor::FindNextGraphMatch),
		FCanExecuteAction::CreateLambda([this]() { return GraphSearchMatches.Num() > 0; }));

	CommandList->MapAction(
		Commands.FindPrevious,
		FExecuteAction::CreateSP(this, &FBTZDialogueAssetEditor::FindPreviousGraphMatch),
		FCanExecuteAction::CreateLambda([this]() { return GraphSearchMatches.Num() > 0; }));

	CommandList->MapAction(
		Commands.FocusGraphSearch,
		FExecuteAction::CreateSP(this, &FBTZDialogueAssetEditor::FocusGraphSearchBox),
		FCanExecuteAction::CreateLambda([this]() { return GraphSearchBox.IsValid(); }));

	CommandList->MapAction(
		Commands.StartPreview,
		FExecuteAction::CreateSP(this, &FBTZDialogueAssetEditor::StartDialoguePreview),
		FCanExecuteAction::CreateLambda([this]() { return DialogueAsset != nullptr; }));

	CommandList->MapAction(
		Commands.AdvancePreview,
		FExecuteAction::CreateSP(this, &FBTZDialogueAssetEditor::AdvanceDialoguePreview),
		FCanExecuteAction::CreateLambda([this]() { return PreviewPanel.IsValid(); }));

	CommandList->MapAction(
		Commands.AssignLocalizationKeys,
		FExecuteAction::CreateSP(this, &FBTZDialogueAssetEditor::AssignMissingLocalizationKeys),
		FCanExecuteAction::CreateLambda([this]() { return DialogueAsset != nullptr && DialogueGraph != nullptr; }));

	CommandList->MapAction(
		FGenericCommands::Get().Delete,
		FExecuteAction::CreateSP(this, &FBTZDialogueAssetEditor::DeleteSelectedNodes),
		FCanExecuteAction::CreateSP(this, &FBTZDialogueAssetEditor::CanDeleteSelectedNodes));
}

void FBTZDialogueAssetEditor::CreateInternalWidgets()
{
	FGraphAppearanceInfo AppearanceInfo;
	AppearanceInfo.CornerText = LOCTEXT("AppearanceCornerText", "BTZ DIALOGUE");

	SGraphEditor::FGraphEditorEvents GraphEvents;
	GraphEvents.OnSelectionChanged = SGraphEditor::FOnSelectionChanged::CreateSP(this, &FBTZDialogueAssetEditor::OnSelectedNodesChanged);
	GraphEvents.OnNodeDoubleClicked = FSingleNodeEvent::CreateSP(this, &FBTZDialogueAssetEditor::OnNodeDoubleClicked);

	GraphEditor = SNew(SGraphEditor)
		.AdditionalCommands(GetToolkitCommands())
		.Appearance(AppearanceInfo)
		.GraphToEdit(DialogueGraph)
		.GraphEvents(GraphEvents)
		.AutoExpandActionMenu(true)
		.ShowGraphStateOverlay(false);

	FPropertyEditorModule& PropertyEditorModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	FDetailsViewArgs DetailsArgs;
	DetailsArgs.bHideSelectionTip = true;
	DetailsArgs.NotifyHook = nullptr;
	DetailsView = PropertyEditorModule.CreateDetailView(DetailsArgs);
	DetailsView->SetObject(DialogueAsset);

	if (DialogueGraph)
	{
		GraphChangedHandle = DialogueGraph->AddOnGraphChangedHandler(
			FOnGraphChanged::FDelegate::CreateSP(this, &FBTZDialogueAssetEditor::OnGraphChanged));
	}

	ValidationPanel = SNew(SBTZDialogueValidationPanel)
		.OnRefreshRequested(FSimpleDelegate::CreateLambda([this]() { RefreshValidation(true); }))
		.OnIssueFocused(FOnBTZDialogueValidationIssueFocused::CreateSP(this, &FBTZDialogueAssetEditor::FocusValidationIssue));

	LocalizationPanel = SNew(SBTZDialogueLocalizationPanel)
		.OnRefreshRequested(FSimpleDelegate::CreateSP(this, &FBTZDialogueAssetEditor::RefreshLocalization))
		.OnAddStubsRequested(FSimpleDelegate::CreateSP(this, &FBTZDialogueAssetEditor::AddMissingLocalizationStubs))
		.OnAddVoStubsRequested(FSimpleDelegate::CreateSP(this, &FBTZDialogueAssetEditor::AddMissingVoStubs))
		.OnAddGestureStubsRequested(FSimpleDelegate::CreateSP(this, &FBTZDialogueAssetEditor::AddMissingGestureStubs))
		.OnOpenStringTableRequested(FSimpleDelegate::CreateLambda([this]()
		{
			OpenNarrativeContentAsset(EBTZNarrativeContentAssetKind::StringTable);
		}))
		.OnOpenVoTableRequested(FSimpleDelegate::CreateLambda([this]()
		{
			OpenNarrativeContentAsset(EBTZNarrativeContentAssetKind::VoDataTable);
		}))
		.OnOpenGestureTableRequested(FSimpleDelegate::CreateLambda([this]()
		{
			OpenNarrativeContentAsset(EBTZNarrativeContentAssetKind::GestureDataTable);
		}))
		.OnEntryFocused(FOnBTZDialogueLocalizationEntryFocused::CreateSP(this, &FBTZDialogueAssetEditor::FocusLocalizationEntry));

	CompileDiffPanel = SNew(SBTZDialogueCompileDiffPanel);

	PreviewPanel = SNew(SBTZDialoguePreviewPanel)
		.OnNodeFocused(FOnBTZDialoguePreviewNodeFocused::CreateSP(this, &FBTZDialogueAssetEditor::FocusPreviewNode))
		.OnCompileRequested(FSimpleDelegate::CreateSP(this, &FBTZDialogueAssetEditor::CompileGraph))
		.OnStartFromSelectionRequested(FOnBTZDialoguePreviewStartFromSelectionRequested::CreateSP(
			this,
			&FBTZDialogueAssetEditor::StartDialoguePreviewFromSelection));

	if (PreviewPanel.IsValid())
	{
		PreviewPanel->SetDialogueAsset(DialogueAsset);
	}
}

TSharedRef<SWidget> FBTZDialogueAssetEditor::CreateGraphToolbar()
{
	const FBTZDialogueAssetEditorCommands& Commands = FBTZDialogueAssetEditorCommands::Get();
	FToolBarBuilder ToolbarBuilder(GetToolkitCommands(), FMultiBoxCustomization::None);

	ToolbarBuilder.AddToolBarButton(Commands.CompileGraph);
	ToolbarBuilder.AddToolBarButton(Commands.AutoLayout);
	ToolbarBuilder.AddToolBarButton(Commands.RebuildFromFlat);
	ToolbarBuilder.AddToolBarButton(Commands.RefreshValidation);
	ToolbarBuilder.AddToolBarButton(Commands.StartPreview);
	ToolbarBuilder.AddToolBarButton(Commands.AssignLocalizationKeys);
	ToolbarBuilder.AddToolBarButton(Commands.CopyMissingLocalizationKeys);
	ToolbarBuilder.AddToolBarButton(Commands.AddMissingLocalizationStubs);

	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)
		[
			ToolbarBuilder.MakeWidget()
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f).VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("SearchLabel", "Search:"))
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f).VAlign(VAlign_Center)
		[
			SAssignNew(GraphSearchBox, SEditableTextBox)
			.MinDesiredWidth(220.f)
			.HintText(LOCTEXT("SearchHint", "NodeId, text, keys, comment..."))
			.OnTextChanged_Lambda([this](const FText& NewText)
			{
				GraphSearchQuery = NewText.ToString();
				ExecuteGraphSearch();
			})
			.OnTextCommitted_Lambda([this](const FText& NewText, ETextCommit::Type CommitType)
			{
				GraphSearchQuery = NewText.ToString();
				ExecuteGraphSearch();
				if (CommitType == ETextCommit::OnEnter && GraphSearchMatches.Num() > 0)
				{
					FindNextGraphMatch();
				}
			})
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f).VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text_Lambda([this]()
			{
				if (GraphSearchMatches.Num() == 0)
				{
					return GraphSearchQuery.IsEmpty()
						? LOCTEXT("SearchIdle", "")
						: LOCTEXT("SearchNoMatches", "0 matches");
				}

				const int32 DisplayIndex = CurrentGraphSearchIndex == INDEX_NONE ? 0 : CurrentGraphSearchIndex + 1;
				return FText::Format(
					LOCTEXT("SearchMatchCount", "{0}/{1}"),
					FText::AsNumber(DisplayIndex),
					FText::AsNumber(GraphSearchMatches.Num()));
			})
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f).VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text_Lambda([this]()
			{
				if (!DialogueAsset)
				{
					return LOCTEXT("NoAsset", "No asset");
				}
				return DialogueAsset->bGraphCompiled
					? LOCTEXT("Compiled", "Graph: compiled")
					: LOCTEXT("Dirty", "Graph: not compiled");
			})
		];
}

TSharedRef<SDockTab> FBTZDialogueAssetEditor::SpawnTab_Graph(const FSpawnTabArgs& Args)
{
	check(Args.GetTabId() == GraphTabId);

	return SNew(SDockTab)
		.Label(LOCTEXT("GraphTitle", "Graph"))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				CreateGraphToolbar()
			]
			+ SVerticalBox::Slot().FillHeight(1.f)
			[
				GraphEditor.ToSharedRef()
			]
		];
}

TSharedRef<SDockTab> FBTZDialogueAssetEditor::SpawnTab_Details(const FSpawnTabArgs& Args)
{
	check(Args.GetTabId() == DetailsTabId);

	return SNew(SDockTab)
		.Label(LOCTEXT("DetailsTitle", "Details"))
		[
			DetailsView.ToSharedRef()
		];
}

TSharedRef<SDockTab> FBTZDialogueAssetEditor::SpawnTab_Validation(const FSpawnTabArgs& Args)
{
	check(Args.GetTabId() == ValidationTabId);

	return SNew(SDockTab)
		.Label(LOCTEXT("ValidationTitle", "Validation"))
		[
			ValidationPanel.ToSharedRef()
		];
}

TSharedRef<SDockTab> FBTZDialogueAssetEditor::SpawnTab_Localization(const FSpawnTabArgs& Args)
{
	check(Args.GetTabId() == LocalizationTabId);

	return SNew(SDockTab)
		.Label(LOCTEXT("LocalizationTitle", "Localization"))
		[
			LocalizationPanel.ToSharedRef()
		];
}

TSharedRef<SDockTab> FBTZDialogueAssetEditor::SpawnTab_CompileDiff(const FSpawnTabArgs& Args)
{
	check(Args.GetTabId() == CompileDiffTabId);

	return SNew(SDockTab)
		.Label(LOCTEXT("CompileDiffTitle", "Compile Diff"))
		[
			CompileDiffPanel.ToSharedRef()
		];
}

TSharedRef<SDockTab> FBTZDialogueAssetEditor::SpawnTab_Preview(const FSpawnTabArgs& Args)
{
	check(Args.GetTabId() == PreviewTabId);

	return SNew(SDockTab)
		.Label(LOCTEXT("PreviewTitle", "Preview"))
		[
			PreviewPanel.ToSharedRef()
		];
}

void FBTZDialogueAssetEditor::OnSelectedNodesChanged(const TSet<UObject*>& NewSelection)
{
	TArray<UObject*> DetailObjects;
	if (NewSelection.Num() == 0)
	{
		if (DialogueAsset)
		{
			DetailObjects.Add(DialogueAsset);
		}
	}
	else
	{
		DetailObjects = NewSelection.Array();
	}

	DetailsView->SetObjects(DetailObjects);
}

void FBTZDialogueAssetEditor::OnNodeDoubleClicked(UEdGraphNode* Node)
{
	RefreshDetailsView();
}

void FBTZDialogueAssetEditor::OnGraphChanged(const FEdGraphEditAction& Action)
{
	if (bIsHandlingGraphRefresh)
	{
		return;
	}

	if (Action.Action == GRAPHACTION_SelectNode)
	{
		return;
	}

	if (DialogueGraph)
	{
		BTZDialogueGraphNavigation::ClearPathHighlights(DialogueGraph);
	}
	MarkGraphDirty();
}

void FBTZDialogueAssetEditor::ScheduleGraphRefreshPanels()
{
	if (bGraphRefreshPanelsScheduled)
	{
		return;
	}

	bGraphRefreshPanelsScheduled = true;
	const TWeakPtr<FBTZDialogueAssetEditor> WeakEditor = SharedThis(this);
	GEditor->GetTimerManager()->SetTimerForNextTick(FTimerDelegate::CreateLambda([WeakEditor]()
	{
		const TSharedPtr<FBTZDialogueAssetEditor> Editor = WeakEditor.Pin();
		if (!Editor.IsValid())
		{
			return;
		}

		Editor->bGraphRefreshPanelsScheduled = false;
		Editor->RefreshValidation();
		Editor->RefreshLocalization();
	}));
}

void FBTZDialogueAssetEditor::CompileGraph()
{
	if (!DialogueAsset)
	{
		return;
	}

	const FBTZDialogueCompileSnapshot BeforeSnapshot = FBTZDialogueCompileSnapshot::FromAsset(DialogueAsset);

	FBTZDialogueGraphValidationResult Result;
	const bool bSuccess = BTZDialogueGraphEditorUtils::TryCompileAsset(DialogueAsset, &Result);
	BTZDialogueGraphEditorUtils::ShowValidationFeedback(LOCTEXT("CompileTitle", "Compile Dialogue"), Result);

	if (bSuccess)
	{
		const FBTZDialogueCompileSnapshot AfterSnapshot = FBTZDialogueCompileSnapshot::FromAsset(DialogueAsset);
		BTZDialogueGraphCompileDiff::ComputeDiff(BeforeSnapshot, AfterSnapshot, CachedCompileDiff);
		if (CompileDiffPanel.IsValid())
		{
			CompileDiffPanel->SetDiffResult(CachedCompileDiff);
		}

		if (CachedCompileDiff.HasChanges())
		{
			FNotificationInfo DiffInfo(FText::Format(
				LOCTEXT("CompileDiffSummary", "Compile changed {0} runtime item(s). See Compile Diff tab."),
				FText::AsNumber(CachedCompileDiff.Entries.Num())));
			DiffInfo.ExpireDuration = 5.f;
			FSlateNotificationManager::Get().AddNotification(DiffInfo);
		}

		RefreshDetailsView();
	}
	RefreshValidation(true);
	RefreshLocalization();

	if (PreviewPanel.IsValid())
	{
		PreviewPanel->NotifyAssetCompiled();
	}
}

void FBTZDialogueAssetEditor::RebuildFromFlat()
{
	if (!DialogueAsset)
	{
		return;
	}

	FBTZDialogueGraphValidationResult Result;
	if (BTZDialogueGraphCompiler::RebuildGraphFromFlat(DialogueAsset, Result))
	{
		DialogueGraph = Cast<UBTZDialogueGraph>(DialogueAsset->EditorGraph);
		if (GraphEditor.IsValid())
		{
			GraphEditor->NotifyGraphChanged();
		}
		RefreshDetailsView();
	}

	BTZDialogueGraphEditorUtils::ShowValidationFeedback(LOCTEXT("RebuildTitle", "Import Flat Dialogue"), Result);
	RefreshValidation();
	RefreshLocalization();
}

void FBTZDialogueAssetEditor::AutoLayoutGraph()
{
	if (!DialogueGraph || !DialogueAsset)
	{
		return;
	}

	DialogueGraph->Modify();
	BTZDialogueGraphLayout::AutoLayout(DialogueGraph);
	if (GraphEditor.IsValid())
	{
		GraphEditor->NotifyGraphChanged();
	}
	DialogueAsset->MarkPackageDirty();
	MarkGraphDirty();
	RefreshValidation();
	RefreshLocalization();
}

void FBTZDialogueAssetEditor::RefreshValidation(const bool bFullValidation)
{
	if (!DialogueGraph)
	{
		return;
	}

	TGuardValue<bool> RefreshGuard(bIsHandlingGraphRefresh, true);

	FBTZDialogueGraphValidationResult Result;
	BTZDialogueGraphValidator::ValidateAll(
		DialogueGraph,
		Result,
		bFullValidation,
		bFullValidation);

	if (bFullValidation)
	{
		BTZDialogueGraphEditorUtils::ApplyValidationHighlights(DialogueGraph, Result, true);
		for (UEdGraphNode* Node : DialogueGraph->Nodes)
		{
			DialogueGraph->NotifyNodeChanged(Node);
		}
	}
	else
	{
		for (UEdGraphNode* Node : DialogueGraph->Nodes)
		{
			if (UBTZDialogueGraphNode* DialogueNode = Cast<UBTZDialogueGraphNode>(Node))
			{
				DialogueNode->ClearValidationHighlight();
				DialogueGraph->NotifyNodeChanged(Node);
			}
		}
	}

	if (ValidationPanel.IsValid())
	{
		ValidationPanel->SetValidationResult(Result);
	}
}

void FBTZDialogueAssetEditor::RefreshLocalization()
{
	if (!DialogueGraph)
	{
		return;
	}

	TGuardValue<bool> RefreshGuard(bIsHandlingGraphRefresh, true);

	BTZDialogueGraphLocalization::ClearChoicePinHighlights(DialogueGraph);
	BTZDialogueGraphLocalization::BuildReport(DialogueGraph, CachedLocalizationReport);
	BTZDialogueGraphContent::BuildGestureReport(DialogueGraph, CachedContentReport);
	if (LocalizationPanel.IsValid())
	{
		LocalizationPanel->SetReport(CachedLocalizationReport);
		LocalizationPanel->SetContentReport(CachedContentReport);
	}

	if (GraphEditor.IsValid())
	{
		GraphEditor->NotifyGraphChanged();
	}
}

void FBTZDialogueAssetEditor::FocusGraphNode(UEdGraphNode* Node)
{
	if (!Node || !GraphEditor.IsValid())
	{
		return;
	}

	ApplyPathHighlightToNode(Node);

	GraphEditor->ClearSelectionSet();
	GraphEditor->SetNodeSelection(Node, true);
	GraphEditor->JumpToNode(Node, false, true);

	if (DetailsView.IsValid())
	{
		TArray<UObject*> DetailObjects;
		DetailObjects.Add(Node);
		DetailsView->SetObjects(DetailObjects);
	}

	if (GraphEditor.IsValid())
	{
		GraphEditor->NotifyGraphChanged();
	}
}

void FBTZDialogueAssetEditor::FocusValidationIssue(const FBTZDialogueGraphValidationIssue& Issue)
{
	FocusGraphNode(Issue.GraphNode.Get());
}

void FBTZDialogueAssetEditor::FocusLocalizationEntry(const FBTZDialogueLocalizationKeyEntry& Entry)
{
	BTZDialogueGraphLocalization::ClearChoicePinHighlights(DialogueGraph);
	FocusGraphNode(Entry.GraphNode.Get());

	if (UBTZDialogueGraphNode_Choice* ChoiceNode = Cast<UBTZDialogueGraphNode_Choice>(Entry.GraphNode.Get()))
	{
		if (Entry.ChoiceIndex != INDEX_NONE)
		{
			ChoiceNode->SetHighlightedChoiceIndex(Entry.ChoiceIndex);
		}
	}

	if (GraphEditor.IsValid())
	{
		GraphEditor->NotifyGraphChanged();
	}
}

void FBTZDialogueAssetEditor::CopyMissingLocalizationKeys()
{
	if (!DialogueGraph)
	{
		return;
	}

	BTZDialogueGraphLocalization::BuildReport(DialogueGraph, CachedLocalizationReport);
	const FString Plain = CachedLocalizationReport.BuildMissingKeysPlain();
	if (!BTZDialogueGraphLocalization::CopyTextToClipboard(Plain))
	{
		FNotificationInfo Info(LOCTEXT("CopyKeysEmpty", "No missing localization keys to copy."));
		Info.ExpireDuration = 3.f;
		FSlateNotificationManager::Get().AddNotification(Info);
		return;
	}

	FNotificationInfo Info(FText::Format(
		LOCTEXT("CopyKeysDone", "Copied {0} missing localization key(s) to clipboard."),
		FText::AsNumber(CachedLocalizationReport.GetMissingCount())));
	Info.ExpireDuration = 3.f;
	FSlateNotificationManager::Get().AddNotification(Info);

	if (LocalizationPanel.IsValid())
	{
		LocalizationPanel->SetReport(CachedLocalizationReport);
	}
}

void FBTZDialogueAssetEditor::AddMissingLocalizationStubs()
{
	if (!DialogueGraph)
	{
		return;
	}

	BTZDialogueGraphLocalization::BuildReport(DialogueGraph, CachedLocalizationReport);
	FBTZDialogueLocalizationStubResult Result;
	if (!BTZDialogueGraphLocalization::AddMissingKeysToStringTable(CachedLocalizationReport, Result))
	{
		NotifyStubResult(LOCTEXT("AddStubsDone", "Added {0} stub key(s) to Dialogue String Table."), Result);
		return;
	}

	RefreshLocalization();
	NotifyStubResult(LOCTEXT("AddStubsDone", "Added {0} stub key(s) to Dialogue String Table."), Result);
}

void FBTZDialogueAssetEditor::AddMissingVoStubs()
{
	if (!DialogueGraph)
	{
		return;
	}

	BTZDialogueGraphLocalization::BuildReport(DialogueGraph, CachedLocalizationReport);
	FBTZDialogueLocalizationStubResult Result;
	if (!BTZDialogueGraphContent::AddMissingVoRows(CachedLocalizationReport, Result))
	{
		NotifyStubResult(LOCTEXT("AddVoStubsDone", "Added {0} stub VO row(s) to Dialogue VO Data Table."), Result);
		return;
	}

	RefreshLocalization();
	NotifyStubResult(LOCTEXT("AddVoStubsDone", "Added {0} stub VO row(s) to Dialogue VO Data Table."), Result);
}

void FBTZDialogueAssetEditor::AddMissingGestureStubs()
{
	if (!DialogueGraph)
	{
		return;
	}

	BTZDialogueGraphContent::BuildGestureReport(DialogueGraph, CachedContentReport);
	FBTZDialogueLocalizationStubResult Result;
	if (!BTZDialogueGraphContent::AddMissingGestureRows(CachedContentReport, Result))
	{
		NotifyStubResult(LOCTEXT("AddGestureStubsDone", "Added {0} stub gesture row(s) to Dialogue Gesture Data Table."), Result);
		return;
	}

	RefreshLocalization();
	NotifyStubResult(LOCTEXT("AddGestureStubsDone", "Added {0} stub gesture row(s) to Dialogue Gesture Data Table."), Result);
}

void FBTZDialogueAssetEditor::OpenNarrativeContentAsset(const EBTZNarrativeContentAssetKind AssetKind)
{
	FString ErrorMessage;
	if (!BTZDialogueGraphContent::OpenNarrativeContentAsset(AssetKind, ErrorMessage))
	{
		FNotificationInfo Info(FText::FromString(ErrorMessage));
		Info.ExpireDuration = 4.f;
		FSlateNotificationManager::Get().AddNotification(Info);
	}
}

void FBTZDialogueAssetEditor::ExecuteGraphSearch()
{
	GraphSearchMatches.Reset();
	CurrentGraphSearchIndex = INDEX_NONE;

	if (!DialogueGraph || GraphSearchQuery.TrimStartAndEnd().IsEmpty())
	{
		return;
	}

	BTZDialogueGraphNavigation::SearchGraph(DialogueGraph, GraphSearchQuery, GraphSearchMatches);
	if (GraphSearchMatches.Num() > 0)
	{
		CurrentGraphSearchIndex = 0;
	}
}

void FBTZDialogueAssetEditor::ApplyPathHighlightToNode(UEdGraphNode* Node)
{
	if (!DialogueGraph || !Node)
	{
		return;
	}

	UBTZDialogueGraphNode* DialogueNode = Cast<UBTZDialogueGraphNode>(Node);
	if (!DialogueNode)
	{
		BTZDialogueGraphNavigation::ClearPathHighlights(DialogueGraph);
		return;
	}

	TArray<UBTZDialogueGraphNode*> PathNodes;
	TArray<int32> ChoicePinIndices;
	if (BTZDialogueGraphNavigation::FindShortestPathFromStart(DialogueGraph, DialogueNode, PathNodes, ChoicePinIndices))
	{
		BTZDialogueGraphNavigation::ApplyPathHighlight(DialogueGraph, PathNodes, ChoicePinIndices);
	}
	else
	{
		BTZDialogueGraphNavigation::ClearPathHighlights(DialogueGraph);
	}
}

void FBTZDialogueAssetEditor::FocusCurrentSearchMatch()
{
	if (!GraphSearchMatches.IsValidIndex(CurrentGraphSearchIndex))
	{
		return;
	}

	const FBTZDialogueGraphSearchMatch& Match = GraphSearchMatches[CurrentGraphSearchIndex];
	if (!Match.IsValid())
	{
		ExecuteGraphSearch();
		if (!GraphSearchMatches.IsValidIndex(CurrentGraphSearchIndex))
		{
			return;
		}
	}

	FocusGraphNode(GraphSearchMatches[CurrentGraphSearchIndex].GraphNode.Get());
}

void FBTZDialogueAssetEditor::FindNextGraphMatch()
{
	if (GraphSearchMatches.Num() == 0)
	{
		ExecuteGraphSearch();
	}

	if (GraphSearchMatches.Num() == 0)
	{
		return;
	}

	if (CurrentGraphSearchIndex == INDEX_NONE)
	{
		CurrentGraphSearchIndex = 0;
	}
	else
	{
		CurrentGraphSearchIndex = (CurrentGraphSearchIndex + 1) % GraphSearchMatches.Num();
	}

	FocusCurrentSearchMatch();
}

void FBTZDialogueAssetEditor::FindPreviousGraphMatch()
{
	if (GraphSearchMatches.Num() == 0)
	{
		ExecuteGraphSearch();
	}

	if (GraphSearchMatches.Num() == 0)
	{
		return;
	}

	if (CurrentGraphSearchIndex == INDEX_NONE)
	{
		CurrentGraphSearchIndex = GraphSearchMatches.Num() - 1;
	}
	else
	{
		CurrentGraphSearchIndex = (CurrentGraphSearchIndex - 1 + GraphSearchMatches.Num()) % GraphSearchMatches.Num();
	}

	FocusCurrentSearchMatch();
}

void FBTZDialogueAssetEditor::FocusGraphSearchBox()
{
	if (GraphSearchBox.IsValid())
	{
		FSlateApplication::Get().SetKeyboardFocus(GraphSearchBox.ToSharedRef(), EFocusCause::SetDirectly);
		GraphSearchBox->SelectAllText();
	}
}

void FBTZDialogueAssetEditor::StartDialoguePreview()
{
	if (PreviewPanel.IsValid())
	{
		PreviewPanel->StartFromResolvedStart();
	}
}

void FBTZDialogueAssetEditor::StartDialoguePreviewFromSelection()
{
	if (!PreviewPanel.IsValid() || !DialogueGraph)
	{
		return;
	}

	const FGraphPanelSelectionSet Selection = GetSelectedNodes();
	if (Selection.Num() != 1)
	{
		FNotificationInfo Info(LOCTEXT("PreviewSelectOne", "Select exactly one graph node to start preview from."));
		Info.ExpireDuration = 3.f;
		FSlateNotificationManager::Get().AddNotification(Info);
		return;
	}

	UBTZDialogueGraphNode* SelectedNode = nullptr;
	for (UObject* Obj : Selection)
	{
		SelectedNode = Cast<UBTZDialogueGraphNode>(Obj);
		break;
	}

	const FBTZDialogueNodeId StartNodeId = ResolvePreviewStartNodeId(DialogueGraph, SelectedNode);
	if (!StartNodeId.IsValid())
	{
		FNotificationInfo Info(LOCTEXT("PreviewInvalidStart", "Could not resolve a runtime node from the selection."));
		Info.ExpireDuration = 3.f;
		FSlateNotificationManager::Get().AddNotification(Info);
		return;
	}

	PreviewPanel->TryStartFromNode(StartNodeId);
}

void FBTZDialogueAssetEditor::AdvanceDialoguePreview()
{
	if (PreviewPanel.IsValid())
	{
		PreviewPanel->AdvancePreview();
	}
}

void FBTZDialogueAssetEditor::FocusPreviewNode(const FName NodeId)
{
	if (UBTZDialogueGraphNode* GraphNode = FindDialogueGraphNodeById(DialogueGraph, NodeId))
	{
		FocusGraphNode(GraphNode);
	}
}

void FBTZDialogueAssetEditor::AssignMissingLocalizationKeys()
{
	if (!DialogueAsset || !DialogueGraph)
	{
		return;
	}

	FBTZDialogueKeyAssignResult Result;
	const bool bChanged = BTZDialogueGraphKeyGeneration::AssignMissingLocalizationKeys(DialogueAsset, DialogueGraph, Result);
	if (GraphEditor.IsValid())
	{
		GraphEditor->NotifyGraphChanged();
	}
	MarkGraphDirty();
	RefreshLocalization();

	if (!bChanged)
	{
		FNotificationInfo Info(LOCTEXT("AssignKeysNone", "No missing LineId or ChoiceTextKey values to assign."));
		Info.ExpireDuration = 3.f;
		FSlateNotificationManager::Get().AddNotification(Info);
		return;
	}

	FNotificationInfo Info(FText::Format(
		LOCTEXT("AssignKeysDone", "Assigned {0} line key(s) and {1} choice key(s)."),
		FText::AsNumber(Result.LineKeysAssigned),
		FText::AsNumber(Result.ChoiceKeysAssigned)));
	Info.ExpireDuration = 4.f;
	FSlateNotificationManager::Get().AddNotification(Info);
}

void FBTZDialogueAssetEditor::MarkGraphDirty()
{
	if (DialogueAsset)
	{
		DialogueAsset->bGraphCompiled = false;
	}
}

FGraphPanelSelectionSet FBTZDialogueAssetEditor::GetSelectedNodes() const
{
	FGraphPanelSelectionSet Selection;
	if (GraphEditor.IsValid())
	{
		Selection = GraphEditor->GetSelectedNodes();
	}
	return Selection;
}

void FBTZDialogueAssetEditor::RefreshDetailsView()
{
	if (!DetailsView.IsValid())
	{
		return;
	}

	TArray<UObject*> Objects;
	for (UObject* Obj : GetSelectedNodes())
	{
		Objects.Add(Obj);
	}
	if (Objects.Num() == 0 && DialogueAsset)
	{
		Objects.Add(DialogueAsset);
	}
	DetailsView->SetObjects(Objects);
}

bool FBTZDialogueAssetEditor::CanDeleteSelectedNodes() const
{
	if (!DialogueGraph)
	{
		return false;
	}

	for (UObject* Obj : GetSelectedNodes())
	{
		if (const UEdGraphNode* Node = Cast<UEdGraphNode>(Obj))
		{
			if (Node->CanUserDeleteNode())
			{
				return true;
			}
		}
	}

	return false;
}

void FBTZDialogueAssetEditor::DeleteSelectedNodes()
{
	if (!DialogueGraph || !GraphEditor.IsValid())
	{
		return;
	}

	TArray<UEdGraphNode*> NodesToDelete;
	for (UObject* Obj : GetSelectedNodes())
	{
		if (UEdGraphNode* Node = Cast<UEdGraphNode>(Obj))
		{
			if (Node->CanUserDeleteNode())
			{
				NodesToDelete.AddUnique(Node);
			}
		}
	}

	if (NodesToDelete.Num() == 0)
	{
		return;
	}

	const FScopedTransaction Transaction(LOCTEXT("DeleteDialogueNodes", "Delete Dialogue Nodes"));
	DialogueGraph->Modify();

	const UEdGraphSchema* Schema = DialogueGraph->GetSchema();
	for (UEdGraphNode* Node : NodesToDelete)
	{
		if (Schema)
		{
			Schema->SafeDeleteNodeFromGraph(DialogueGraph, Node);
		}
	}

	MarkGraphDirty();
	GraphEditor->ClearSelectionSet();
	GraphEditor->NotifyGraphChanged();
	RefreshDetailsView();
}

#undef LOCTEXT_NAMESPACE
