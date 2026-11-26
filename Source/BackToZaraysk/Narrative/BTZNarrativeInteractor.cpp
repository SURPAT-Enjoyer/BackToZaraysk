#include "BackToZaraysk/Narrative/BTZNarrativeInteractor.h"

#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSubsystem.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"

FVector FBTZNarrativeInteractor::GetTalkFocusPoint(const ABTZBaseCharacter* Character)
{
	if (!Character)
	{
		return FVector::ZeroVector;
	}

	if (const USkeletalMeshComponent* Mesh = Character->GetMesh())
	{
		static const FName HeadSocket(TEXT("head"));
		if (Mesh->DoesSocketExist(HeadSocket))
		{
			return Mesh->GetSocketLocation(HeadSocket);
		}
		return Mesh->Bounds.Origin;
	}

	return Character->GetActorLocation() + FVector(0.f, 0.f, 90.f);
}

ABTZBaseCharacter* FBTZNarrativeInteractor::FindNearestTalkTargetInRange(
	ABTZPlayerController* PlayerController,
	const float MaxDistanceCm)
{
	UWorld* World = PlayerController ? PlayerController->GetWorld() : nullptr;
	const APawn* SelfPawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (!World || !PlayerController || !SelfPawn || !PlayerController->IsLocalController() || MaxDistanceCm <= 0.f)
	{
		return nullptr;
	}

	const FVector PlayerLocation = SelfPawn->GetActorLocation();
	const float MaxDistanceSq = FMath::Square(MaxDistanceCm);

	ABTZBaseCharacter* BestChar = nullptr;
	float BestDistSq = MaxDistanceSq;

	for (TActorIterator<ABTZBaseCharacter> It(World); It; ++It)
	{
		ABTZBaseCharacter* Character = *It;
		if (!IsValid(Character) || Character == SelfPawn)
		{
			continue;
		}
		if (!CanTalkTo(PlayerController, Character, MaxDistanceCm))
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(PlayerLocation, GetTalkFocusPoint(Character));
		if (DistSq <= MaxDistanceSq && DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestChar = Character;
		}
	}

	return BestChar;
}

ABTZBaseCharacter* FBTZNarrativeInteractor::FindTalkTargetNearViewCenter(ABTZPlayerController* PlayerController)
{
	UWorld* World = PlayerController ? PlayerController->GetWorld() : nullptr;
	if (!World || !PlayerController || !PlayerController->IsLocalController())
	{
		return nullptr;
	}

	int32 ViewX = 0;
	int32 ViewY = 0;
	PlayerController->GetViewportSize(ViewX, ViewY);
	if (ViewX <= 0 || ViewY <= 0)
	{
		return nullptr;
	}

	const UBTZNarrativeSettings* Settings = UBTZNarrativeSettings::Get();
	const float MaxWorldDistanceCm = Settings ? Settings->TalkInteractDistanceCm : 200.f;
	const float MaxScreenRadiusPx = Settings ? Settings->TalkScreenRadiusPx : 480.f;
	const float MaxWorldDistanceSq = FMath::Square(MaxWorldDistanceCm);
	const float MaxScreenRadiusSq = FMath::Square(MaxScreenRadiusPx);
	const FVector2D ScreenCenter(static_cast<float>(ViewX) * 0.5f, static_cast<float>(ViewY) * 0.5f);

	FVector ViewLoc = FVector::ZeroVector;
	FRotator ViewRot = FRotator::ZeroRotator;
	PlayerController->GetPlayerViewPoint(ViewLoc, ViewRot);
	const FVector ViewDir = ViewRot.Vector();

	const APawn* SelfPawn = PlayerController->GetPawn();

	ABTZBaseCharacter* BestChar = nullptr;
	float BestScore = TNumericLimits<float>::Max();

	for (TActorIterator<ABTZBaseCharacter> It(World); It; ++It)
	{
		ABTZBaseCharacter* Character = *It;
		if (!IsValid(Character) || Character == SelfPawn)
		{
			continue;
		}
		if (!CanTalkTo(PlayerController, Character, MaxWorldDistanceCm))
		{
			continue;
		}

		const FVector FocusPoint = GetTalkFocusPoint(Character);
		const FVector ToTarget = FocusPoint - ViewLoc;
		if (FVector::DotProduct(ToTarget, ViewDir) <= 0.f)
		{
			continue;
		}
		if (ToTarget.SizeSquared() > MaxWorldDistanceSq)
		{
			continue;
		}

		FVector2D ScreenPos = FVector2D::ZeroVector;
		if (!PlayerController->ProjectWorldLocationToScreen(FocusPoint, ScreenPos, true))
		{
			continue;
		}

		const float ScreenDistSq = FVector2D::DistSquared(ScreenPos, ScreenCenter);
		if (ScreenDistSq > MaxScreenRadiusSq)
		{
			continue;
		}

		const float Score = ScreenDistSq + ToTarget.SizeSquared() * 0.0001f;
		if (Score < BestScore)
		{
			BestScore = Score;
			BestChar = Character;
		}
	}

	return BestChar;
}

bool FBTZNarrativeInteractor::CanTalkTo(
	ABTZPlayerController* PlayerController,
	AActor* TargetActor,
	const float MaxDistanceCm)
{
	if (!PlayerController || !TargetActor || MaxDistanceCm <= 0.f)
	{
		return false;
	}

	return UBTZNarrativeSubsystem::CanTalkToActor(PlayerController, TargetActor, MaxDistanceCm);
}
