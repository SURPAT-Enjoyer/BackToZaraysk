// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Toolkits/AssetEditorToolkit.h"
#include "BackToZarayskEditor/Quest/BTZQuestEditorUtils.h"
#include "BackToZarayskEditor/Quest/BTZQuestValidator.h"

class IDetailsView;
class UBTZQuestDefinition;
class SBTZQuestValidationPanel;
class SBTZQuestReferencesPanel;

class FBTZQuestAssetEditor : public FAssetEditorToolkit, public FGCObject
{
public:
	void InitQuestAssetEditor(const EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& InitToolkitHost, UBTZQuestDefinition* InAsset);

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
	static const FName DetailsTabId;
	static const FName ValidationTabId;
	static const FName ReferencesTabId;

	TSharedRef<SDockTab> SpawnTab_Details(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnTab_Validation(const FSpawnTabArgs& Args);
	TSharedRef<SDockTab> SpawnTab_References(const FSpawnTabArgs& Args);

	void BindCommands();
	void CreateInternalWidgets();
	TSharedRef<SWidget> CreateToolbar();
	void RefreshValidation();
	void RegisterInSettings();
	void RefreshReferences();
	void OnFinishedChangingProperties(const FPropertyChangedEvent& Event);

	TObjectPtr<UBTZQuestDefinition> QuestAsset = nullptr;
	TSharedPtr<IDetailsView> DetailsView;
	TSharedPtr<SBTZQuestValidationPanel> ValidationPanel;
	TSharedPtr<SBTZQuestReferencesPanel> ReferencesPanel;

	FBTZQuestValidationResult CachedValidation;
	TArray<FBTZQuestReferenceHit> CachedReferences;
};
