#include "BackToZaraysk/Travel/BTZLevelChanger.h"

#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSubsystem.h"
#include "BackToZaraysk/AI/Continuum/BTZGlobalContinuumSubsystem.h"
#include "BackToZaraysk/AI/Continuum/BTZGlobalWorldGraphAsset.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquad.h"
#include "BackToZaraysk/AI/Squad/BTZBotSquadMemberComponent.h"
#include "BackToZaraysk/Core/BTZGameInstance.h"
#include "BackToZaraysk/Travel/BTZMapDescriptor.h"
#include "BackToZaraysk/Travel/BTZMapPathUtils.h"
#include "BackToZaraysk/Time/BTZTimeSubsystem.h"
#include "Components/ArrowComponent.h"
#include "Components/BillboardComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

ABTZLevelChanger::ABTZLevelChanger()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	TriggerVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerVolume"));
	TriggerVolume->SetupAttachment(SceneRoot);
	ConfigureTriggerCollision();
	TriggerVolume->SetBoxExtent(FVector(160.f, 160.f, 120.f));

	FacingArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("FacingArrow"));
	FacingArrow->SetupAttachment(SceneRoot);
	FacingArrow->SetHiddenInGame(true);
	FacingArrow->ArrowSize = 1.6f;

	EditorIcon = CreateDefaultSubobject<UBillboardComponent>(TEXT("EditorIcon"));
	EditorIcon->SetupAttachment(SceneRoot);
	EditorIcon->SetHiddenInGame(true);
}

void ABTZLevelChanger::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ABTZLevelChanger, CountdownRemainingSec);
}

void ABTZLevelChanger::ConfigureTriggerCollision()
{
	if (!TriggerVolume)
	{
		return;
	}

	// Force query-overlap vs pawns. Blueprint collision presets (Pawn / BlockAll) silently break travel.
	TriggerVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TriggerVolume->SetCollisionObjectType(ECC_WorldDynamic);
	TriggerVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	TriggerVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	TriggerVolume->SetGenerateOverlapEvents(true);
}

void ABTZLevelChanger::BeginPlay()
{
	Super::BeginPlay();

	ConfigureTriggerCollision();
	SyncTargetMapIdFromTargetMap();

	const FString MapPath = ResolveTargetMapPath();
	if (MapPath.IsEmpty())
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Travel] %s: TargetMap is empty — player travel will never start. Set Travel → Target Map."),
			*GetName());
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				INDEX_NONE,
				12.f,
				FColor::Red,
				FString::Printf(TEXT("%s: не задан Target Map у Level Changer"), *GetName()));
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Travel] %s ready → %s (MapId=%s, SpawnZone=%d, RequireAll=%d, Authority=%d, NetMode=%d, GI=%s)"),
			*GetName(),
			*MapPath,
			*ResolveTargetMapId().ToString(),
			TargetTravelSpawnZoneId,
			bRequireAllPlayersInside ? 1 : 0,
			HasAuthority() ? 1 : 0,
			GetWorld() ? static_cast<int32>(GetWorld()->GetNetMode()) : -1,
			*GetNameSafe(GetGameInstance()));
	}

	if (HasAuthority() && !GetGameInstance<UBTZGameInstance>())
	{
		UE_LOG(LogTemp, Error,
			TEXT("[Travel] %s: GameInstance is %s, expected UBTZGameInstance / BP_GameInstance. Check GameInstanceClass in DefaultEngine.ini."),
			*GetName(),
			*GetNameSafe(GetGameInstance()));
	}

	if (TriggerVolume)
	{
		TriggerVolume->OnComponentBeginOverlap.AddDynamic(this, &ABTZLevelChanger::HandleTriggerBeginOverlap);
		TriggerVolume->OnComponentEndOverlap.AddDynamic(this, &ABTZLevelChanger::HandleTriggerEndOverlap);
	}

	if (HasAuthority())
	{
		AuthorityImportOverlappingPlayers();
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(
				OccupantPollTimer,
				this,
				&ABTZLevelChanger::AuthorityPollOccupants,
				0.25f,
				true);
		}
	}
}

void ABTZLevelChanger::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(OccupantPollTimer);
		World->GetTimerManager().ClearTimer(CountdownTickTimer);
	}
	Super::EndPlay(EndPlayReason);
}

#if WITH_EDITOR
void ABTZLevelChanger::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	if (PropertyChangedEvent.GetPropertyName() == GET_MEMBER_NAME_CHECKED(ABTZLevelChanger, TargetMap))
	{
		TargetMapId = NAME_None;
		SyncTargetMapIdFromTargetMap();
	}
}
#endif

FString ABTZLevelChanger::ResolveTargetMapPath() const
{
	return BTZMapPathUtils::SoftWorldToPackagePath(TargetMap);
}

FName ABTZLevelChanger::ResolveTargetMapId() const
{
	if (TargetMapId.IsValid())
	{
		return TargetMapId;
	}

	const FString MapPath = ResolveTargetMapPath();
	if (MapPath.IsEmpty())
	{
		return NAME_None;
	}

	if (const UWorld* World = GetWorld())
	{
		if (const UBTZGameInstance* GI = World->GetGameInstance<UBTZGameInstance>())
		{
			if (const UBTZGlobalWorldGraphAsset* Graph = GI->LoadGlobalWorldGraphAsset())
			{
				for (const FBTZGlobalWorldGraphNode& Node : Graph->Nodes)
				{
					if (Node.MapId.IsValid()
						&& BTZMapPathUtils::MapPackagePathsMatch(
							BTZMapPathUtils::SoftWorldToPackagePath(Node.Map),
							MapPath))
					{
						return Node.MapId;
					}
				}
			}
		}
	}

	return FName(*FPackageName::GetShortName(MapPath));
}

FVector ABTZLevelChanger::GetTriggerLocation() const
{
	return TriggerVolume ? TriggerVolume->GetComponentLocation() : GetActorLocation();
}

void ABTZLevelChanger::SyncTargetMapIdFromTargetMap()
{
	if (TargetMapId.IsValid())
	{
		return;
	}

	TargetMapId = ResolveTargetMapId();
}

float ABTZLevelChanger::ResolvePlayerCountdownSec() const
{
	if (PlayerTravelCountdownSec > KINDA_SMALL_NUMBER)
	{
		return PlayerTravelCountdownSec;
	}

	UWorld* World = GetWorld();
	const FName FromMapId = BTZMapDescriptorUtils::ResolveActiveMapId(World);
	const FName ToMapId = ResolveTargetMapId();
	if (World && World->GetGameInstance())
	{
		if (UBTZGlobalContinuumSubsystem* Global =
				World->GetGameInstance()->GetSubsystem<UBTZGlobalContinuumSubsystem>())
		{
			const float GraphCost = Global->ResolveInterMapTravelCost(FromMapId, ToMapId);
			if (GraphCost > KINDA_SMALL_NUMBER)
			{
				return GraphCost;
			}
		}
	}

	return 5.f;
}

void ABTZLevelChanger::HandleTriggerBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (!HasAuthority())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Travel] %s overlap from %s ignored — no authority (client)."),
			*GetName(),
			*GetNameSafe(OtherActor));
		return;
	}

	if (APlayerController* PC = ResolvePlayerController(OtherActor))
	{
		PlayersInside.Add(PC);
		UE_LOG(LogTemp, Warning, TEXT("[Travel] %s player entered: %s"), *GetName(), *GetNameSafe(PC));
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				INDEX_NONE, 3.f, FColor::Yellow,
				TEXT("[Travel] игрок в триггере Level Changer"));
		}
		RefreshOccupantsAndTryTravel();
	}
	else if (ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(OtherActor))
	{
		if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(GetWorld()))
		{
			const FName EffectiveTargetMapId = ResolveTargetMapId();
			if (!EffectiveTargetMapId.IsValid())
			{
				return;
			}

			if (Bot->GetSquadMemberComponent() && Bot->GetSquadMemberComponent()->GetSquad())
			{
				Continuum->AuthorityTransferSquadToMap(
					Bot->GetSquadMemberComponent()->GetSquad()->GetSquadId(),
					EffectiveTargetMapId,
					TargetTravelSpawnZoneId);
			}
			else
			{
				Continuum->AuthorityTransferAgentToMap(
					Bot->GetContinuumAgentId(),
					EffectiveTargetMapId,
					TargetTravelSpawnZoneId);
			}
		}
	}
}

void ABTZLevelChanger::HandleTriggerEndOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex)
{
	if (!HasAuthority())
	{
		return;
	}

	if (APlayerController* PC = ResolvePlayerController(OtherActor))
	{
		PlayersInside.Remove(PC);

		int32 ReadyPlayers = 0;
		int32 RequiredPlayers = 0;
		if (!AreAllPlayersReady(ReadyPlayers, RequiredPlayers))
		{
			CancelPendingTravelCountdown();
			if (PlayersInside.Num() == 0)
			{
				bTravelTriggered = false;
			}
		}
	}
}

void ABTZLevelChanger::RefreshOccupantsAndTryTravel()
{
	const FString MapPath = ResolveTargetMapPath();
	if (bTravelTriggered)
	{
		return;
	}
	if (MapPath.IsEmpty())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Travel] %s: overlap ignored — TargetMap empty."),
			*GetName());
		return;
	}

	UWorld* World = GetWorld();
	UBTZGameInstance* GI = World ? World->GetGameInstance<UBTZGameInstance>() : nullptr;
	if (!World || World->GetNetMode() == NM_Client)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Travel] %s skip — no world or client netmode."),
			*GetName());
		return;
	}

	int32 ReadyPlayers = 0;
	int32 RequiredPlayers = 0;
	if (!AreAllPlayersReady(ReadyPlayers, RequiredPlayers))
	{
		if (ReadyPlayers != LastLoggedReadyPlayers || RequiredPlayers != LastLoggedRequiredPlayers)
		{
			LastLoggedReadyPlayers = ReadyPlayers;
			LastLoggedRequiredPlayers = RequiredPlayers;
			UE_LOG(LogTemp, Warning,
				TEXT("[Travel] %s waiting players %d/%d (RequireAll=%d, InsideSet=%d). Stay in the box."),
				*GetName(),
				ReadyPlayers,
				RequiredPlayers,
				bRequireAllPlayersInside ? 1 : 0,
				PlayersInside.Num());
		}
		if (bCountdownActive)
		{
			CancelPendingTravelCountdown();
		}
		return;
	}

	if (bCountdownActive)
	{
		return;
	}

	const float CountdownSec = ResolvePlayerCountdownSec();
	UE_LOG(LogTemp, Warning,
		TEXT("[Travel] %s all ready %d/%d → countdown %.1fs → %s"),
		*GetName(),
		ReadyPlayers,
		RequiredPlayers,
		CountdownSec,
		*MapPath);

	if (CountdownSec <= KINDA_SMALL_NUMBER)
	{
		bTravelTriggered = true;
		AuthorityCommitTravel();
		return;
	}

	bCountdownActive = true;
	CountdownRemainingSec = CountdownSec;
	Multicast_SetTravelCountdown(CountdownRemainingSec);
	if (GI)
	{
		GI->SetTravelCountdownDisplay(CountdownRemainingSec);
	}
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			INDEX_NONE, 2.f, FColor::Green,
			FString::Printf(TEXT("[Travel] отсчёт %.0f с"), CountdownSec));
	}
	World->GetTimerManager().SetTimer(
		CountdownTickTimer,
		this,
		&ABTZLevelChanger::AuthorityCountdownTick,
		0.1f,
		true);
}

void ABTZLevelChanger::CancelPendingTravelCountdown()
{
	bCountdownActive = false;
	CountdownRemainingSec = 0.f;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CountdownTickTimer);
	}
	Multicast_SetTravelCountdown(0.f);
	if (UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>())
	{
		GI->SetTravelCountdownDisplay(0.f);
	}
}

void ABTZLevelChanger::AuthorityCommitTravel()
{
	UWorld* World = GetWorld();
	UBTZGameInstance* GI = World ? World->GetGameInstance<UBTZGameInstance>() : nullptr;
	const FString MapPath = ResolveTargetMapPath();
	if (!World || MapPath.IsEmpty())
	{
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("[Travel] %s committing ServerTravel/OpenLevel → %s"), *GetName(), *MapPath);
	if (GI)
	{
		GI->SetTravelCountdownDisplay(0.f);
	}
	Multicast_SetTravelCountdown(0.f);

	if (TravelTimeAdvanceMinutes > KINDA_SMALL_NUMBER)
	{
		if (UBTZTimeSubsystem* Time = UBTZTimeSubsystem::Get(World))
		{
			Time->AdvanceByGameMinutes(TravelTimeAdvanceMinutes);
		}
	}

	const bool bListenServer =
		World->GetNetMode() != NM_Standalone || UBTZGameInstance::ShouldAutoListenOnNewGameplayStart();

	if (GI)
	{
		GI->AuthorityTravelToMapViaSpawnZone(*World, MapPath, TargetTravelSpawnZoneId, bListenServer);
		return;
	}

	FString Normalized = MapPath;
	Normalized.TrimStartAndEndInline();
	if (Normalized.Contains(TEXT(".")))
	{
		const FString PackagePath = FPackageName::ObjectPathToPackageName(Normalized);
		if (!PackagePath.IsEmpty())
		{
			Normalized = PackagePath;
		}
	}

	const FName OpenLevelName = FName(*FPackageName::GetShortName(Normalized));
	UE_LOG(LogTemp, Warning,
		TEXT("[Travel] fallback OpenLevel/ServerTravel (no UBTZGameInstance) → %s"),
		*Normalized);

	if (World->GetNetMode() == NM_Standalone)
	{
		UGameplayStatics::OpenLevel(World, OpenLevelName, true);
		return;
	}

	FString TravelURL = Normalized;
	if (bListenServer && !TravelURL.Contains(TEXT("?")))
	{
		TravelURL += TEXT("?listen");
	}
	World->ServerTravel(TravelURL, /*bAbsolute*/ true);
}

void ABTZLevelChanger::AuthorityCountdownTick()
{
	if (!HasAuthority() || !bCountdownActive || bTravelTriggered)
	{
		return;
	}

	int32 ReadyPlayers = 0;
	int32 RequiredPlayers = 0;
	if (!AreAllPlayersReady(ReadyPlayers, RequiredPlayers))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Travel] %s countdown cancelled — players %d/%d left the trigger."),
			*GetName(),
			ReadyPlayers,
			RequiredPlayers);
		CancelPendingTravelCountdown();
		return;
	}

	CountdownRemainingSec = FMath::Max(0.f, CountdownRemainingSec - 0.1f);
	if (UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>())
	{
		GI->SetTravelCountdownDisplay(CountdownRemainingSec);
	}

	CountdownRepAccumSec += 0.1f;
	if (CountdownRepAccumSec >= 0.25f || CountdownRemainingSec <= KINDA_SMALL_NUMBER)
	{
		CountdownRepAccumSec = 0.f;
		Multicast_SetTravelCountdown(CountdownRemainingSec);
	}

	if (CountdownRemainingSec <= KINDA_SMALL_NUMBER)
	{
		bCountdownActive = false;
		bTravelTriggered = true;
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(CountdownTickTimer);
		}
		AuthorityCommitTravel();
	}
}

void ABTZLevelChanger::Multicast_SetTravelCountdown_Implementation(const float RemainingSec)
{
	CountdownRemainingSec = RemainingSec;
	if (UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>())
	{
		GI->SetTravelCountdownDisplay(RemainingSec);
	}
}

bool ABTZLevelChanger::AreAllPlayersReady(int32& OutReadyPlayers, int32& OutRequiredPlayers) const
{
	OutReadyPlayers = 0;
	OutRequiredPlayers = 0;

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	if (!bRequireAllPlayersInside)
	{
		for (const TWeakObjectPtr<APlayerController>& WeakPC : PlayersInside)
		{
			APlayerController* PC = WeakPC.Get();
			if (!PC || !PC->GetPawn())
			{
				continue;
			}

			++OutReadyPlayers;
		}

		OutRequiredPlayers = OutReadyPlayers;
		return OutReadyPlayers > 0;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || !PC->GetPawn() || !PC->PlayerState)
		{
			continue;
		}

		++OutRequiredPlayers;
		if (PlayersInside.Contains(PC) && IsPawnInsideTrigger(PC->GetPawn()))
		{
			++OutReadyPlayers;
		}
	}

	return OutRequiredPlayers > 0 && OutReadyPlayers == OutRequiredPlayers;
}

APlayerController* ABTZLevelChanger::ResolvePlayerController(AActor* Actor) const
{
	if (APawn* Pawn = Cast<APawn>(Actor))
	{
		return Cast<APlayerController>(Pawn->GetController());
	}

	return Cast<APlayerController>(Actor);
}

bool ABTZLevelChanger::IsPawnInsideTrigger(const APawn* Pawn) const
{
	if (!Pawn || !TriggerVolume)
	{
		return false;
	}

	const FVector Local = TriggerVolume->GetComponentTransform().InverseTransformPosition(Pawn->GetActorLocation());
	const FVector Extent = TriggerVolume->GetScaledBoxExtent();
	constexpr float ZSlop = 88.f;
	return FMath::Abs(Local.X) <= Extent.X
		&& FMath::Abs(Local.Y) <= Extent.Y
		&& FMath::Abs(Local.Z) <= (Extent.Z + ZSlop);
}

bool ABTZLevelChanger::IsPlayerControllerInsideTrigger(const APlayerController* PlayerController) const
{
	if (!PlayerController)
	{
		return false;
	}

	return IsPawnInsideTrigger(PlayerController->GetPawn());
}

void ABTZLevelChanger::AuthorityImportOverlappingPlayers()
{
	if (!TriggerVolume)
	{
		return;
	}

	TArray<AActor*> Overlapping;
	TriggerVolume->GetOverlappingActors(Overlapping, APawn::StaticClass());
	for (AActor* Actor : Overlapping)
	{
		if (APlayerController* PC = ResolvePlayerController(Actor))
		{
			PlayersInside.Add(PC);
		}
	}

	if (PlayersInside.Num() > 0)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Travel] %s imported %d overlapping player(s)"),
			*GetName(),
			PlayersInside.Num());
		RefreshOccupantsAndTryTravel();
	}
}

void ABTZLevelChanger::AuthorityPollOccupants()
{
	if (!HasAuthority() || bTravelTriggered)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TSet<TWeakObjectPtr<APlayerController>> CurrentInside;
	for (const TWeakObjectPtr<APlayerController>& WeakPC : PlayersInside)
	{
		APlayerController* PC = WeakPC.Get();
		if (!PC || !PC->GetPawn())
		{
			continue;
		}

		// RequireAll=0: keep whoever BeginOverlap added (IsOverlappingActor is unreliable).
		if (!bRequireAllPlayersInside || IsPawnInsideTrigger(PC->GetPawn()))
		{
			CurrentInside.Add(PC);
		}
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || !PC->GetPawn())
		{
			continue;
		}

		if (IsPawnInsideTrigger(PC->GetPawn()))
		{
			CurrentInside.Add(PC);
		}
	}

	const bool bChanged = CurrentInside.Num() != PlayersInside.Num()
		|| CurrentInside.Difference(PlayersInside).Num() > 0
		|| PlayersInside.Difference(CurrentInside).Num() > 0;
	if (bChanged)
	{
		PlayersInside = MoveTemp(CurrentInside);
		RefreshOccupantsAndTryTravel();
		return;
	}

	if (PlayersInside.Num() > 0 && !bCountdownActive)
	{
		RefreshOccupantsAndTryTravel();
	}
}
