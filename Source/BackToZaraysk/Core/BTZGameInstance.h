#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "BTZGameInstance.generated.h"

class UNetDriver;
class UBTZGlobalWorldGraphAsset;

UENUM(BlueprintType)
enum class EBTZCampaignSessionType : uint8
{
	None,
	NewGame,
	Continue,
};

USTRUCT()
struct FBTZPendingTravelSpawnContext
{
	GENERATED_BODY()

	UPROPERTY()
	bool bHasPendingSpawn = false;

	UPROPERTY()
	int32 TravelSpawnZoneId = 0;
};

UCLASS(config = Game)
class BACKTOZARAYSK_API UBTZGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	static const FString NarrativeSaveSlot;
	static const FString ContinuumSaveSlot;

	virtual void Init() override;
	virtual void Shutdown() override;

	EBTZCampaignSessionType GetActiveSessionType() const { return ActiveSessionType; }

	UFUNCTION(BlueprintCallable, Category = "Menu")
	void StartNewGame();

	UFUNCTION(BlueprintCallable, Category = "Menu")
	void StartTestLevel();

	UFUNCTION(BlueprintCallable, Category = "Menu")
	void StartDemoLevel();

	/** Вызывается на сервере после RPC из меню. */
	void AuthorityStartNewGame();

	void AuthorityStartTestLevel();

	void AuthorityStartDemoLevel();

	void AuthorityStartNewGameOnWorld(UWorld& World);

	void AuthorityStartTestLevelOnWorld(UWorld& World);

	void AuthorityStartDemoLevelOnWorld(UWorld& World);

	/** Сброс слотов и флаг NewGame перед travel. */
	void PrepareNewGameSession();

	UFUNCTION(BlueprintCallable, Category = "Menu")
	void ContinueCampaign();

	void AuthorityContinueCampaign();

	void AuthorityContinueCampaignOnWorld(UWorld& World);

	void AuthorityTravelToMapViaSpawnZone(UWorld& World, const FString& MapPath, int32 TravelSpawnZoneId, bool bListenServer);

	UFUNCTION(BlueprintCallable, Category = "Menu")
	void ReturnToMainMenu();

	void ClearSessionFlags();

	/** Standalone → listen server на текущей карте (перезагрузка уровня). */
	UFUNCTION(BlueprintCallable, Category = "Network")
	void HostCurrentMapAsListenServer();

	/** Подключение клиента: "IP" или "IP:Port". */
	UFUNCTION(BlueprintCallable, Category = "Network")
	void JoinServerByAddress(const FString& Address);

	UFUNCTION(BlueprintPure, Category = "Network")
	bool IsListenServerHost() const;

	UFUNCTION(BlueprintPure, Category = "Network")
	bool IsNetworkClient() const;

	UFUNCTION(BlueprintPure, Category = "Network")
	FString GetAdvertisedConnectAddress() const;

	UFUNCTION(BlueprintPure, Category = "Network")
	TArray<FString> GetAdvertisedConnectAddresses() const;

	UFUNCTION(BlueprintPure, Category = "Network")
	int32 GetEffectiveListenPort() const;

	/** В packaged-сборке новая игра стартует сразу как listen server. */
	UFUNCTION(BlueprintPure, Category = "Network")
	static bool ShouldAutoListenOnNewGameplayStart();

	/**
	 * DL2-модель: сюжет / Continuum / магазины сохраняются только у authority
	 * (standalone / listen host / dedicated). Клиент чужой сессии — нет.
	 */
	UFUNCTION(BlueprintPure, Category = "Network")
	bool CanPersistCampaignProgress() const;

	/** После host-reload: один раз true, затем сброс. */
	bool ConsumePendingShowHostAddress();
	bool ConsumePendingCampaignRestore();

	bool GetPendingTravelSpawnContext(FBTZPendingTravelSpawnContext& OutContext) const;
	void ClearPendingTravelSpawnContext();

	/** Сохранить игровые часы между сменой .umap (TimeSubsystem — World). */
	void PersistWorldClock(float WorldTimeSeconds, float InTimeScale);
	bool TryConsumePersistedWorldClock(float& OutWorldTimeSeconds, float& OutTimeScale);

	/** HUD countdown before LevelChanger travel (seconds remaining; <=0 hidden). */
	void SetTravelCountdownDisplay(float RemainingSec);
	float GetTravelCountdownDisplay() const { return TravelCountdownDisplaySec; }
	bool IsTravelCountdownVisible() const { return TravelCountdownDisplaySec > 0.f; }

	UFUNCTION(BlueprintPure, Category = "Network")
	FString GetLastJoinAddress() const { return LastJoinAddress; }

	UFUNCTION(BlueprintCallable, Category = "Network")
	void SetLastJoinAddress(const FString& Address);

	/** Package path helpers for travel / save (empty if unset). */
	FString GetTestLevelMapPath() const;
	FString GetDemoMapPath() const;
	FString GetMainMenuMapPath() const;
	const UBTZGlobalWorldGraphAsset* LoadGlobalWorldGraphAsset() const;

	/** Тестовый уровень (Gym). */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Menu", meta = (AllowedClasses = "/Script/Engine.World"))
	TSoftObjectPtr<UWorld> TestLevelMap =
		TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/BackToZaraysk/Maps/Gym/Gym_Default.Gym_Default")));

	/** Демо-уровень для быстрого старта. */
	UPROPERTY(EditDefaultsOnly, Config, Category = "Menu", meta = (AllowedClasses = "/Script/Engine.World"))
	TSoftObjectPtr<UWorld> DemoMap =
		TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/BackToZaraysk/Maps/Demo/L_Demo.L_Demo")));

	UPROPERTY(EditDefaultsOnly, Config, Category = "Menu", meta = (AllowedClasses = "/Script/Engine.World"))
	TSoftObjectPtr<UWorld> MainMenuMap =
		TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/BackToZaraysk/Maps/Menu/L_MainMenu.L_MainMenu")));

	UPROPERTY(EditDefaultsOnly, Config, Category = "Travel", meta = (AllowedClasses = "/Script/BackToZaraysk.BTZGlobalWorldGraphAsset"))
	TSoftObjectPtr<UBTZGlobalWorldGraphAsset> GlobalWorldGraph;

	UPROPERTY(EditDefaultsOnly, Config, Category = "Network", meta = (ClampMin = "1", ClampMax = "65535"))
	int32 ListenPort = 7777;

	UPROPERTY(EditDefaultsOnly, Config, Category = "Network", meta = (ClampMin = "2", ClampMax = "16"))
	int32 MaxPlayers = 4;

protected:
	UPROPERTY(Config)
	FString LastJoinAddress;

	void RefreshTravelCountdownWidgets();

private:
	EBTZCampaignSessionType ActiveSessionType = EBTZCampaignSessionType::None;

	bool bPendingShowHostAddress = false;
	bool bPendingCampaignRestore = false;
	FBTZPendingTravelSpawnContext PendingTravelSpawnContext;
	float TravelCountdownDisplaySec = 0.f;

	bool bHasPersistedWorldClock = false;
	float PersistedWorldTimeSeconds = 0.f;
	float PersistedTimeScale = 1.f;

	UPROPERTY(Transient)
	TObjectPtr<class UBTZTravelCountdownWidget> TravelCountdownWidget = nullptr;

	void WipeCampaignSaves();
	void AuthorityTravelToMap(UWorld& World, const FString& MapPath, bool bListenServer);
	FString BuildListenOpenLevelOptions() const;

	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);

	FString NormalizeJoinAddress(const FString& Address) const;
};
