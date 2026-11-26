#include "InventoryItemTooltipWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

#include "InventoryItemData.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"

namespace
{
	static int32 HalfFontSize(const FSlateFontInfo& Base)
	{
		return FMath::Max(6, Base.Size / 2);
	}

	static FString FormatNumericPropertyValue(const FProperty* P, const void* Container)
	{
		if (!P || !Container)
		{
			return TEXT("null");
		}

		if (const FBoolProperty* BP = CastField<FBoolProperty>(P))
		{
			return BP->GetPropertyValue_InContainer(Container) ? TEXT("true") : TEXT("false");
		}
		if (const FNumericProperty* NP = CastField<FNumericProperty>(P))
		{
			if (NP->IsInteger())
			{
				const int64 V = NP->GetSignedIntPropertyValue(NP->ContainerPtrToValuePtr<void>(Container));
				return FString::Printf(TEXT("%lld"), (long long)V);
			}
			const double V = NP->GetFloatingPointPropertyValue(NP->ContainerPtrToValuePtr<void>(Container));
			return FString::Printf(TEXT("%.3f"), V);
		}
		return TEXT("-");
	}

	static bool IsNumericLikeProperty(const FProperty* P)
	{
		return P && (P->IsA<FBoolProperty>() || P->IsA<FNumericProperty>());
	}

	static void AddTooltipLine(UWidgetTree* WT, UVerticalBox* Rows, const FString& Line)
	{
		if (!WT || !Rows)
		{
			return;
		}
		UTextBlock* Row = WT->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Row->SetText(FText::FromString(Line));
		Row->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.95f, 0.96f, 1.f)));
		{
			FSlateFontInfo F = Row->GetFont();
			F.Size = HalfFontSize(F);
			Row->SetFont(F);
		}
		Row->SetAutoWrapText(true);
		Rows->AddChildToVerticalBox(Row);
	}

	static const UAmmoBaseItemData* TryLoadAmmoCDO(const FSoftClassPath& AmmoPath)
	{
		if (!AmmoPath.IsValid())
		{
			return nullptr;
		}
		UObject* Resolved = AmmoPath.ResolveObject();
		if (!Resolved)
		{
			Resolved = AmmoPath.TryLoad();
		}
		UClass* AmmoCls = Cast<UClass>(Resolved);
		if (!AmmoCls || !AmmoCls->IsChildOf(UAmmoBaseItemData::StaticClass()))
		{
			return nullptr;
		}
		return Cast<UAmmoBaseItemData>(AmmoCls->GetDefaultObject());
	}

	static FFirearmFinalStats ComputeFirearmFinalStatsLocal(const UFirearmBaseItemData* Firearm)
	{
		FFirearmFinalStats Out;
		if (!Firearm)
		{
			return Out;
		}

		const UAmmoBaseItemData* AmmoCDO = TryLoadAmmoCDO(Firearm->LoadedAmmoItemDataClassPath);

		float Ammo_AddRecoil = Firearm->LoadedAmmo_AddRecoil;
		float Ammo_AddAccuracy = Firearm->LoadedAmmo_AddAccuracy;
		float Ammo_AddRapidity = Firearm->LoadedAmmo_AddRapidity;
		float Ammo_MuzzleVelocity = Firearm->LoadedAmmo_MuzzleVelocity;
		float Ammo_AddHeat = Firearm->LoadedAmmo_AddHeat;
		float Ammo_WearoutFactor = Firearm->LoadedAmmo_WearoutFactor;
		float Ammo_WearoutChance = Firearm->LoadedAmmo_WearoutChance;
		float Ammo_JamChance = Firearm->LoadedAmmo_JamChance;
		const bool bNoRepAmmoMods =
			FMath::IsNearlyZero(Ammo_AddRecoil) &&
			FMath::IsNearlyZero(Ammo_AddAccuracy) &&
			FMath::IsNearlyZero(Ammo_AddRapidity) &&
			FMath::IsNearlyZero(Ammo_MuzzleVelocity) &&
			FMath::IsNearlyZero(Ammo_AddHeat) &&
			FMath::IsNearlyZero(Ammo_WearoutFactor) &&
			FMath::IsNearlyZero(Ammo_WearoutChance) &&
			FMath::IsNearlyZero(Ammo_JamChance);
		if (bNoRepAmmoMods && AmmoCDO)
		{
			Ammo_AddRecoil = AmmoCDO->AddRecoil;
			Ammo_AddAccuracy = AmmoCDO->AddAccuracy;
			Ammo_AddRapidity = AmmoCDO->AddRapidity;
			Ammo_MuzzleVelocity = AmmoCDO->MuzzleVelocity;
			Ammo_AddHeat = AmmoCDO->AddHeat;
			Ammo_WearoutFactor = AmmoCDO->WearoutFactor;
			Ammo_WearoutChance = AmmoCDO->WearoutChance;
			Ammo_JamChance = AmmoCDO->JamChance;
		}

		float Mod_AddRecoilVertical = 0.f;
		float Mod_AddRecoilHorizontal = 0.f;
		float Mod_AddAccuracyMoa = 0.f;
		float Mod_AddErgonomics = 0.f;
		float Mod_AddRapidity = 0.f;
		int32 Mod_AddMuzzleVelocity = 0;
		int32 Mod_AddMaxRange = 0;
		int32 Mod_AddSightingRange = 0;
		int32 Mod_AddEffectiveRange = 0;
		float Mod_AddHeat = 0.f;
		float Mod_AddJamChance = 0.f;
		float Mod_AddWearoutFactor = 0.f;
		float Mod_AddWearoutChance = 0.f;

		for (const FInstalledWeaponMod& Iw : Firearm->InstalledWeaponMods)
		{
			const UWpnModBaseItemData* Base = Cast<UWpnModBaseItemData>(Iw.ModItemData);
			if (!Base && Iw.ModItemData)
			{
				// Client stubs / early replication can leave ModItemData as a base class instance.
				// Fall back to CDO values of the assigned class so "final" still reflects the mod.
				Base = Cast<UWpnModBaseItemData>(Iw.ModItemData->GetClass()->GetDefaultObject());
			}
			if (!Base)
			{
				continue;
			}
			Mod_AddMaxRange += Base->AddMaxRange;
			Mod_AddSightingRange += Base->AddSightingRange;
			Mod_AddEffectiveRange += Base->AddEffectiveRange;
			Mod_AddHeat += Base->AddHeat;
			Mod_AddJamChance += Base->AddJamChance;
			Mod_AddWearoutFactor += Base->AddWearoutFactor;
			Mod_AddWearoutChance += Base->AddWearoutChance;

			if (const UWpnModMuzzleDeviceBaseItemData* Muzzle = Cast<UWpnModMuzzleDeviceBaseItemData>(Base))
			{
				Mod_AddRecoilVertical += Muzzle->AddRecoilVertical;
				Mod_AddRecoilHorizontal += Muzzle->AddRecoilHorizontal;
				Mod_AddAccuracyMoa += Muzzle->AddAccuracyMoa;
				Mod_AddErgonomics += Muzzle->AddErgonomics;
				Mod_AddRapidity += Muzzle->AddRapidity;
				Mod_AddMuzzleVelocity += Muzzle->AddMuzzleVelocity;
			}
			if (const UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(Base))
			{
				Mod_AddErgonomics += Mag->AddErgonomics;
			}
		}

		Out.VerticalRecoil = Firearm->VerticalRecoil + Ammo_AddRecoil + Mod_AddRecoilVertical;
		Out.HorizontalRecoil = Firearm->HorizontalRecoil + Ammo_AddRecoil + Mod_AddRecoilHorizontal;
		Out.AccuracyMoa = Firearm->AccuracyMoa + Ammo_AddAccuracy + Mod_AddAccuracyMoa;

		const int32 BaseVel = FMath::Max(0, Firearm->MuzzleVelocityMps);
		int32 Vel = BaseVel;
		if (Ammo_MuzzleVelocity > 0.f)
		{
			if (BaseVel > 0)
			{
				const float Scaled = (float)BaseVel * (Ammo_MuzzleVelocity / (float)BaseVel);
				Vel = FMath::Max(0, FMath::RoundToInt(Scaled));
			}
			else
			{
				Vel = FMath::Max(0, FMath::RoundToInt(Ammo_MuzzleVelocity));
			}
		}
		Vel = FMath::Max(0, Vel + Mod_AddMuzzleVelocity);
		Out.MuzzleVelocityMps = Vel;

		Out.Ergonomics = Firearm->Ergonomics + Mod_AddErgonomics;
		Out.Rapidity = Firearm->Rapidity + Ammo_AddRapidity + Mod_AddRapidity;
		Out.SightingRangeM = FMath::Max(0, Firearm->SightingRangeM + Mod_AddSightingRange);
		Out.EffectiveRangeM = FMath::Max(0, Firearm->EffectiveRangeM + Mod_AddEffectiveRange);
		Out.MaxRangeM = FMath::Max(0, Firearm->MaxRangeM + Mod_AddMaxRange);

		Out.HeatFactor = FMath::Max(0.f, Firearm->HeatFactor + Ammo_AddHeat + Mod_AddHeat);
		Out.WearoutFactor = FMath::Max(0.f, Firearm->WearoutFactor + Ammo_WearoutFactor + Mod_AddWearoutFactor);
		Out.WearoutChance = FMath::Clamp(Firearm->WearoutChance + Ammo_WearoutChance + Mod_AddWearoutChance, 0.f, 1.f);
		Out.JamChance = FMath::Clamp(Firearm->JamRate + Ammo_JamChance + Mod_AddJamChance, 0.f, 1.f);

		return Out;
	}

	static FText ResolveDisplayName(const UInventoryItemData* Item, const APickupBase* SourcePickup)
	{
		if (Item && !Item->DisplayName.IsEmpty())
		{
			return Item->DisplayName;
		}
		if (SourcePickup && !SourcePickup->PickupDisplayName.IsEmpty())
		{
			return SourcePickup->PickupDisplayName;
		}
		if (Item)
		{
			return FText::FromString(Item->GetClass()->GetName());
		}
		return FText::GetEmpty();
	}

	static FText ResolveDescription(const UInventoryItemData* Item, const APickupBase* SourcePickup)
	{
		if (Item && !Item->ItemDescription.IsEmpty())
		{
			return Item->ItemDescription;
		}
		if (SourcePickup && !SourcePickup->PickupDescription.IsEmpty())
		{
			return SourcePickup->PickupDescription;
		}
		return FText::GetEmpty();
	}
}

void UInventoryItemTooltipWidget::NativeConstruct()
{
	Super::NativeConstruct();
	EnsureBuilt();
}

void UInventoryItemTooltipWidget::EnsureBuilt()
{
	if (!WidgetTree)
	{
		return;
	}
	if (RootBorder && RowsBox)
	{
		return;
	}

	RootBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	RootBorder->SetPadding(FMargin(8.f, 6.f));
	// Gray semi-transparent panel
	RootBorder->SetBrushColor(FLinearColor(0.38f, 0.38f, 0.42f, 0.78f));
	RootBorder->SetVisibility(ESlateVisibility::HitTestInvisible);

	UVerticalBox* RootVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	RootBorder->SetContent(RootVBox);

	TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	{
		FSlateFontInfo F = TitleText->GetFont();
		F.Size = HalfFontSize(F);
		TitleText->SetFont(F);
	}
	TitleText->SetText(FText::GetEmpty());
	TitleText->SetVisibility(ESlateVisibility::Collapsed);
	RootVBox->AddChildToVerticalBox(TitleText);

	RowsBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	RootVBox->AddChildToVerticalBox(RowsBox);

	WidgetTree->RootWidget = RootBorder;
}

void UInventoryItemTooltipWidget::SetItemData(UInventoryItemData* InItemData, const APickupBase* SourcePickup)
{
	EnsureBuilt();
	ItemData = InItemData;

	if (!RowsBox)
	{
		return;
	}
	RowsBox->ClearChildren();

	if (!ItemData)
	{
		if (TitleText)
		{
			TitleText->SetVisibility(ESlateVisibility::Collapsed);
		}
		return;
	}

	const FText ResolvedName = ResolveDisplayName(ItemData, SourcePickup);
	const FText ResolvedDescription = ResolveDescription(ItemData, SourcePickup);

	if (TitleText)
	{
		const FString Title = !ResolvedName.IsEmpty()
			? ResolvedName.ToString()
			: ItemData->GetClass()->GetName();
		TitleText->SetText(FText::FromString(Title));
		TitleText->SetVisibility(ESlateVisibility::Visible);
	}

	if (!ResolvedDescription.IsEmpty())
	{
		AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("Описание: %s"), *ResolvedDescription.ToString()));
		AddTooltipLine(WidgetTree, RowsBox, TEXT(""));
	}

	// Base item properties: list numeric UPROPERTY fields for all items.
	UClass* Cls = ItemData->GetClass();
	for (TFieldIterator<FProperty> It(Cls, EFieldIteratorFlags::IncludeSuper); It; ++It)
	{
		const FProperty* P = *It;
		if (!IsNumericLikeProperty(P))
		{
			continue;
		}
		if (!P->HasAnyPropertyFlags(CPF_Edit | CPF_BlueprintVisible | CPF_BlueprintReadOnly))
		{
			continue;
		}

		const FString Display = P->GetAuthoredName();
		const FString Val = FormatNumericPropertyValue(P, ItemData);
		const FString Line = FString::Printf(TEXT("%s: %s"), *Display, *Val);

		UTextBlock* Row = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Row->SetText(FText::FromString(Line));
		Row->SetColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.92f, 0.93f, 1.f)));
		{
			FSlateFontInfo F = Row->GetFont();
			F.Size = HalfFontSize(F);
			Row->SetFont(F);
		}
		Row->SetAutoWrapText(true);
		RowsBox->AddChildToVerticalBox(Row);
	}

	// Firearm: append aggregated FinalStats (weapon+ammo+mods).
	if (const UFirearmBaseItemData* Fire = Cast<UFirearmBaseItemData>(InItemData))
	{
		const FFirearmFinalStats S = ComputeFirearmFinalStatsLocal(Fire);
		AddTooltipLine(WidgetTree, RowsBox, TEXT(""));
		AddTooltipLine(WidgetTree, RowsBox, TEXT("— Final (weapon+ammo+mods) —"));
		AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("Vertical recoil: %.3f"), S.VerticalRecoil));
		AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("Horizontal recoil: %.3f"), S.HorizontalRecoil));
		AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("Accuracy (MOA): %.3f"), S.AccuracyMoa));
		AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("Muzzle V (m/s): %d"), S.MuzzleVelocityMps));
		AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("Ergonomics: %.3f"), S.Ergonomics));
		AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("Rapidity: %.3f"), S.Rapidity));
		AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("Sighting range (m): %d"), S.SightingRangeM));
		AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("Effective range (m): %d"), S.EffectiveRangeM));
		AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("Max range (m): %d"), S.MaxRangeM));
		AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("Heat factor: %.3f"), S.HeatFactor));
		AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("Wear (factor): %.3f"), S.WearoutFactor));
		AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("Wear (chance): %.3f"), S.WearoutChance));
		AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("Jam chance: %.3f"), S.JamChance));

		// Debug-friendly breakdown: show ammo contribution (if any).
		{
			AddTooltipLine(WidgetTree, RowsBox, TEXT(""));
			AddTooltipLine(WidgetTree, RowsBox, TEXT("— Ammo (debug) —"));

			const FString AmmoPathStr = Fire->LoadedAmmoItemDataClassPath.IsValid()
				? Fire->LoadedAmmoItemDataClassPath.ToString()
				: TEXT("<none>");
			AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("LoadedAmmoItemDataClassPath: %s"), *AmmoPathStr));

			const UAmmoBaseItemData* AmmoCDO = TryLoadAmmoCDO(Fire->LoadedAmmoItemDataClassPath);
			if (!AmmoCDO)
			{
				AddTooltipLine(WidgetTree, RowsBox, TEXT("AmmoCDO: <null> (not resolved/loaded)"));
			}
			else
			{
				AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("AmmoCDO: %s"), *AmmoCDO->GetClass()->GetName()));
				AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  CDO +Recoil: %.3f"), AmmoCDO->AddRecoil));
				AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  CDO +Accuracy: %.3f"), AmmoCDO->AddAccuracy));
				AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  CDO +Rapidity: %.3f"), AmmoCDO->AddRapidity));
				AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  CDO MuzzleVelocity: %.3f"), AmmoCDO->MuzzleVelocity));
				AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  CDO +Heat: %.3f"), AmmoCDO->AddHeat));
				AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  CDO WearoutFactor: %.3f"), AmmoCDO->WearoutFactor));
				AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  CDO WearoutChance: %.3f"), AmmoCDO->WearoutChance));
				AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  CDO JamChance: %.3f"), AmmoCDO->JamChance));
			}

			AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  Rep +Recoil: %.3f"), Fire->LoadedAmmo_AddRecoil));
			AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  Rep +Accuracy: %.3f"), Fire->LoadedAmmo_AddAccuracy));
			AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  Rep +Rapidity: %.3f"), Fire->LoadedAmmo_AddRapidity));
			AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  Rep MuzzleVelocity: %.3f"), Fire->LoadedAmmo_MuzzleVelocity));
			AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  Rep +Heat: %.3f"), Fire->LoadedAmmo_AddHeat));
			AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  Rep WearoutFactor: %.3f"), Fire->LoadedAmmo_WearoutFactor));
			AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  Rep WearoutChance: %.3f"), Fire->LoadedAmmo_WearoutChance));
			AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  Rep JamChance: %.3f"), Fire->LoadedAmmo_JamChance));
		}

		// Debug-friendly breakdown: show what installed weapon mods contribute.
		if (Fire->InstalledWeaponMods.Num() > 0)
		{
			AddTooltipLine(WidgetTree, RowsBox, TEXT(""));
			AddTooltipLine(WidgetTree, RowsBox, TEXT("— Installed weapon mods (debug) —"));
			for (const FInstalledWeaponMod& Iw : Fire->InstalledWeaponMods)
			{
				const UInventoryItemData* Raw = Iw.ModItemData;
				const UWpnModBaseItemData* Base = Cast<UWpnModBaseItemData>(Raw);
				const bool bUsedCDO = (!Base && Raw != nullptr);
				if (!Base && Raw)
				{
					Base = Cast<UWpnModBaseItemData>(Raw->GetClass()->GetDefaultObject());
				}

				const FString SocketStr = Iw.SocketName.IsNone() ? TEXT("<none>") : Iw.SocketName.ToString();
				const FString ClassStr = Raw ? Raw->GetClass()->GetName() : TEXT("<null>");
				if (!Base)
				{
					AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("[%s] %s (no WpnModBaseItemData)"), *SocketStr, *ClassStr));
					continue;
				}

				AddTooltipLine(
					WidgetTree,
					RowsBox,
					FString::Printf(
						TEXT("[%s] %s%s | +MaxR=%d +SightR=%d +EffR=%d +Heat=%.3f +Jam=%.3f +WearF=%.3f +WearC=%.3f"),
						*SocketStr,
						*ClassStr,
						bUsedCDO ? TEXT(" [CDO]") : TEXT(""),
						Base->AddMaxRange,
						Base->AddSightingRange,
						Base->AddEffectiveRange,
						Base->AddHeat,
						Base->AddJamChance,
						Base->AddWearoutFactor,
						Base->AddWearoutChance));

				if (const UWpnModMuzzleDeviceBaseItemData* M = Cast<UWpnModMuzzleDeviceBaseItemData>(Base))
				{
					AddTooltipLine(
						WidgetTree,
						RowsBox,
						FString::Printf(
							TEXT("  muzzle: +AccMoa=%.3f +Ergo=%.3f +RecV=%.3f +RecH=%.3f +Rpd=%.3f +Vel=%d Supp=%.3f"),
							M->AddAccuracyMoa,
							M->AddErgonomics,
							M->AddRecoilVertical,
							M->AddRecoilHorizontal,
							M->AddRapidity,
							M->AddMuzzleVelocity,
							M->Suppression));
				}
				if (const UWpnModMagBaseItemData* Mag = Cast<UWpnModMagBaseItemData>(Base))
				{
					AddTooltipLine(WidgetTree, RowsBox, FString::Printf(TEXT("  mag: +Ergo=%.3f Cap=%d Curr=%d"), Mag->AddErgonomics, Mag->AmmoCapacity, Mag->CurrentCapacity));
				}
			}
		}
	}
}

