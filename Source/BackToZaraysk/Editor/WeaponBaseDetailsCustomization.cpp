// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_EDITOR

#include "WeaponBaseDetailsCustomization.h"
#include "BackToZaraysk/GameData/Items/EquipmentBase.h"
#include "BackToZaraysk/GameData/Items/WeaponBase.h"
#include "BackToZaraysk/Editor/ArmorModGridEditorWindow.h"
#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "ScopedTransaction.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "WeaponBaseDetails"

namespace
{
	static void CollectWeaponMeshSocketNames(const AWeaponBase* Weapon, TArray<FName>& OutSortedUnique)
	{
		OutSortedUnique.Reset();
		if (!Weapon)
		{
			return;
		}
		if (Weapon->SkeletalMesh && Weapon->SkeletalMesh->GetSkeletalMeshAsset())
		{
			if (USkeletalMesh* Sk = Weapon->SkeletalMesh->GetSkeletalMeshAsset())
			{
				for (USkeletalMeshSocket* Soc : Sk->GetActiveSocketList())
				{
					if (Soc)
					{
						OutSortedUnique.AddUnique(Soc->SocketName);
					}
				}
			}
		}
		else if (Weapon->Mesh && Weapon->Mesh->GetStaticMesh())
		{
			if (UStaticMesh* St = Weapon->Mesh->GetStaticMesh())
			{
				for (UStaticMeshSocket* Soc : St->Sockets)
				{
					if (Soc)
					{
						OutSortedUnique.AddUnique(Soc->SocketName);
					}
				}
			}
		}
		OutSortedUnique.Sort([](const FName& A, const FName& B) { return A.ToString() < B.ToString(); });
	}
}

void FWeaponBaseDetailsCustomization::CustomizeDetails(IDetailLayoutBuilder& LayoutBuilder)
{
	TArray<TWeakObjectPtr<UObject>> Objects;
	LayoutBuilder.GetObjectsBeingCustomized(Objects);
	if (Objects.Num() == 0)
	{
		return;
	}

	AWeaponBase* Weapon = Cast<AWeaponBase>(Objects[0].Get());
	if (!Weapon)
	{
		return;
	}

	EquipmentPtr = Weapon;

	LayoutBuilder.HideProperty(GET_MEMBER_NAME_CHECKED(AWeaponBase, ModSocketsHiddenFromModWindow), AWeaponBase::StaticClass());

	IDetailCategoryBuilder& ModSocketsCat = LayoutBuilder.EditCategory(
		TEXT("Weapon|Mod Sockets"),
		LOCTEXT("ModSocketsCategoryTitle", "Mod Sockets"),
		ECategoryPriority::Default);

	TArray<FName> SocketNames;
	CollectWeaponMeshSocketNames(Weapon, SocketNames);

	if (SocketNames.Num() == 0)
	{
		ModSocketsCat.AddCustomRow(LOCTEXT("ModSocketsNoSocketsRow", "Sockets"))
			.WholeRowContent()
			[
				SNew(STextBlock)
				.WrapTextAt(400.f)
				.Text(LOCTEXT(
					"ModSocketsNoSocketsHint",
					"No sockets on the pickup mesh. Assign Skeletal Mesh or Static Mesh with sockets on the weapon."))
			];
	}
	else
	{
		for (const FName SocketName : SocketNames)
		{
			ModSocketsCat.AddCustomRow(FText::FromName(SocketName))
				.NameContent()
				[
					SNew(STextBlock)
					.Text(FText::FromName(SocketName))
				]
				.ValueContent()
				[
					SNew(SCheckBox)
					.IsChecked_Lambda([WeakWeapon = TWeakObjectPtr<const AWeaponBase>(Weapon), SocketName]()
					{
						const AWeaponBase* W = WeakWeapon.Get();
						if (!W)
						{
							return ECheckBoxState::Undetermined;
						}
						return W->ModSocketsHiddenFromModWindow.Contains(SocketName) ? ECheckBoxState::Unchecked
																					 : ECheckBoxState::Checked;
					})
					.OnCheckStateChanged_Lambda([WeakWeapon = TWeakObjectPtr<AWeaponBase>(Weapon), SocketName](ECheckBoxState NewState)
					{
						AWeaponBase* W = WeakWeapon.Get();
						if (!W)
						{
							return;
						}
						const FScopedTransaction Transaction(LOCTEXT("ToggleWeaponModSocket", "Toggle weapon mod socket"));
						W->Modify();
						if (NewState == ECheckBoxState::Checked)
						{
							W->ModSocketsHiddenFromModWindow.Remove(SocketName);
						}
						else
						{
							W->ModSocketsHiddenFromModWindow.AddUnique(SocketName);
						}
						W->PostEditChange();
					})
				];
		}
	}

	if (Weapon->bIsModdable)
	{
		IDetailCategoryBuilder& ModCategory = LayoutBuilder.EditCategory("Armor|Mods");
		ModCategory.AddCustomRow(LOCTEXT("ModGridsFilter", "Edit Mod Grids"))
			.NameContent()
			[
				SNew(STextBlock).Text(LOCTEXT("EditModGrids", "Mod Grid Editor"))
			]
			.ValueContent()
			[
				SNew(SButton)
				.Text(LOCTEXT("EditModGridsButton", "Edit Mod Grids..."))
				.OnClicked(this, &FWeaponBaseDetailsCustomization::OnEditModGridsClicked)
			];
	}
}

FReply FWeaponBaseDetailsCustomization::OnEditModGridsClicked()
{
	if (AEquipmentBase* Eq = EquipmentPtr.Get())
	{
		FArmorModGridEditorWindow::OpenWindow(Eq);
	}
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE

#endif // WITH_EDITOR
