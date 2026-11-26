#include "BTZItemIconCaptureSubsystem.h"

#include "BTZItemIconCaptureStudio.h"
#include "BTZInventoryUISettings.h"
#include "BackToZaraysk/Inventory/EquippableItemData.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "RenderingThread.h"
#include "TextureResource.h"

UBTZItemIconCaptureSubsystem* UBTZItemIconCaptureSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* World = WorldContext->GetWorld();
	return World ? World->GetSubsystem<UBTZItemIconCaptureSubsystem>() : nullptr;
}

bool UBTZItemIconCaptureSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::GamePreview;
}

void UBTZItemIconCaptureSubsystem::Deinitialize()
{
	ClearCache();
	if (Studio)
	{
		Studio->Destroy();
		Studio = nullptr;
	}
	Super::Deinitialize();
}

void UBTZItemIconCaptureSubsystem::ClearCache()
{
	Cache.Reset();
}

void UBTZItemIconCaptureSubsystem::InvalidateItem(UInventoryItemData* Item)
{
	if (!Item)
	{
		return;
	}
	Cache.Remove(ComputeCacheKey(Item));
}

UObject* UBTZItemIconCaptureSubsystem::ResolveMeshSource(const UInventoryItemData* Item) const
{
	if (!Item)
	{
		return nullptr;
	}
	if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
	{
		if (Eq->EquippedMesh)
		{
			return Eq->EquippedMesh;
		}
	}
	return Item->WorldMesh;
}

uint32 UBTZItemIconCaptureSubsystem::ComputeCacheKey(const UInventoryItemData* Item) const
{
	uint32 H = 0;
	if (!Item)
	{
		return H;
	}

	H = HashCombine(H, GetTypeHash(Item->GetClass()->GetFName()));

	if (const UObject* Mesh = ResolveMeshSource(Item))
	{
		H = HashCombine(H, GetTypeHash(Mesh->GetPathName()));
	}

	if (const UWeaponBaseItemData* Weapon = Cast<UWeaponBaseItemData>(Item))
	{
		for (const FInstalledWeaponMod& Mod : Weapon->InstalledWeaponMods)
		{
			H = HashCombine(H, GetTypeHash(Mod.SocketName));
			if (Mod.ModItemData)
			{
				H = HashCombine(H, GetTypeHash(Mod.ModItemData->GetClass()->GetFName()));
				if (Mod.ModItemData->WorldMesh)
				{
					H = HashCombine(H, GetTypeHash(Mod.ModItemData->WorldMesh->GetPathName()));
				}
				else if (const UEquippableItemData* ModEq = Cast<UEquippableItemData>(Mod.ModItemData))
				{
					if (ModEq->EquippedMesh)
					{
						H = HashCombine(H, GetTypeHash(ModEq->EquippedMesh->GetPathName()));
					}
				}
			}
		}
	}
	else if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
	{
		for (const FInstalledArmorMod& Mod : Eq->InstalledMods)
		{
			H = HashCombine(H, Mod.SideIndex);
			H = HashCombine(H, Mod.CellX);
			H = HashCombine(H, Mod.CellY);
			if (Mod.ModItemData)
			{
				H = HashCombine(H, GetTypeHash(Mod.ModItemData->GetClass()->GetFName()));
				if (Mod.ModItemData->WorldMesh)
				{
					H = HashCombine(H, GetTypeHash(Mod.ModItemData->WorldMesh->GetPathName()));
				}
				else if (const UEquippableItemData* ModEq = Cast<UEquippableItemData>(Mod.ModItemData))
				{
					if (ModEq->EquippedMesh)
					{
						H = HashCombine(H, GetTypeHash(ModEq->EquippedMesh->GetPathName()));
					}
				}
			}
		}
	}

	const UBTZInventoryUISettings* Settings = UBTZInventoryUISettings::Get();
	const int32 Res = Settings ? Settings->IconCaptureResolution : 256;
	H = HashCombine(H, Res);
	return H;
}

bool UBTZItemIconCaptureSubsystem::EnsureStudio()
{
	if (Studio && IsValid(Studio))
	{
		return true;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	Studio = World->SpawnActor<ABTZItemIconCaptureStudio>(
		FVector(50000.f, 50000.f, 0.f),
		FRotator::ZeroRotator,
		Params);
	return Studio != nullptr;
}

UTextureRenderTarget2D* UBTZItemIconCaptureSubsystem::CaptureItem(UInventoryItemData* Item, const uint32 CacheKey)
{
	if (!Item || !EnsureStudio())
	{
		return nullptr;
	}

	if (!ResolveMeshSource(Item))
	{
		return nullptr;
	}

	const UBTZInventoryUISettings* Settings = UBTZInventoryUISettings::Get();
	const int32 Res = FMath::Clamp(Settings ? Settings->IconCaptureResolution : 256, 32, 1024);

	UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(this);
	RT->RenderTargetFormat = RTF_RGBA8;
	RT->ClearColor = Settings ? Settings->IconCaptureBackground : FLinearColor(0.18f, 0.19f, 0.22f, 1.f);
	RT->bAutoGenerateMips = false;
	RT->bCanCreateUAV = false;
	RT->InitCustomFormat(Res, Res, PF_B8G8R8A8, false);
	RT->UpdateResourceImmediate(true);

	Studio->ConfigureRenderTarget(RT);
	Studio->SetItemVisual(Item);
	Studio->CaptureOnce();

	// Ensure the GPU write is available before UMG samples the RT this frame.
	FlushRenderingCommands();

	// Первый CaptureScene часто пустой ("no view") — дожимаем тот же RT на следующих кадрах,
	// каждый раз заново выставляя Item (студия общая на все иконки).
	Studio->CaptureDeferredFollowUp(Item, RT, 2);

	if (Cache.Num() >= 256)
	{
		Cache.Reset();
	}
	Cache.Add(CacheKey, RT);
	return RT;
}

static bool ItemHasInstalledVisualMods(const UInventoryItemData* Item)
{
	if (const UWeaponBaseItemData* Weapon = Cast<UWeaponBaseItemData>(Item))
	{
		return Weapon->InstalledWeaponMods.Num() > 0;
	}
	if (const UEquippableItemData* Eq = Cast<UEquippableItemData>(Item))
	{
		return Eq->InstalledMods.Num() > 0;
	}
	return false;
}

UTexture* UBTZItemIconCaptureSubsystem::ResolveItemIcon(UInventoryItemData* Item)
{
	if (!Item)
	{
		return nullptr;
	}

	const UBTZInventoryUISettings* Settings = UBTZInventoryUISettings::Get();
	const bool bAutoCapture = !Settings || Settings->bAutoCaptureMissingItemIcons;
	const bool bForceCapture = Settings && Settings->bForceCaptureItemIconsFromMesh;
	const bool bHasMods = ItemHasInstalledVisualMods(Item);

	// Авторская Icon — только если нет установленных модов (иначе нужно перепечь визуал с модами).
	if (!bForceCapture && Item->Icon && !bHasMods)
	{
		return Item->Icon;
	}

	if (!bAutoCapture && !bForceCapture && !bHasMods)
	{
		return Item->Icon;
	}

	if (!ResolveMeshSource(Item))
	{
		return Item->Icon;
	}

	const uint32 Key = ComputeCacheKey(Item);
	if (TObjectPtr<UTextureRenderTarget2D>* Found = Cache.Find(Key))
	{
		if (Found->Get())
		{
			return Found->Get();
		}
	}

	if (UTextureRenderTarget2D* Captured = CaptureItem(Item, Key))
	{
		return Captured;
	}

	return Item->Icon;
}
