// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BTZBaseCharacter.h"
#include <Components/TimelineComponent.h>
#include "Curves/CurveFloat.h"
#include "../Components/ObstacleClimbingComponent.h"
#include "../Components/StrafeComponent.h"
#include "BackToZaraysk/GameData/Items/WeaponCarryState.h"
#include "BackToZaraysk/Inventory/EquipmentSlotType.h"
#include "BTZCharacterPoseReplicationTypes.h"
#include "PlayerCharacter.generated.h"

class USkeletalMeshComponent;

UENUM(BlueprintType)
enum class EFirearmAnimEvent : uint8
{
	InsertMagFull,
	InsertMagPartly,
	ReloadFull,
	ReloadPartly,
};

/**
 * 
 */
UCLASS(Blueprintable)
class BACKTOZARAYSK_API APlayerCharacter : public ABTZBaseCharacter
{
	GENERATED_BODY()
	
public:
	APlayerCharacter(const FObjectInitializer& ObjectInitializer);
	virtual void MoveForward(float Value) override;
	virtual void MoveRight(float Value) override;
	virtual void Turn(float Value) override;
	virtual void LookUp(float Value) override;

	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;

	virtual bool CanJumpInternal_Implementation() const override;
	virtual void OnJumped_Implementation() override;

	virtual void StartSprint();
	virtual void StopSprint();

	// Преодоление препятствий (клиент вызывает Server_TryClimbObstacle; логика движения только на сервере)
	void TryClimbObstacle();

	UFUNCTION(Server, Reliable)
	void Server_TryClimbObstacle();

	/** Прервать перелезание во время анимации (клиент → Server_CancelClimbObstacle). */
	void CancelClimbObstacle();

	UFUNCTION(Server, Reliable)
	void Server_CancelClimbObstacle();

	UFUNCTION(Client, Reliable)
	void Client_SetClimbInputLock(bool bLock);

	virtual void BeginPlay();
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaTime);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Визуальные события оружия: сервер шлёт всем клиентам, чтобы проиграть анимацию (если назначена). */
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_PlayFirearmAnim(EEquipmentSlotType Slot, EFirearmAnimEvent Event);

	/** 3D-звук выстрела на всех клиентах. */
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayWeaponShotSound(EEquipmentSlotType Slot);

	/** Щелчок пустого спуска. */
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayWeaponDryFireSound(EEquipmentSlotType Slot);

	/** Затвор / перезарядка патрона в патронник. */
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayWeaponBoltSound(EEquipmentSlotType Slot);

	/** Локальная отдача (AutonomousProxy): камера + визуал оружия. */
	void ApplyLocalRecoil(EEquipmentSlotType SlotType, float VerticalRecoil, float HorizontalRecoil);

	/** Сервер: визуальная отдача оружия у бота на всех клиентах (без камеры). */
	void AuthorityApplyBotWeaponRecoil(EEquipmentSlotType SlotType, float VerticalRecoil, float HorizontalRecoil);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_ApplyBotWeaponRecoil(EEquipmentSlotType SlotType, float VerticalRecoil, float HorizontalRecoil);

	UFUNCTION()
	void OnRep_HolsterWeaponCarryState();

	UFUNCTION()
	void OnRep_HolsterWeaponAnimAlt();

	void PushHolsterWeaponCarryVisual();

	UFUNCTION()
	void OnRep_LeanTarget();

	UFUNCTION()
	void OnRep_BonePose();

	/** Клиент (AutonomousProxy): отправить позу на сервер для ретрансляции остальным. */
	UFUNCTION(Server, Unreliable)
	void Server_UpdateBonePose(const FRepCharacterBonePose& Pose);

	// Lean control API
	UFUNCTION(BlueprintCallable, Category="Lean")
	void SetLeanTarget(float AngleDeg);

	UFUNCTION(BlueprintCallable, Category="Lean")
	void ResetLean();

	/** Только сервер: записать наклон и отправить реплику (Push Model + ForceNetUpdate). */
	void AuthoritySetLeanTarget(float AngleDeg);

	/** Текущий интерполированный наклон (для Anim BP / визуала; одинаково на всех клиентах). */
	UFUNCTION(BlueprintPure, Category="Lean")
	float GetCurrentLeanAngleDeg() const { return CurrentLeanAngleDeg; }

	UFUNCTION(BlueprintPure, Category="Lean")
	float GetCurrentLeanSideOffsetCm() const { return CurrentLeanSideOffset; }

	/**
	 * Вызывается из UBTZBaseCharacterAnimInstance::NativePostEvaluateAnimation.
	 * Сервер: снимает компонент-спейс вращения костей после полной оценки AnimBP и реплицирует.
	 * Клиент (только SimulatedProxy): накладывает реплицированные вращения поверх результата AnimBP.
	 */
	void NetPostEvaluate_HandleSkelPose(USkeletalMeshComponent* Skel);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement|Sprint|camera")
	UCurveFloat* CameraCurve;

	// Инвентарь
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Inventory")
	class UInventoryComponent* InventoryComponent;

	// Компонент экипировки
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Equipment")
	class UEquipmentComponent* EquipmentComponent;

	// === Recoil (local-only) ===
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon|Recoil", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.01"))
	float RecoilCameraPitchScale = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon|Recoil", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.01"))
	float RecoilCameraYawScale = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon|Recoil", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.01"))
	float RecoilWeaponPitchScale = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon|Recoil", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.01"))
	float RecoilWeaponYawScale = 0.12f;

	/** Визуальный откат оружия назад (см). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon|Recoil", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.1"))
	float RecoilWeaponBackKickCm = 0.06f;

	/** Визуальный подброс оружия вверх (см). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon|Recoil", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.1"))
	float RecoilWeaponUpKickCm = 0.04f;

	/** Визуальное смещение оружия влево/вправо (см) от горизонтальной отдачи. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon|Recoil", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.1"))
	float RecoilWeaponSideShiftCm = 0.03f;

	/** Скорость возврата визуальной отдачи к нулю. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weapon|Recoil", meta=(ClampMin="0.0", UIMin="0.0", Delta="0.1"))
	float RecoilReturnSpeed = 18.0f;

	UPROPERTY(Transient)
	TWeakObjectPtr<USceneComponent> ActiveRecoilVisualComp;

	UPROPERTY(Transient)
	FVector RecoilWeaponOffsetCm = FVector::ZeroVector;

	UPROPERTY(Transient)
	FRotator RecoilWeaponRotDeg = FRotator::ZeroRotator;

	UPROPERTY(Transient)
	TMap<TObjectPtr<USceneComponent>, FTransform> RecoilBaseRelXfByComp;

	void ApplyWeaponRecoilVisual(EEquipmentSlotType SlotType, float VerticalRecoil, float HorizontalRecoil, bool bKickController);

	/** Кобура: оружие на бедре vs в руках (реплицируется для AnimBP / визуала). */
	UPROPERTY(ReplicatedUsing = OnRep_HolsterWeaponCarryState, BlueprintReadOnly, Category = "Weapon|Carry")
	EWeaponCarryState HolsterWeaponCarryState = EWeaponCarryState::Holstered;

	UFUNCTION(BlueprintPure, Category = "Weapon|Carry")
	EWeaponCarryState GetHolsterWeaponCarryState() const { return HolsterWeaponCarryState; }

	/** Только сервер: сбросить в «в кобуре» при экипировке пистолета в слот Holster. */
	void AuthorityResetHolsterWeaponCarryState();

	/** Только сервер: переключить кобура ↔ в руках (из RPC контроллера). */
	void ServerAuthorityToggleHolsterWeaponCarry();

	/**
	 * Альтернативный подслой idle для текущего режима кобуры (Holstered или InHands).
	 * Смысл задаётся в AnimBP (бленд двух стоек/сиквенсов). H переключает только если в кобуре есть оружие
	 * и состояние ношения — одно из двух значений EWeaponCarryState.
	 */
	UPROPERTY(ReplicatedUsing = OnRep_HolsterWeaponAnimAlt, BlueprintReadOnly, Category = "Weapon|Carry")
	bool bHolsterWeaponAnimAlt = false;

	UFUNCTION(BlueprintPure, Category = "Weapon|Carry")
	bool GetHolsterWeaponAnimAlt() const { return bHolsterWeaponAnimAlt; }

	/** Сервер: переключить альтернативную анимацию (RPC с клиента). */
	void ServerAuthorityToggleHolsterWeaponAnimAlt();

	// Компонент преодоления препятствий
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Obstacle Climbing")
	class UObstacleClimbingComponent* ObstacleClimbingComponent;

	// Компонент стрейфа
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Strafe")
	class UStrafeComponent* StrafeComponent;

	// Настройки IK для ног
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="IK Settings")
	bool bEnableFootIK = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="IK Settings")
	float FootIKStrength = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="IK Settings")
	float FootIKBlendSpeed = 8.0f;

	// === Swimming ===
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Swimming")
	bool bEnableSwimming = true;

	// Сокет, по которому проверяем "по грудь" (если отсутствует, используем капсулу)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Swimming")
	FName ChestSocketName = FName(TEXT("spine_03"));

	// Вертикальная скорость при нырянии/всплытии (см/с, задаётся как input scale)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Swimming", meta=(ClampMin="0.0", UIMin="0.0"))
	float SwimVerticalInputScale = 1.0f;

	// Плавучесть персонажа: -1 тонет, 0 нейтрально, 1 всплывает (пока не используется)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Swimming", meta=(ClampMin="-1.0", ClampMax="1.0", UIMin="-1.0", UIMax="1.0"))
	float Buoyancy = 0.0f;

	// Управление нырянием/всплытием (устанавливается контроллером по клавишам)
	void SetSwimDiveHeld(bool bHeld) { bSwimDiveHeld = bHeld; }
	void SetSwimSurfaceHeld(bool bHeld) { bSwimSurfaceHeld = bHeld; }
	bool IsSwimmingActive() const { return bSwimmingActive; }

	// IK переменные для Blueprint доступа (наследуются из базового класса)
	// Удалено дублирование - используем GetIKLeftFootOffset() и GetIKRightFootOffset()

	// Lean settings
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lean")
	float MaxLeanAngleDeg = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lean")
	float LeanInterpSpeed = 8.0f;

		// Максимальное боковое смещение (см) для выглядывания
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lean")
	float MaxLeanSideOffsetCm = 25.0f;

	/** Репликация снимка вращений костей после AnimBP (для удалённых наблюдателей). Нагрузка растёт с числом костей и частотой. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Replication|SkelPose")
	bool bReplicateBonePoseToRemotes = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Replication|SkelPose", meta=(ClampMin="4", UIMin="4", ClampMax="60", UIMax="60"))
	float NetSkelPoseSendHz = 20.f;

	/** Порядок имён должен совпадать на всех клиентах; при пустом списке в BeginPlay подставляется набор костей манекена. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Replication|SkelPose")
	TArray<FName> NetReplicatedBoneNames;

	// Strafe mechanics
	UFUNCTION(BlueprintCallable, Category="Strafe")
	void StrafeRight();

	UFUNCTION(BlueprintCallable, Category="Strafe")
	void StrafeLeft();

	UFUNCTION(BlueprintCallable, Category="Strafe")
	bool CanStrafe() const;

	// Input handling functions
	UFUNCTION(BlueprintCallable, Category="Strafe Input")
	void HandleAInput(bool bPressed);

	UFUNCTION(BlueprintCallable, Category="Strafe Input")
	void HandleDInput(bool bPressed);

	UFUNCTION(BlueprintCallable, Category="Strafe Input")
	void HandleSpaceInput(bool bPressed);

    // Настройки карманов: количество мини-гридов и их размер в клетках (X,Y).
    // Используются виджетом инвентаря для построения 2D-гридов карманов.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Inventory|Pockets")
    int32 PocketMiniGridCount = 4;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Inventory|Pockets")
    TArray<FIntPoint> PocketMiniGridSizes;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character | Camera")
	class UCameraComponent* CameraComponent;

	/** FOV в конце кривой спринта (начало — текущий FOV камеры в BeginPlay). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character | Camera|Sprint", meta=(ClampMin="60", UIMax="120"))
	float SprintCameraFOVAtFullSprint = 92.f;

	//UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player Character IK")
	//class USkeletalMeshComponent* SkeletalMeshComponent;

	FTimeline CameraMoveTimeline;
	FORCEINLINE void BeginCameraMove() { CameraMoveTimeline.Play(); }
	UFUNCTION()
	void UpdateCameraMove(float Value);
	FORCEINLINE void EndCameraMove() { CameraMoveTimeline.Reverse(); }

	/** Кость или сокет на скелете (по умолчанию head); камера без смещения относительно неё (0,0,0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Character | Camera")
	FName HeadSocketName = TEXT("head");

	/**
	 * Смещение и поворот камеры относительно сокета HeadSocketName.
	 * Задаётся в Class Defaults у BP_Player (раздел Character | Camera), без правки C++.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character | Camera", meta = (DisplayName = "Camera Offset (relative to head socket)"))
	FVector CameraOffsetFromHeadSocket = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character | Camera", meta = (DisplayName = "Camera Rotation (relative to head socket)"))
	FRotator CameraRotationFromHeadSocket = FRotator::ZeroRotator;

	/** Применить смещение камеры к сокету (вызывается из OnConstruction / BeginPlay). */
	void ApplyCameraOffsetToHeadSocket();

private:

	/** Реплицируемая цель наклона (градусов); визуал интерполирует к ней на всех клиентах. */
	UPROPERTY(ReplicatedUsing = OnRep_LeanTarget)
	float RepLeanTargetAngleDeg = 0.f;

	UPROPERTY(ReplicatedUsing = OnRep_BonePose)
	FRepCharacterBonePose RepBonePose;

	/** FOV до спринта (сохраняем из камеры в BeginPlay). */
	float CachedBaseCameraFOV = 90.f;

	// Hard override of AnimBP pose to guarantee firearm sequences play (used for reload/insert animations).
	FTimerHandle FirearmAnimOverrideTimerHandle;
	TSubclassOf<UAnimInstance> SavedAnimClassForOverride = nullptr;
	EAnimationMode::Type SavedAnimModeForOverride = EAnimationMode::AnimationBlueprint;

    // Lean state
    float TargetLeanAngleDeg = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="Lean", meta=(AllowPrivateAccess="true"))
    float CurrentLeanAngleDeg = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="Lean", meta=(AllowPrivateAccess="true"))
    float CurrentLeanSideOffset = 0.0f;

	// Swimming runtime state
	bool bSwimmingActive = false;
	bool bSwimDiveHeld = false;
	bool bSwimSurfaceHeld = false;
	float LastWaterSurfaceZ = 0.0f;
	bool bLastWasInAnyWater = false;
	float SavedGravityScale = 1.0f;

	double LastNetSkelPoseSendTimeSeconds = 0.0;
	TArray<FBoneRotationCSNet> LastSentNetBoneScratch;

	FDelegateHandle BoneFinalizedDelegateHandle;
};

