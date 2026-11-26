#include "BackToZaraysk/Travel/BTZMapDescriptor.h"

#include "BackToZaraysk/Travel/BTZMapPathUtils.h"
#include "Components/BillboardComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/PackageName.h"

ABTZMapDescriptor::ABTZMapDescriptor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	EditorIcon = CreateDefaultSubobject<UBillboardComponent>(TEXT("EditorIcon"));
	EditorIcon->SetupAttachment(SceneRoot);
	EditorIcon->SetHiddenInGame(true);

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(SceneRoot);
	Label->SetHorizontalAlignment(EHorizTextAligment::EHTA_Center);
	Label->SetHiddenInGame(true);
	Label->SetText(FText::FromString(TEXT("MapDescriptor")));
}

FString ABTZMapDescriptor::GetMapAssetPath() const
{
	return BTZMapPathUtils::SoftWorldToPackagePath(MapAsset);
}

namespace BTZMapDescriptorUtils
{
	static FString ResolveWorldShortName(const UWorld* World)
	{
		if (!World)
		{
			return FString();
		}

		FString MapName = World->GetMapName();
		MapName.RemoveFromStart(World->StreamingLevelsPrefix);
		return MapName;
	}

	FName ResolveActiveMapId(const UWorld* World)
	{
		if (!World)
		{
			return NAME_None;
		}

		for (TActorIterator<ABTZMapDescriptor> It(World); It; ++It)
		{
			if (const ABTZMapDescriptor* Descriptor = *It; Descriptor && Descriptor->GetMapId().IsValid())
			{
				return Descriptor->GetMapId();
			}
		}

		return FName(*ResolveWorldShortName(World));
	}

	FString ResolveActiveMapAssetPath(const UWorld* World)
	{
		if (!World)
		{
			return FString();
		}

		for (TActorIterator<ABTZMapDescriptor> It(World); It; ++It)
		{
			if (const ABTZMapDescriptor* Descriptor = *It)
			{
				const FString Path = Descriptor->GetMapAssetPath();
				if (!Path.IsEmpty())
				{
					return Path;
				}
			}
		}

		const FString ShortName = ResolveWorldShortName(World);
		return ShortName.IsEmpty()
			? FString()
			: FString::Printf(TEXT("/Game/BackToZaraysk/Maps/%s"), *FPackageName::GetShortName(ShortName));
	}
}
