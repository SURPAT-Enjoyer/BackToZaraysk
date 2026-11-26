// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZaraysk.h"
#include "BTZInteractLog.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogBTZInteract);
#include "BackToZaraysk/GameData/Items/ArmorBase.h"
#include "BackToZaraysk/GameData/Items/HelmetBase.h"
#include "BackToZaraysk/GameData/Items/VestBase.h"
#include "BackToZaraysk/GameData/Items/BackpackBase.h"
#include "BackToZaraysk/GameData/Items/BeltBase.h"
#include "BackToZaraysk/GameData/Items/WeaponBase.h"
#include "BackToZaraysk/GameData/Items/FirearmBase.h"
#include "BackToZaraysk/GameData/Items/PistolBase.h"
#include "BackToZaraysk/GameData/Items/BladedBase.h"
#include "BackToZaraysk/GameData/Items/ThrowableBase.h"
#include "BackToZaraysk/GameData/Items/MagicBase.h"
#include "BackToZaraysk/GameData/Items/EquipModBase.h"
#include "BackToZaraysk/GameData/Items/AmmoBase.h"
#if WITH_EDITOR
#include "Editor/ArmorBaseDetailsCustomization.h"
#include "Editor/WeaponBaseDetailsCustomization.h"
#include "Editor/EquipModBaseDetailsCustomization.h"
#include "Editor/AmmoBaseDetailsCustomization.h"
#include "PropertyEditorModule.h"
#include "IDetailsView.h"
#endif

void FBackToZarayskModule::StartupModule()
{
#if WITH_EDITOR
	FPropertyEditorModule& PropModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	PropModule.RegisterCustomClassLayout(AArmorBase::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FArmorBaseDetailsCustomization::MakeInstance));
	PropModule.RegisterCustomClassLayout(AHelmetBase::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FArmorBaseDetailsCustomization::MakeInstance));
	PropModule.RegisterCustomClassLayout(AVestBase::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FArmorBaseDetailsCustomization::MakeInstance));
	PropModule.RegisterCustomClassLayout(ABackpackBase::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FArmorBaseDetailsCustomization::MakeInstance));
	PropModule.RegisterCustomClassLayout(ABeltBase::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FArmorBaseDetailsCustomization::MakeInstance));
	PropModule.RegisterCustomClassLayout(AWeaponBase::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FWeaponBaseDetailsCustomization::MakeInstance));
	PropModule.RegisterCustomClassLayout(AFirearmBase::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FWeaponBaseDetailsCustomization::MakeInstance));
	PropModule.RegisterCustomClassLayout(APistolBase::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FWeaponBaseDetailsCustomization::MakeInstance));
	PropModule.RegisterCustomClassLayout(ABladedBase::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FWeaponBaseDetailsCustomization::MakeInstance));
	PropModule.RegisterCustomClassLayout(AThrowableBase::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FWeaponBaseDetailsCustomization::MakeInstance));
	PropModule.RegisterCustomClassLayout(AMagicBase::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FWeaponBaseDetailsCustomization::MakeInstance));
	PropModule.RegisterCustomClassLayout(AEquipModBase::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FEquipModBaseDetailsCustomization::MakeInstance));
	PropModule.RegisterCustomClassLayout(AAmmoBase::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FAmmoBaseDetailsCustomization::MakeInstance));
#endif
}

void FBackToZarayskModule::ShutdownModule()
{
#if WITH_EDITOR
	if (FPropertyEditorModule* PropModule = FModuleManager::GetModulePtr<FPropertyEditorModule>("PropertyEditor"))
	{
		PropModule->UnregisterCustomClassLayout(AArmorBase::StaticClass()->GetFName());
		PropModule->UnregisterCustomClassLayout(AHelmetBase::StaticClass()->GetFName());
		PropModule->UnregisterCustomClassLayout(AVestBase::StaticClass()->GetFName());
		PropModule->UnregisterCustomClassLayout(ABackpackBase::StaticClass()->GetFName());
		PropModule->UnregisterCustomClassLayout(ABeltBase::StaticClass()->GetFName());
		PropModule->UnregisterCustomClassLayout(AWeaponBase::StaticClass()->GetFName());
		PropModule->UnregisterCustomClassLayout(AFirearmBase::StaticClass()->GetFName());
		PropModule->UnregisterCustomClassLayout(APistolBase::StaticClass()->GetFName());
		PropModule->UnregisterCustomClassLayout(ABladedBase::StaticClass()->GetFName());
		PropModule->UnregisterCustomClassLayout(AThrowableBase::StaticClass()->GetFName());
		PropModule->UnregisterCustomClassLayout(AMagicBase::StaticClass()->GetFName());
		PropModule->UnregisterCustomClassLayout(AEquipModBase::StaticClass()->GetFName());
		PropModule->UnregisterCustomClassLayout(AAmmoBase::StaticClass()->GetFName());
	}
#endif
}

IMPLEMENT_PRIMARY_GAME_MODULE(FBackToZarayskModule, BackToZaraysk, "BackToZaraysk");
