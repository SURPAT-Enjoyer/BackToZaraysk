// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_EDITOR

#include "AmmoBaseDetailsCustomization.h"

#include "BackToZaraysk/GameData/Items/AmmoBase.h"
#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "ScopedTransaction.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBox.h"

#define LOCTEXT_NAMESPACE "AmmoBaseDetails"

namespace
{
	static bool GetBoolPropertyValue(const TSharedPtr<IPropertyHandle>& Handle, bool DefaultValue = false)
	{
		if (!Handle.IsValid())
		{
			return DefaultValue;
		}
		bool bValue = DefaultValue;
		if (Handle->GetValue(bValue) == FPropertyAccess::Success)
		{
			return bValue;
		}
		return DefaultValue;
	}

	static void AddAmmoRowWithLock(
		IDetailCategoryBuilder& Cat,
		IDetailLayoutBuilder& LayoutBuilder,
		TSharedPtr<IPropertyHandle> ValueProp,
		TSharedPtr<IPropertyHandle> LockProp)
	{
		if (!ValueProp.IsValid() || !LockProp.IsValid())
		{
			return;
		}

		// Hide lock prop from default details; we render it as a checkbox next to the value.
		LayoutBuilder.HideProperty(LockProp);

		Cat.AddCustomRow(ValueProp->GetPropertyDisplayName())
			.NameContent()
			[
				ValueProp->CreatePropertyNameWidget()
			]
			.ValueContent()
			.MinDesiredWidth(320.f)
			.MaxDesiredWidth(320.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.FillWidth(1.f)
				[
					SNew(SBox)
					.IsEnabled_Lambda([WeakLock = LockProp]()
					{
						return !GetBoolPropertyValue(WeakLock);
					})
					[
						ValueProp->CreatePropertyValueWidget()
					]
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(8.f, 0.f, 0.f, 0.f)
				[
					SNew(SCheckBox)
					.ToolTipText(LOCTEXT("AmmoFieldLockTooltip", "Lock this field in child Blueprints (read-only)."))
					.IsChecked_Lambda([WeakLock = LockProp]()
					{
						return GetBoolPropertyValue(WeakLock) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
					})
					.OnCheckStateChanged_Lambda([WeakLock = LockProp](ECheckBoxState NewState)
					{
						if (!WeakLock.IsValid())
						{
							return;
						}
						const bool bNew = (NewState == ECheckBoxState::Checked);
						const FScopedTransaction Transaction(LOCTEXT("ToggleAmmoFieldLock", "Toggle ammo field lock"));
						WeakLock->SetValue(bNew);
					})
				]
			];
	}
}

void FAmmoBaseDetailsCustomization::CustomizeDetails(IDetailLayoutBuilder& LayoutBuilder)
{
	TArray<TWeakObjectPtr<UObject>> Objects;
	LayoutBuilder.GetObjectsBeingCustomized(Objects);
	if (Objects.Num() == 0)
	{
		return;
	}

	AAmmoBase* Ammo = Cast<AAmmoBase>(Objects[0].Get());
	if (!Ammo)
	{
		return;
	}

	// Ammo fields live across multiple categories; we re-add them as rows with lock toggles.
	// Also hide the default properties, so the user sees only the locked versions.
	auto HideValueProp = [&](FName PropName)
	{
		LayoutBuilder.HideProperty(PropName, AAmmoBase::StaticClass());
	};

	// Hide all value properties we are going to re-render.
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, Caliber));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, MaxStack));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, CurrentStack));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, DamageHuman));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, DamageMonster));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, DamageArmor));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, Penetration));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, FragmentationChance));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, FragmentationAmount));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, Pieces));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, BleedingChance));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, FractureChance));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, ContusionChance));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, RicochetChance));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, JamChance));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, WearoutChance));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, WearoutFactor));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, AddRecoil));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, AddAccuracy));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, AddRapidity));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, MuzzleVelocity));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, AddHeat));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, BulletDiameterMm));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, BulletLengthMm));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, MagnusCoef));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, BallisticModel));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, BallisticCoefficient));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, RicochetMinAngleDeg));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, RicochetMaxAngleDeg));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, RicochetEnergyLoss));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, PenetrationMmRHA));
	HideValueProp(GET_MEMBER_NAME_CHECKED(AAmmoBase, PenetrationEnergyLossPerCm));

	IDetailCategoryBuilder& Compat = LayoutBuilder.EditCategory(TEXT("Ammo|Compatibility"));
	IDetailCategoryBuilder& Stack = LayoutBuilder.EditCategory(TEXT("Ammo|Stack"));
	IDetailCategoryBuilder& Damage = LayoutBuilder.EditCategory(TEXT("Ammo|Damage"));
	IDetailCategoryBuilder& Armor = LayoutBuilder.EditCategory(TEXT("Ammo|Armor"));
	IDetailCategoryBuilder& Crit = LayoutBuilder.EditCategory(TEXT("Ammo|Critical"));
	IDetailCategoryBuilder& Pellets = LayoutBuilder.EditCategory(TEXT("Ammo|Pellets"));
	IDetailCategoryBuilder& Effects = LayoutBuilder.EditCategory(TEXT("Ammo|Effects"));
	IDetailCategoryBuilder& Ballistics = LayoutBuilder.EditCategory(TEXT("Ammo|Ballistics"));
	IDetailCategoryBuilder& Weapon = LayoutBuilder.EditCategory(TEXT("Ammo|Weapon"));

	auto P = [&](FName Name) { return LayoutBuilder.GetProperty(Name, AAmmoBase::StaticClass()); };

	AddAmmoRowWithLock(Compat, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, Caliber)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_Caliber)));

	AddAmmoRowWithLock(Stack, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, MaxStack)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_MaxStack)));
	AddAmmoRowWithLock(Stack, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, CurrentStack)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_CurrentStack)));

	AddAmmoRowWithLock(Damage, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, DamageHuman)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_DamageHuman)));
	AddAmmoRowWithLock(Damage, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, DamageMonster)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_DamageMonster)));
	AddAmmoRowWithLock(Damage, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, DamageArmor)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_DamageArmor)));

	AddAmmoRowWithLock(Armor, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, Penetration)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_Penetration)));

	AddAmmoRowWithLock(Crit, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, FragmentationChance)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_FragmentationChance)));
	AddAmmoRowWithLock(Crit, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, FragmentationAmount)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_FragmentationAmount)));

	AddAmmoRowWithLock(Pellets, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, Pieces)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_Pieces)));

	AddAmmoRowWithLock(Effects, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, BleedingChance)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_BleedingChance)));
	AddAmmoRowWithLock(Effects, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, FractureChance)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_FractureChance)));
	AddAmmoRowWithLock(Effects, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, ContusionChance)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_ContusionChance)));

	AddAmmoRowWithLock(Ballistics, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, RicochetChance)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_RicochetChance)));
	AddAmmoRowWithLock(Ballistics, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, MuzzleVelocity)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_MuzzleVelocity)));
	AddAmmoRowWithLock(Ballistics, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, BulletDiameterMm)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_BulletDiameterMm)));
	AddAmmoRowWithLock(Ballistics, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, BulletLengthMm)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_BulletLengthMm)));
	AddAmmoRowWithLock(Ballistics, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, MagnusCoef)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_MagnusCoef)));
	AddAmmoRowWithLock(Ballistics, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, BallisticModel)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_BallisticModel)));
	AddAmmoRowWithLock(Ballistics, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, BallisticCoefficient)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_BallisticCoefficient)));
	AddAmmoRowWithLock(Ballistics, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, RicochetMinAngleDeg)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_RicochetMinAngleDeg)));
	AddAmmoRowWithLock(Ballistics, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, RicochetMaxAngleDeg)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_RicochetMaxAngleDeg)));
	AddAmmoRowWithLock(Ballistics, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, RicochetEnergyLoss)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_RicochetEnergyLoss)));
	AddAmmoRowWithLock(Ballistics, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, PenetrationMmRHA)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_PenetrationMmRHA)));
	AddAmmoRowWithLock(Ballistics, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, PenetrationEnergyLossPerCm)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_PenetrationEnergyLossPerCm)));

	AddAmmoRowWithLock(Weapon, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, JamChance)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_JamChance)));
	AddAmmoRowWithLock(Weapon, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, WearoutChance)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_WearoutChance)));
	AddAmmoRowWithLock(Weapon, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, WearoutFactor)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_WearoutFactor)));
	AddAmmoRowWithLock(Weapon, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, AddRecoil)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_AddRecoil)));
	AddAmmoRowWithLock(Weapon, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, AddAccuracy)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_AddAccuracy)));
	AddAmmoRowWithLock(Weapon, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, AddRapidity)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_AddRapidity)));
	AddAmmoRowWithLock(Weapon, LayoutBuilder, P(GET_MEMBER_NAME_CHECKED(AAmmoBase, AddHeat)), P(GET_MEMBER_NAME_CHECKED(AAmmoBase, bLock_AddHeat)));

	// Also hide lock properties category itself; locks are visible as checkboxes per field.
	LayoutBuilder.HideCategory(TEXT("Ammo|Locks"));
}

#undef LOCTEXT_NAMESPACE

#endif // WITH_EDITOR

