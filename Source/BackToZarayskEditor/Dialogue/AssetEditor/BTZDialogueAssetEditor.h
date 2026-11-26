// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Toolkits/AssetEditorToolkit.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphLocalization.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphContent.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphCompileDiff.h"
#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphNavigation.h"

class SGraphEditor;
class IDetailsView;
class UBTZDialogueAsset;
class UBTZDialogueGraph;
struct FEdGraphEditAction;
struct FBTZDialogueGraphValidationIssue;
struct FBTZDialogueLocalizationKeyEntry;
class SBTZDialogueValidationPanel;
class SBTZDialogueLocalizationPanel;
class SBTZDialogueCompileDiffPanel;
class SBTZDialoguePreviewPanel;
class SEditableTextBox;

class FBTZDialogueAssetEditor : public FAssetEditorToolkit, public FGCObject
{
public:
	virtual ~FBTZDialogueAssetEditor() override;

	void InitDialogueAssetEditor(const EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InitToolkitHost, UBTZDialogueAsset* InAsset);

	// FAssetEditorToolkit
	virtual FName GetToolkitFName() const override;
	virtual FText GetBaseToolkitName() const override;
	virtual FString GetWorldCentricTabPrefix() const override;
	virtual FLinearColor GetWorldCentricTabColorScale() const override;
	virtual void RegisterTabSpawners(const TSharedRef<FTabManager>& TabManager) override;
	virtual void UnregisterTabSpawners(const TSharedRef<FTabManager>& TabManager) override;
	virtual bool CanSaveAsset() const override;

	// FGCObject
	virtual void AddReferencedObjects(FReferenceCollector& Collector) override;
	virtual FString GetReferencerName() const override;

private:
	static const FName GraphTabId;
	static const FName DetailsTabId;
	static const FName ValidationTabId;
	static const FName LocalizationTabId;
	static const FName CompileDiffTabId;
	static const FName PreviewTabId;

	TSharedRef<SDockTab> SpawnTab_Graph(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnTab_Details(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnTab_Validation(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnTab_Localization(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnTab_CompileDiff(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnTab_Preview(const FSpawnTabArgs& Args);

	void BindCommands();
	void CreateInternalWidgets();
	TSharedRef<SWidget> CreateGraphToolbar();
	void OnSelectedNodesChanged(const TSet<UObject*>& NewSelection);
	void OnNodeDoubleClicked(UEdGraphNode* Node);
	void OnGraphChanged(const FEdGraphEditAction& Action);
	void CompileGraph();
	void RebuildFromFlat();
	void AutoLayoutGraph();
	void RefreshValidation(bool bFullValidation = false);
	void RefreshLocalization();
	void ScheduleGraphRefreshPanels();
	void FocusGraphNode(UEdGraphNode* Node);
	void FocusValidationIssue(const FBTZDialogueGraphValidationIssue& Issue);
	void FocusLocalizationEntry(const FBTZDialogueLocalizationKeyEntry& Entry);
	void CopyMissingLocalizationKeys();
	void AddMissingLocalizationStubs();
	void AddMissingVoStubs();
	void AddMissingGestureStubs();
	void OpenNarrativeContentAsset(EBTZNarrativeContentAssetKind AssetKind);
	void ExecuteGraphSearch();
	void FocusCurrentSearchMatch();
	void FindNextGraphMatch();
	void FindPreviousGraphMatch();
	void FocusGraphSearchBox();
	void ApplyPathHighlightToNode(UEdGraphNode* Node);
	void StartDialoguePreview();
	void StartDialoguePreviewFromSelection();
	void AdvanceDialoguePreview();
	void FocusPreviewNode(FName NodeId);
	void AssignMissingLocalizationKeys();
	void MarkGraphDirty();
	FGraphPanelSelectionSet GetSelectedNodes() const;
	void RefreshDetailsView();
	void DeleteSelectedNodes();
	bool CanDeleteSelectedNodes() const;

	UBTZDialogueAsset* DialogueAsset = nullptr;
	TObjectPtr<UBTZDialogueGraph> DialogueGraph = nullptr;

	TSharedPtr<SGraphEditor> GraphEditor;
	TSharedPtr<IDetailsView> DetailsView;
	TSharedPtr<SBTZDialogueValidationPanel> ValidationPanel;
	TSharedPtr<SBTZDialogueLocalizationPanel> LocalizationPanel;
	TSharedPtr<SBTZDialogueCompileDiffPanel> CompileDiffPanel;
	TSharedPtr<SBTZDialoguePreviewPanel> PreviewPanel;
	FDelegateHandle GraphChangedHandle;

	FBTZDialogueLocalizationReport CachedLocalizationReport;
	FBTZDialogueContentReport CachedContentReport;
	FBTZDialogueCompileDiffResult CachedCompileDiff;

	TSharedPtr<SEditableTextBox> GraphSearchBox;
	FString GraphSearchQuery;
	TArray<FBTZDialogueGraphSearchMatch> GraphSearchMatches;
	int32 CurrentGraphSearchIndex = INDEX_NONE;

	bool bIsHandlingGraphRefresh = false;
	bool bGraphRefreshPanelsScheduled = false;
};
