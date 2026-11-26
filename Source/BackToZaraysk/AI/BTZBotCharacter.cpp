#include "BTZBotCharacter.h"

#include "BackToZaraysk/Faction/BTZFactionTypes.h"
#include "BackToZaraysk/AI/Loadout/BTZBotLoadoutRegistry.h"
#include "BackToZaraysk/AI/Loadout/BTZBotLoadoutProfile.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BTZAIController.h"
#include "BTZBotLootComponent.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadMemberComponent.h"
#include "BackToZaraysk/Narrative/Components/BTZNarrativeParticipantComponent.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSubsystem.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadTypes.h"
#include "BackToZaraysk/AI/BTZBotCombatComponent.h"
#include "BackToZaraysk/AI/BTZBotJobComponent.h"
#include "BackToZaraysk/AI/BTZBotMindComponent.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BackToZaraysk/AI/Economy/BTZBotTradeComponent.h"
#include "BackToZaraysk/AI/Economy/BTZBotQuestSubsystem.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSubsystem.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquad.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Net/UnrealNetwork.h"

ABTZBotCharacter::ABTZBotCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Faction = EBTZFactionId::Bandits;
	Species = EBTZSpeciesId::Human;

	AIControllerClass = ABTZAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	BotLootComponent = CreateDefaultSubobject<UBTZBotLootComponent>(TEXT("BotLoot"));
	SquadMemberComponent = CreateDefaultSubobject<UBTZBotSquadMemberComponent>(TEXT("SquadMember"));
	NarrativeParticipantComponent = CreateDefaultSubobject<UBTZNarrativeParticipantComponent>(TEXT("NarrativeParticipant"));
	BotTradeComponent = CreateDefaultSubobject<UBTZBotTradeComponent>(TEXT("BotTrade"));

	bReplicates = true;
	SetReplicateMovement(true);

	// Bot is not a first-person pawn: rotate towards movement, not controller yaw.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->bOrientRotationToMovement = true;
		Move->RotationRate = FRotator(0.f, 540.f, 0.f);
	}

	// Ensure bot animation always updates (avoid idle sliding due to tick/visibility optimizations).
	if (USkeletalMeshComponent* Skel = GetMesh())
	{
		Skel->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Skel->bEnableUpdateRateOptimizations = false;
		Skel->SetComponentTickEnabled(true);
	}

	// Remove camera component for bots.
	if (CameraComponent)
	{
		CameraComponent->Deactivate();
		CameraComponent->DestroyComponent();
		CameraComponent = nullptr;
	}
}

void ABTZBotCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ABTZBotCharacter, BotRank);
	DOREPLIFETIME(ABTZBotCharacter, SquadRole);
}

EBTZBotSquadRole ABTZBotCharacter::GetSquadRole() const
{
	return SquadRole;
}

void ABTZBotCharacter::SetSquadRole(const EBTZBotSquadRole NewRole)
{
	SquadRole = NewRole;
}

void ABTZBotCharacter::AuthoritySetContinuumAgentId(const FBTZContinuumAgentId NewId)
{
	if (!HasAuthority())
	{
		return;
	}
	ContinuumAgentId = NewId;
}

void ABTZBotCharacter::AuthoritySetContinuumSuspended(const bool bSuspended)
{
	if (!HasAuthority())
	{
		return;
	}

	bContinuumSuspended = bSuspended;
	SetActorHiddenInGame(bSuspended);
	SetActorEnableCollision(!bSuspended);
	SetActorTickEnabled(!bSuspended);

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		if (bSuspended)
		{
			Move->StopMovementImmediately();
			Move->DisableMovement();
		}
		else
		{
			Move->SetMovementMode(MOVE_Walking);
		}
	}

	if (USkeletalMeshComponent* Skel = GetMesh())
	{
		Skel->SetComponentTickEnabled(!bSuspended);
	}

	auto SetCompTick = [bSuspended](UActorComponent* Comp)
	{
		if (Comp)
		{
			Comp->SetComponentTickEnabled(!bSuspended);
		}
	};
	SetCompTick(FindComponentByClass<UBTZBotMindComponent>());
	SetCompTick(FindComponentByClass<UBTZBotJobComponent>());
	SetCompTick(FindComponentByClass<UBTZBotMotivationComponent>());
	SetCompTick(FindComponentByClass<UBTZBotCombatComponent>());
	SetCompTick(BotLootComponent);
}

void ABTZBotCharacter::AuthorityEnterDialogue(AActor* Interlocutor)
{
	if (!HasAuthority() || !IsValid(Interlocutor))
	{
		return;
	}

	if (ABTZAIController* AIC = Cast<ABTZAIController>(GetController()))
	{
		AIC->AuthorityBeginDialogueWith(Interlocutor);
	}
}

void ABTZBotCharacter::AuthorityLeaveDialogue()
{
	if (!HasAuthority())
	{
		return;
	}

	if (ABTZAIController* AIC = Cast<ABTZAIController>(GetController()))
	{
		AIC->AuthorityEndDialogueEncounter();
	}
}

void ABTZBotCharacter::AuthorityEnterKnockdown(AActor* DamageCauser)
{
	if (LifeState != EBTZLifeState::Alive)
	{
		return;
	}

	Super::AuthorityEnterKnockdown(DamageCauser);

	if (HasAuthority())
	{
		if (ABTZAIController* AIC = Cast<ABTZAIController>(GetController()))
		{
			AIC->AuthorityDeactivateBot();
		}
	}
}

void ABTZBotCharacter::AuthorityReviveFromKnockdown(AActor* Rescuer)
{
	if (LifeState != EBTZLifeState::Knockdown)
	{
		return;
	}

	Super::AuthorityReviveFromKnockdown(Rescuer);

	if (HasAuthority())
	{
		if (ABTZAIController* AIC = Cast<ABTZAIController>(GetController()))
		{
			AIC->AuthorityActivateBot();
		}
	}
}

void ABTZBotCharacter::AuthorityDie(AActor* DamageCauser)
{
	if (IsDead())
	{
		return;
	}

	if (HasAuthority())
	{
		UBTZBotQuestSubsystem::AuthorityNotifyBotKilledEnemy(nullptr, DamageCauser, this);

		if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(GetWorld()))
		{
			Continuum->AuthorityOnAgentDied(this);
		}
		if (UBTZBotSquadMemberComponent* SMC = GetSquadMemberComponent())
		{
			if (ABTZBotSquad* Squad = SMC->GetSquad())
			{
				Squad->AuthorityOnMemberDied(this);
			}
		}
		if (UBTZNarrativeSubsystem* Narrative = UBTZNarrativeSubsystem::Get(GetWorld()))
		{
			Narrative->AuthorityOnStoryNpcDied(this);
		}
	}

	Super::AuthorityDie(DamageCauser);

	if (HasAuthority())
	{
		if (ABTZAIController* AIC = Cast<ABTZAIController>(GetController()))
		{
			AIC->AuthorityDeactivateBot();
		}
	}
}

void ABTZBotCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority() || !bApplyLoadoutOnSpawn || !InventoryComponent)
	{
		return;
	}

	const UBTZBotLoadoutProfile* Profile = LoadoutProfileOverride;
	if (!Profile)
	{
		if (const UBTZBotLoadoutRegistry* Registry = UBTZBotLoadoutRegistry::Get())
		{
			Profile = Registry->FindProfile(GetFactionId(), BotRank);
		}
	}
	if (!Profile)
	{
		UE_LOG(LogTemp, Verbose, TEXT("BTZBotCharacter %s: no loadout profile for faction %d rank %d"),
			*GetName(), static_cast<int32>(GetFactionId()), static_cast<int32>(BotRank));
		return;
	}

	InventoryComponent->AuthorityApplyBotLoadout(Profile, LoadoutRandomSeed);
}

void ABTZBotCharacter::GetActorEyesViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	// Use mesh orientation: +Y axis should be considered "forward" for AI sight cone.
	if (const USkeletalMeshComponent* Skel = GetMesh())
	{
		OutLocation = Skel->GetComponentLocation() + FVector(0, 0, 70.f);
		OutRotation = Skel->GetComponentQuat().GetAxisY().Rotation();
		return;
	}
	Super::GetActorEyesViewPoint(OutLocation, OutRotation);
}

