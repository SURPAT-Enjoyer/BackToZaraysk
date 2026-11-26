// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Quest/AssetEditor/BTZQuestAssetEditor.h"

#include "BackToZarayskEditor/Quest/AssetEditor/BTZQuestAssetEditorCommands.h"
#include "BackToZarayskEditor/Quest/AssetEditor/SBTZQuestReferencesPanel.h"
#include "BackToZarayskEditor/Quest/AssetEditor/SBTZQuestValidationPanel.h"
#include "BackToZarayskEditor/Quest/BTZQuestEditorUtils.h"
#include "BackToZarayskEditor/Quest/BTZQuestValidator.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestDefinition.h"

#include "Framework/Docking/TabManager.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "IDetailsView.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "Styling/AppStyle.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "BTZQuestAssetEditor"

const FName FBTZQuestAssetEditor::DetailsTabId(TEXT("BTZQuestAssetEditor_Details"));
const FName FBTZQuestAssetEditor::ValidationTabId(TEXT("BTZQuestAssetEditor_Validation"));
const FName FBTZQuestAssetEditor::ReferencesTabId(TEXT("BTZQuestAssetEditor_References"));

void FBTZQuestAssetEditor::InitQuestAssetEditor(
	const EToolkitMode::Type Mode,
	const TSharedPtr<IToolkitHost>& InitToolkitHost,
	UBTZQuestDefinition* InAsset)
{
	QuestAsset = InAsset;
	check(QuestAsset);

	FBTZQuestAssetEditorCommands::Register();
	BindCommands();
	CreateInternalWidgets();

	const TSharedRef<FTabManager::FLayout> Layout = FTabManager::NewLayout("Standalone_BTZQuestAssetEditor_Layout_v1")
		->AddArea
		(
			FTabManager::NewPrimaryArea()->SetOrientation(Orient_Horizontal)
			->Split
			(
				FTabManager::NewStack()
				->SetSizeCoefficient(0.62f)
				->AddTab(DetailsTabId, ETabState::OpenedTab)
				->SetHideTabWell(false)
			)
			->Split
			(
				FTabManager::NewSplitter()->SetOrientation(Orient_Vertical)->SetSizeCoefficient(0.38f)
				->Split
				(
					FTabManager::NewStack()
					->SetSizeCoefficient(0.55f)
					->AddTab(ValidationTabId, ETabState::OpenedTab)
				)
				->Split
				(
					FTabManager::NewStack()
					->SetSizeCoefficient(0.45f)
					->AddTab(ReferencesTabId, ETabState::OpenedTab)
				)
			)
		);

	InitAssetEditor(
		Mode,
		InitToolkitHost,
		TEXT("BTZQuestAssetEditorApp"),
		Layout,
		true,
		true,
		QuestAsset);

	RefreshValidation();
	RefreshReferences();
}

FName FBTZQuestAssetEditor::GetToolkitFName() const
{
	return FName(TEXT("BTZQuestAssetEditor"));
}

FText FBTZQuestAssetEditor::GetBaseToolkitName() const
{
	return LOCTEXT("AppLabel", "BTZ Quest Editor");
}

FString FBTZQuestAssetEditor::GetWorldCentricTabPrefix() const
{
	return TEXT("BTZQuest ");
}

FLinearColor FBTZQuestAssetEditor::GetWorldCentricTabColorScale() const
{
	return FLinearColor(0.7f, 0.45f, 0.15f, 0.5f);
}

void FBTZQuestAssetEditor::RegisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
{
	WorkspaceMenuCategory = InTabManager->AddLocalWorkspaceMenuCategory(LOCTEXT("WorkspaceMenu", "BTZ Quest Editor"));
	const TSharedRef<FWorkspaceItem> WorkspaceMenuCategoryRef = WorkspaceMenuCategory.ToSharedRef();

	FAssetEditorToolkit::RegisterTabSpawners(InTabManager);

	InTabManager->RegisterTabSpawner(DetailsTabId, FOnSpawnTab::CreateSP(this, &FBTZQuestAssetEditor::SpawnTab_Details))
		.SetDisplayName(LOCTEXT("DetailsTab", "Details"))
		.SetGroup(WorkspaceMenuCategoryRef)
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Details"));

	InTabManager->RegisterTabSpawner(ValidationTabId, FOnSpawnTab::CreateSP(this, &FBTZQuestAssetEditor::SpawnTab_Validation))
		.SetDisplayName(LOCTEXT("ValidationTab", "Validation"))
		.SetGroup(WorkspaceMenuCategoryRef)
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Error"));

	InTabManager->RegisterTabSpawner(ReferencesTabId, FOnSpawnTab::CreateSP(this, &FBTZQuestAssetEditor::SpawnTab_References))
		.SetDisplayName(LOCTEXT("ReferencesTab", "References"))
		.SetGroup(WorkspaceMenuCategoryRef)
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Search"));
}

void FBTZQuestAssetEditor::UnregisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
{
	FAssetEditorToolkit::UnregisterTabSpawners(InTabManager);
	InTabManager->UnregisterTabSpawner(DetailsTabId);
	InTabManager->UnregisterTabSpawner(ValidationTabId);
	InTabManager->UnregisterTabSpawner(ReferencesTabId);
}

bool FBTZQuestAssetEditor::CanSaveAsset() const
{
	FBTZQuestValidationResult Result;
	return BTZQuestEditorUtils::CanSaveQuestAsset(QuestAsset, Result);
}

void FBTZQuestAssetEditor::AddReferencedObjects(FReferenceCollector& Collector)
{
	Collector.AddReferencedObject(QuestAsset);
}

FString FBTZQuestAssetEditor::GetReferencerName() const
{
	return TEXT("FBTZQuestAssetEditor");
}

TSharedRef<SDockTab> FBTZQuestAssetEditor::SpawnTab_Details(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.Label(LOCTEXT("DetailsTabTitle", "Details"))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
			[
				CreateToolbar()
			]
			+ SVerticalBox::Slot().FillHeight(1.f)
			[
				DetailsView.ToSharedRef()
			]
		];
}

TSharedRef<SDockTab> FBTZQuestAssetEditor::SpawnTab_Validation(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.Label(LOCTEXT("ValidationTabTitle", "Validation"))
		[
			ValidationPanel.ToSharedRef()
		];
}

TSharedRef<SDockTab> FBTZQuestAssetEditor::SpawnTab_References(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.Label(LOCTEXT("ReferencesTabTitle", "References"))
		[
			ReferencesPanel.ToSharedRef()
		];
}

void FBTZQuestAssetEditor::BindCommands()
{
	const FBTZQuestAssetEditorCommands& Commands = FBTZQuestAssetEditorCommands::Get();
	ToolkitCommands->MapAction(
		Commands.RefreshValidation,
		FExecuteAction::CreateSP(this, &FBTZQuestAssetEditor::RefreshValidation));
	ToolkitCommands->MapAction(
		Commands.RegisterInSettings,
		FExecuteAction::CreateSP(this, &FBTZQuestAssetEditor::RegisterInSettings));
	ToolkitCommands->MapAction(
		Commands.FindReferences,
		FExecuteAction::CreateSP(this, &FBTZQuestAssetEditor::RefreshReferences));
}

void FBTZQuestAssetEditor::CreateInternalWidgets()
{
	FPropertyEditorModule& PropertyEditorModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	FDetailsViewArgs DetailsViewArgs;
	DetailsViewArgs.bAllowSearch = true;
	DetailsViewArgs.bShowPropertyMatrixButton = false;
	DetailsViewArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	DetailsViewArgs.NotifyHook = nullptr;

	DetailsView = PropertyEditorModule.CreateDetailView(DetailsViewArgs);
	DetailsView->OnFinishedChangingProperties().AddSP(this, &FBTZQuestAssetEditor::OnFinishedChangingProperties);
	DetailsView->SetObject(QuestAsset);

	ValidationPanel = SNew(SBTZQuestValidationPanel)
		.OnRefreshRequested(FSimpleDelegate::CreateSP(this, &FBTZQuestAssetEditor::RefreshValidation));

	ReferencesPanel = SNew(SBTZQuestReferencesPanel)
		.OnRefreshRequested(FSimpleDelegate::CreateSP(this, &FBTZQuestAssetEditor::RefreshReferences));
}

TSharedRef<SWidget> FBTZQuestAssetEditor::CreateToolbar()
{
	FToolBarBuilder ToolbarBuilder(ToolkitCommands, FMultiBoxCustomization::None);
	ToolbarBuilder.AddToolBarButton(FBTZQuestAssetEditorCommands::Get().RegisterInSettings);
	ToolbarBuilder.AddToolBarButton(FBTZQuestAssetEditorCommands::Get().RefreshValidation);
	ToolbarBuilder.AddToolBarButton(FBTZQuestAssetEditorCommands::Get().FindReferences);
	return ToolbarBuilder.MakeWidget();
}

void FBTZQuestAssetEditor::RefreshValidation()
{
	BTZQuestValidator::Validate(QuestAsset, CachedValidation);
	if (ValidationPanel.IsValid())
	{
		ValidationPanel->SetValidationResult(CachedValidation);
	}
}

void FBTZQuestAssetEditor::RegisterInSettings()
{
	FString Error;
	if (!BTZQuestEditorUtils::RegisterQuestInSettings(QuestAsset, &Error))
	{
		BTZQuestEditorUtils::ShowValidationFeedback(
			LOCTEXT("RegisterFailed", "Register Failed"),
			CachedValidation);
	}
	RefreshValidation();
}

void FBTZQuestAssetEditor::RefreshReferences()
{
	BTZQuestEditorUtils::CollectDialogueReferences(QuestAsset, CachedReferences);
	if (ReferencesPanel.IsValid())
	{
		ReferencesPanel->SetReferences(CachedReferences);
	}
}

void FBTZQuestAssetEditor::OnFinishedChangingProperties(const FPropertyChangedEvent& Event)
{
	RefreshValidation();
}

#undef LOCTEXT_NAMESPACE
