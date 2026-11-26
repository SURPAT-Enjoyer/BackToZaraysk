#include "BackToZaraysk/Core/BTZGameInstance.h"

#include "BackToZaraysk/AI/Continuum/BTZGlobalContinuumSubsystem.h"
#include "BackToZaraysk/AI/Continuum/BTZGlobalWorldGraphAsset.h"
#include "BackToZaraysk/Menu/BTZMenuPlayerController.h"
#include "BackToZaraysk/Save/BTZSaveSubsystem.h"
#include "BackToZaraysk/Settings/BTZSettingsSubsystem.h"
#include "BackToZaraysk/Travel/BTZMapPathUtils.h"
#include "BackToZaraysk/Travel/BTZTravelSpawnZone.h"
#include "BackToZaraysk/UI/BTZTravelCountdownWidget.h"
#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "IPAddress.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "SocketSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogBTZNet, Log, All);

namespace BTZMenuTravel
{
	static FString NormalizeMapAssetPath(const FString& MapPath)
	{
		FString Normalized = MapPath;
		Normalized.TrimStartAndEndInline();
		if (Normalized.IsEmpty())
		{
			return Normalized;
		}

		if (Normalized.Contains(TEXT(".")))
		{
			const FString PackagePath = FPackageName::ObjectPathToPackageName(Normalized);
			if (!PackagePath.IsEmpty())
			{
				Normalized = PackagePath;
			}
		}

		return Normalized;
	}

	static FName GetOpenLevelName(const FString& MapPath)
	{
		const FString Normalized = NormalizeMapAssetPath(MapPath);
		if (Normalized.IsEmpty())
		{
			return NAME_None;
		}

		return FName(*FPackageName::GetShortName(Normalized));
	}

	static FString GetServerTravelURL(const FString& MapPath)
	{
		return NormalizeMapAssetPath(MapPath);
	}
}

const FString UBTZGameInstance::NarrativeSaveSlot = TEXT("BTZ_Campaign_Narrative");
const FString UBTZGameInstance::ContinuumSaveSlot = TEXT("BTZ_Campaign_Continuum");

void UBTZGameInstance::Init()
{
	Super::Init();

	if (UBTZSettingsSubsystem* Settings = GetSubsystem<UBTZSettingsSubsystem>())
	{
		Settings->ApplyOnStartup();
	}

	if (GEngine)
	{
		GEngine->NetworkFailureEvent.AddUObject(this, &UBTZGameInstance::HandleNetworkFailure);
		GEngine->TravelFailureEvent.AddUObject(this, &UBTZGameInstance::HandleTravelFailure);
	}
}

void UBTZGameInstance::Shutdown()
{
	if (GEngine)
	{
		GEngine->NetworkFailureEvent.RemoveAll(this);
		GEngine->TravelFailureEvent.RemoveAll(this);
	}

	Super::Shutdown();
}

void UBTZGameInstance::StartNewGame()
{
	StartTestLevel();
}

void UBTZGameInstance::StartTestLevel()
{
	if (ABTZMenuPlayerController* MenuPC = Cast<ABTZMenuPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (MenuPC->IsLocalPlayerController())
		{
			MenuPC->RequestStartTestLevel();
			return;
		}
	}

	if (UWorld* World = GetWorld())
	{
		AuthorityStartTestLevelOnWorld(*World);
	}
}

void UBTZGameInstance::StartDemoLevel()
{
	if (ABTZMenuPlayerController* MenuPC = Cast<ABTZMenuPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (MenuPC->IsLocalPlayerController())
		{
			MenuPC->RequestStartDemoLevel();
			return;
		}
	}

	if (UWorld* World = GetWorld())
	{
		AuthorityStartDemoLevelOnWorld(*World);
	}
}

void UBTZGameInstance::AuthorityStartNewGame()
{
	AuthorityStartTestLevel();
}

void UBTZGameInstance::AuthorityStartTestLevel()
{
	if (UWorld* World = GetWorld())
	{
		AuthorityStartTestLevelOnWorld(*World);
	}
}

void UBTZGameInstance::AuthorityStartDemoLevel()
{
	if (UWorld* World = GetWorld())
	{
		AuthorityStartDemoLevelOnWorld(*World);
	}
}

void UBTZGameInstance::PrepareNewGameSession()
{
	ActiveSessionType = EBTZCampaignSessionType::NewGame;
	ClearPendingTravelSpawnContext();
	bHasPersistedWorldClock = false;
	PersistedWorldTimeSeconds = 0.f;
	PersistedTimeScale = 1.f;
	if (UBTZGlobalContinuumSubsystem* GlobalContinuum = GetSubsystem<UBTZGlobalContinuumSubsystem>())
	{
		GlobalContinuum->ClearRuntimeSnapshot();
		GlobalContinuum->AuthorityBootstrapPopulationFromGraph(true);
	}
	if (UBTZSaveSubsystem* SaveSubsystem = UBTZSaveSubsystem::Get(this))
	{
		SaveSubsystem->ClearRuntimeWorldStateCache();
	}
	WipeCampaignSaves();
}

void UBTZGameInstance::AuthorityStartNewGameOnWorld(UWorld& World)
{
	AuthorityStartTestLevelOnWorld(World);
}

void UBTZGameInstance::AuthorityStartTestLevelOnWorld(UWorld& World)
{
	if (World.GetNetMode() == NM_Client)
	{
		UE_LOG(LogBTZNet, Warning, TEXT("[BTZMenu] Ignoring test level travel on client world %s"), *World.GetName());
		return;
	}

	PrepareNewGameSession();
	const bool bListenServer =
		World.GetNetMode() != NM_Standalone || ShouldAutoListenOnNewGameplayStart();
	AuthorityTravelToMap(World, GetTestLevelMapPath(), bListenServer);
}

void UBTZGameInstance::AuthorityStartDemoLevelOnWorld(UWorld& World)
{
	if (World.GetNetMode() == NM_Client)
	{
		UE_LOG(LogBTZNet, Warning, TEXT("[BTZMenu] Ignoring demo level travel on client world %s"), *World.GetName());
		return;
	}

	PrepareNewGameSession();
	const bool bListenServer =
		World.GetNetMode() != NM_Standalone || ShouldAutoListenOnNewGameplayStart();
	AuthorityTravelToMap(World, GetDemoMapPath(), bListenServer);
}

void UBTZGameInstance::ContinueCampaign()
{
	if (ABTZMenuPlayerController* MenuPC = Cast<ABTZMenuPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (MenuPC->IsLocalPlayerController())
		{
			MenuPC->RequestContinueCampaign();
			return;
		}
	}

	if (UWorld* World = GetWorld())
	{
		AuthorityContinueCampaignOnWorld(*World);
	}
}

void UBTZGameInstance::AuthorityContinueCampaign()
{
	if (UWorld* World = GetWorld())
	{
		AuthorityContinueCampaignOnWorld(*World);
	}
}

void UBTZGameInstance::AuthorityContinueCampaignOnWorld(UWorld& World)
{
	if (World.GetNetMode() == NM_Client)
	{
		UE_LOG(LogBTZNet, Warning, TEXT("[BTZMenu] Ignoring continue travel on client world %s"), *World.GetName());
		return;
	}

	UBTZSaveSubsystem* SaveSubsystem = UBTZSaveSubsystem::Get(this);
	if (!SaveSubsystem || !SaveSubsystem->HasContinueData())
	{
		UE_LOG(LogBTZNet, Warning, TEXT("[BTZMenu] Continue aborted: no save data."));
		return;
	}

	const FString MapPath = SaveSubsystem->GetContinueMapAssetPath();
	if (MapPath.IsEmpty())
	{
		UE_LOG(LogBTZNet, Warning, TEXT("[BTZMenu] Continue aborted: empty map path."));
		return;
	}

	ActiveSessionType = EBTZCampaignSessionType::Continue;
	bPendingCampaignRestore = true;
	ClearPendingTravelSpawnContext();
	SaveSubsystem->AuthorityPreparePlayerTransformFromSlot();

	const bool bListenServer =
		World.GetNetMode() != NM_Standalone || ShouldAutoListenOnNewGameplayStart();
	AuthorityTravelToMap(World, MapPath, bListenServer);
}

void UBTZGameInstance::AuthorityTravelToMapViaSpawnZone(
	UWorld& World,
	const FString& MapPath,
	const int32 TravelSpawnZoneId,
	const bool bListenServer)
{
	PendingTravelSpawnContext = FBTZPendingTravelSpawnContext();
	// Always mark inter-map travel pending so GameMode prefers TravelSpawnZone over PlayerStart,
	// even when LevelChanger left TargetTravelSpawnZoneId at 0 (fallback: any zone on target map).
	PendingTravelSpawnContext.bHasPendingSpawn = true;
	PendingTravelSpawnContext.TravelSpawnZoneId = TravelSpawnZoneId;
	AuthorityTravelToMap(World, MapPath, bListenServer);
}

void UBTZGameInstance::ReturnToMainMenu()
{
	bPendingShowHostAddress = false;

	UWorld* World = GetWorld();
	if (!World)
	{
		ClearSessionFlags();
		return;
	}

	if (CanPersistCampaignProgress())
	{
		if (UBTZSaveSubsystem* SaveSubsystem = UBTZSaveSubsystem::Get(this))
		{
			SaveSubsystem->SaveCampaign(World);
		}
	}

	ClearSessionFlags();
	ClearPendingTravelSpawnContext();
	if (UBTZGlobalContinuumSubsystem* GlobalContinuum = GetSubsystem<UBTZGlobalContinuumSubsystem>())
	{
		GlobalContinuum->ClearRuntimeSnapshot();
	}
	if (UBTZSaveSubsystem* SaveSubsystem = UBTZSaveSubsystem::Get(this))
	{
		SaveSubsystem->ClearRuntimeWorldStateCache();
	}

	const ENetMode NetMode = World->GetNetMode();
	if (NetMode == NM_Client)
	{
		if (UBTZSaveSubsystem* SaveSubsystem = UBTZSaveSubsystem::Get(this))
		{
			SaveSubsystem->SavePendingGuestRewardFromLocalPlayer(World);
		}

		if (APlayerController* PC = GetFirstLocalPlayerController())
		{
			const FString MenuPath = BTZMenuTravel::NormalizeMapAssetPath(GetMainMenuMapPath());
			const FString ShortName = FPackageName::GetShortName(MenuPath);
			UE_LOG(LogBTZNet, Log, TEXT("[BTZNet] Client leaving session → %s"), *ShortName);
			PC->ClientTravel(ShortName, TRAVEL_Absolute);
		}
		return;
	}

	AuthorityTravelToMap(*World, GetMainMenuMapPath(), /*bListenServer*/ false);
}

void UBTZGameInstance::ClearSessionFlags()
{
	ActiveSessionType = EBTZCampaignSessionType::None;
	bPendingCampaignRestore = false;
	TravelCountdownDisplaySec = 0.f;
	// Do not clear PendingTravelSpawnContext here — arrival subsystem needs it after OpenLevel.
}

bool UBTZGameInstance::IsListenServerHost() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() == NM_ListenServer;
}

bool UBTZGameInstance::IsNetworkClient() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() == NM_Client;
}

bool UBTZGameInstance::CanPersistCampaignProgress() const
{
	const UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return false;
	}

	// DL2: guest never writes host campaign into their local slots.
	if (World->GetNetMode() == NM_Client)
	{
		return false;
	}

	return World->GetAuthGameMode() != nullptr;
}

int32 UBTZGameInstance::GetEffectiveListenPort() const
{
	if (const UWorld* World = GetWorld())
	{
		if (World->URL.Port > 0)
		{
			return World->URL.Port;
		}
	}

	return FMath::Clamp(ListenPort, 1, 65535);
}

FString UBTZGameInstance::GetAdvertisedConnectAddress() const
{
	const TArray<FString> Addresses = GetAdvertisedConnectAddresses();
	return Addresses.Num() > 0 ? Addresses[0] : FString::Printf(TEXT("127.0.0.1:%d"), GetEffectiveListenPort());
}

TArray<FString> UBTZGameInstance::GetAdvertisedConnectAddresses() const
{
	TArray<FString> Result;
	const int32 Port = GetEffectiveListenPort();

	ISocketSubsystem* SocketSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SocketSub)
	{
		Result.Add(FString::Printf(TEXT("127.0.0.1:%d"), Port));
		return Result;
	}

	TArray<TSharedPtr<FInternetAddr>> AdapterAddresses;
	if (SocketSub->GetLocalAdapterAddresses(AdapterAddresses))
	{
		for (const TSharedPtr<FInternetAddr>& Addr : AdapterAddresses)
		{
			if (!Addr.IsValid() || !Addr->IsValid())
			{
				continue;
			}

			const FString Host = Addr->ToString(false);
			if (Host.IsEmpty() || Host == TEXT("0.0.0.0") || Host.StartsWith(TEXT("127.")))
			{
				continue;
			}

			Result.AddUnique(FString::Printf(TEXT("%s:%d"), *Host, Port));
		}
	}

	if (Result.Num() == 0)
	{
		bool bCanBindAll = false;
		const TSharedRef<FInternetAddr> LocalAddr = SocketSub->GetLocalHostAddr(*GLog, bCanBindAll);
		if (LocalAddr->IsValid())
		{
			const FString Host = LocalAddr->ToString(false);
			if (!Host.IsEmpty())
			{
				Result.Add(FString::Printf(TEXT("%s:%d"), *Host, Port));
			}
		}
	}

	if (Result.Num() == 0)
	{
		Result.Add(FString::Printf(TEXT("127.0.0.1:%d"), Port));
	}

	return Result;
}

bool UBTZGameInstance::ConsumePendingShowHostAddress()
{
	const bool bPending = bPendingShowHostAddress;
	bPendingShowHostAddress = false;
	return bPending;
}

bool UBTZGameInstance::ConsumePendingCampaignRestore()
{
	const bool bPending = bPendingCampaignRestore;
	bPendingCampaignRestore = false;
	return bPending;
}

bool UBTZGameInstance::GetPendingTravelSpawnContext(FBTZPendingTravelSpawnContext& OutContext) const
{
	if (!PendingTravelSpawnContext.bHasPendingSpawn)
	{
		return false;
	}

	OutContext = PendingTravelSpawnContext;
	return true;
}

void UBTZGameInstance::ClearPendingTravelSpawnContext()
{
	PendingTravelSpawnContext = FBTZPendingTravelSpawnContext();
}

void UBTZGameInstance::PersistWorldClock(const float WorldTimeSeconds, const float InTimeScale)
{
	bHasPersistedWorldClock = true;
	PersistedWorldTimeSeconds = FMath::Max(0.f, WorldTimeSeconds);
	PersistedTimeScale = FMath::Max(0.f, InTimeScale);
}

bool UBTZGameInstance::TryConsumePersistedWorldClock(float& OutWorldTimeSeconds, float& OutTimeScale)
{
	if (!bHasPersistedWorldClock)
	{
		return false;
	}

	OutWorldTimeSeconds = PersistedWorldTimeSeconds;
	OutTimeScale = PersistedTimeScale;
	bHasPersistedWorldClock = false;
	return true;
}

void UBTZGameInstance::SetTravelCountdownDisplay(const float RemainingSec)
{
	TravelCountdownDisplaySec = FMath::Max(0.f, RemainingSec);
	RefreshTravelCountdownWidgets();
}

void UBTZGameInstance::RefreshTravelCountdownWidgets()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	APlayerController* LocalPC = GetFirstLocalPlayerController(World);
	if (!LocalPC)
	{
		return;
	}

	if (TravelCountdownDisplaySec <= 0.f)
	{
		if (TravelCountdownWidget)
		{
			TravelCountdownWidget->RemoveFromParent();
			TravelCountdownWidget = nullptr;
		}
		return;
	}

	if (!TravelCountdownWidget)
	{
		TravelCountdownWidget = CreateWidget<UBTZTravelCountdownWidget>(LocalPC, UBTZTravelCountdownWidget::StaticClass());
		if (TravelCountdownWidget)
		{
			TravelCountdownWidget->AddToViewport(50);
		}
	}

	if (TravelCountdownWidget)
	{
		TravelCountdownWidget->SetSecondsRemaining(TravelCountdownDisplaySec);
		if (!TravelCountdownWidget->IsInViewport())
		{
			TravelCountdownWidget->AddToViewport(50);
		}
	}
}

FString UBTZGameInstance::GetTestLevelMapPath() const
{
	return BTZMapPathUtils::SoftWorldToPackagePath(TestLevelMap);
}

FString UBTZGameInstance::GetDemoMapPath() const
{
	return BTZMapPathUtils::SoftWorldToPackagePath(DemoMap);
}

FString UBTZGameInstance::GetMainMenuMapPath() const
{
	return BTZMapPathUtils::SoftWorldToPackagePath(MainMenuMap);
}

const UBTZGlobalWorldGraphAsset* UBTZGameInstance::LoadGlobalWorldGraphAsset() const
{
	if (GlobalWorldGraph.IsNull())
	{
		return nullptr;
	}

	return GlobalWorldGraph.LoadSynchronous();
}

void UBTZGameInstance::SetLastJoinAddress(const FString& Address)
{
	LastJoinAddress = Address;
	LastJoinAddress.TrimStartAndEndInline();
	SaveConfig();
}

FString UBTZGameInstance::NormalizeJoinAddress(const FString& Address) const
{
	FString Normalized = Address;
	Normalized.TrimStartAndEndInline();
	Normalized.ReplaceInline(TEXT(" "), TEXT(""));

	if (Normalized.IsEmpty())
	{
		return FString();
	}

	// Strip accidental scheme prefixes.
	Normalized.ReplaceInline(TEXT("unreal://"), TEXT(""), ESearchCase::IgnoreCase);
	Normalized.ReplaceInline(TEXT("http://"), TEXT(""), ESearchCase::IgnoreCase);

	if (!Normalized.Contains(TEXT(":")))
	{
		Normalized += FString::Printf(TEXT(":%d"), GetEffectiveListenPort());
	}

	return Normalized;
}

void UBTZGameInstance::HostCurrentMapAsListenServer()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const ENetMode NetMode = World->GetNetMode();
	if (NetMode == NM_Client)
	{
		UE_LOG(LogBTZNet, Warning, TEXT("[BTZNet] Host requested on client — ignored"));
		return;
	}

	if (NetMode == NM_ListenServer || NetMode == NM_DedicatedServer)
	{
		bPendingShowHostAddress = true;
		UE_LOG(LogBTZNet, Log, TEXT("[BTZNet] Already hosting — address %s"), *GetAdvertisedConnectAddress());
		return;
	}

	const FString MapName = UGameplayStatics::GetCurrentLevelName(World, /*bRemovePrefixString*/ true);
	if (MapName.IsEmpty())
	{
		UE_LOG(LogBTZNet, Error, TEXT("[BTZNet] Host aborted: empty map name"));
		return;
	}

	bPendingShowHostAddress = true;

	const FString Options = BuildListenOpenLevelOptions();
	UE_LOG(LogBTZNet, Log, TEXT("[BTZNet] Opening listen server on map '%s' options='%s'"), *MapName, *Options);
	UGameplayStatics::OpenLevel(World, FName(*MapName), /*bAbsolute*/ true, Options);
}

void UBTZGameInstance::JoinServerByAddress(const FString& Address)
{
	const FString Normalized = NormalizeJoinAddress(Address);
	if (Normalized.IsEmpty())
	{
		UE_LOG(LogBTZNet, Warning, TEXT("[BTZNet] Join aborted: empty address"));
		return;
	}

	SetLastJoinAddress(Normalized);

	APlayerController* PC = GetFirstLocalPlayerController();
	if (!PC)
	{
		UE_LOG(LogBTZNet, Error, TEXT("[BTZNet] Join aborted: no local player controller"));
		return;
	}

	UE_LOG(LogBTZNet, Log, TEXT("[BTZNet] ClientTravel → %s"), *Normalized);
	PC->ClientTravel(Normalized, TRAVEL_Absolute);
}

void UBTZGameInstance::HandleNetworkFailure(
	UWorld* World,
	UNetDriver* NetDriver,
	ENetworkFailure::Type FailureType,
	const FString& ErrorString)
{
	UE_LOG(LogBTZNet, Warning, TEXT("[BTZNet] NetworkFailure type=%d: %s"), static_cast<int32>(FailureType), *ErrorString);

	if (World && World->GetNetMode() == NM_Client)
	{
		if (UBTZSaveSubsystem* SaveSubsystem = UBTZSaveSubsystem::Get(this))
		{
			SaveSubsystem->SavePendingGuestRewardFromLocalPlayer(World);
		}
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			INDEX_NONE,
			8.f,
			FColor::Orange,
			FString::Printf(TEXT("Сеть: %s"), ErrorString.IsEmpty() ? TEXT("ошибка подключения") : *ErrorString));
	}
}

void UBTZGameInstance::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString)
{
	UE_LOG(LogTemp, Error, TEXT("[BTZNet] TravelFailure type=%d: %s"), static_cast<int32>(FailureType), *ErrorString);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			INDEX_NONE,
			8.f,
			FColor::Orange,
			FString::Printf(TEXT("Подключение: %s"), ErrorString.IsEmpty() ? TEXT("не удалось") : *ErrorString));
	}
}

void UBTZGameInstance::AuthorityTravelToMap(UWorld& World, const FString& MapPath, const bool bListenServer)
{
	const FString NormalizedPath = BTZMenuTravel::NormalizeMapAssetPath(MapPath);
	if (NormalizedPath.IsEmpty())
	{
		UE_LOG(LogBTZNet, Error, TEXT("[BTZMenu] Travel aborted: empty map path"));
		return;
	}

	const ENetMode NetMode = World.GetNetMode();
	const FName OpenLevelName = BTZMenuTravel::GetOpenLevelName(NormalizedPath);
	if (UBTZSaveSubsystem* SaveSubsystem = UBTZSaveSubsystem::Get(this))
	{
		SaveSubsystem->CaptureRuntimeWorldState(&World);
	}
	UE_LOG(LogTemp, Warning, TEXT("[BTZMenu] Travel to '%s' (openLevel=%s, NetMode=%d, listen=%d)"),
		*NormalizedPath,
		*OpenLevelName.ToString(),
		static_cast<int32>(NetMode),
		bListenServer ? 1 : 0);

	if (NetMode == NM_Standalone)
	{
		if (bListenServer)
		{
			UGameplayStatics::OpenLevel(&World, OpenLevelName, true, BuildListenOpenLevelOptions());
		}
		else
		{
			UGameplayStatics::OpenLevel(&World, OpenLevelName, true);
		}
		return;
	}

	FString TravelURL = BTZMenuTravel::GetServerTravelURL(NormalizedPath);
	if (bListenServer && !TravelURL.Contains(TEXT("?")))
	{
		TravelURL += TEXT("?listen");
	}

	World.ServerTravel(TravelURL, /*bAbsolute*/ true);
}

bool UBTZGameInstance::ShouldAutoListenOnNewGameplayStart()
{
	return !GIsEditor;
}

FString UBTZGameInstance::BuildListenOpenLevelOptions() const
{
	FString Options = TEXT("listen");
	if (ListenPort > 0 && ListenPort != 7777)
	{
		Options += FString::Printf(TEXT("?Port=%d"), ListenPort);
	}
	return Options;
}

void UBTZGameInstance::WipeCampaignSaves()
{
	if (UBTZSaveSubsystem* SaveSubsystem = UBTZSaveSubsystem::Get(this))
	{
		SaveSubsystem->DeleteCampaignSlots();
	}
}
