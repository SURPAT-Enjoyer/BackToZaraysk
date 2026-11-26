#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BTZWeaponAudioLibrary.generated.h"

class AFirearmBase;
class APlayerCharacter;
class UFirearmBaseItemData;
class USoundAttenuation;

UCLASS()
class BACKTOZARAYSK_API UBTZWeaponAudioLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static bool TryGetMuzzleWorldTransform(
		const APlayerCharacter* Character,
		EEquipmentSlotType WeaponSlot,
		FTransform& OutWorldTransform);

	static float ComputeFirearmSuppressionFactor(const UFirearmBaseItemData* Firearm);

	static const AFirearmBase* ResolveFirearmDefaults(const UFirearmBaseItemData* Firearm);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Audio|Weapon")
	static void PlayFirearmShot(
		APlayerCharacter* Character,
		EEquipmentSlotType WeaponSlot,
		const UFirearmBaseItemData* Firearm);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Audio|Weapon")
	static void PlayFirearmDryFire(
		APlayerCharacter* Character,
		EEquipmentSlotType WeaponSlot,
		const UFirearmBaseItemData* Firearm);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Audio|Weapon")
	static void PlayFirearmReload(
		APlayerCharacter* Character,
		EEquipmentSlotType WeaponSlot,
		const UFirearmBaseItemData* Firearm);

	UFUNCTION(BlueprintCallable, Category = "BTZ|Audio|Weapon")
	static void PlayFirearmBolt(
		APlayerCharacter* Character,
		EEquipmentSlotType WeaponSlot,
		const UFirearmBaseItemData* Firearm);

	static USoundAttenuation* ResolveGunshotAttenuation();
	static USoundAttenuation* ResolveDryFireAttenuation();
	static USoundAttenuation* ResolveReloadAttenuation();
	static USoundAttenuation* ResolveBoltAttenuation();
};
