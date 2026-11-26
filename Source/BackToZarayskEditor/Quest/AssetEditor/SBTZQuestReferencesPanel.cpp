// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Quest/AssetEditor/SBTZQuestReferencesPanel.h"

#include "ContentBrowserModule.h"
#include "IContentBrowserSingleton.h"
#include "Modules/ModuleManager.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SBTZQuestReferencesPanel"

void SBTZQuestReferencesPanel::Construct(const FArguments& InArgs)
{
	OnRefreshRequested = InArgs._OnRefreshRequested;

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text_Lambda([this]()
				{
					return FText::Format(
						LOCTEXT("Summary", "{0} dialogue references"),
						FText::AsNumber(CachedHits.Num()));
				})
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton)
				.Text(LOCTEXT("Refresh", "Scan"))
				.OnClicked_Lambda([this]()
				{
					OnRefreshRequested.ExecuteIfBound();
					return FReply::Handled();
				})
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.f).Padding(4.f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				SAssignNew(ListBox, SVerticalBox)
			]
		]
	];
}

void SBTZQuestReferencesPanel::SetReferences(const TArray<FBTZQuestReferenceHit>& InHits)
{
	CachedHits = InHits;
	RebuildList();
}

void SBTZQuestReferencesPanel::RebuildList()
{
	if (!ListBox.IsValid())
	{
		return;
	}

	ListBox->ClearChildren();
	if (CachedHits.Num() == 0)
	{
		ListBox->AddSlot().AutoHeight()
		[
			SNew(STextBlock).Text(LOCTEXT("Empty", "No dialogue assets reference this QuestId."))
		];
		return;
	}

	for (const FBTZQuestReferenceHit& Hit : CachedHits)
	{
		const FString Label = Hit.AssetPath.GetAssetName() + TEXT(" — ") + Hit.Context;
		ListBox->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SButton)
			.Text(FText::FromString(Label))
			.OnClicked_Lambda([Hit]()
			{
				TArray<FAssetData> AssetsToSync;
				AssetsToSync.Add(FAssetData(Hit.AssetPath.TryLoad()));
				if (AssetsToSync[0].IsValid())
				{
					FContentBrowserModule& ContentBrowserModule =
						FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser");
					ContentBrowserModule.Get().SyncBrowserToAssets(AssetsToSync);
				}
				return FReply::Handled();
			})
		];
	}
}

#undef LOCTEXT_NAMESPACE
