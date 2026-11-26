#pragma once

#include "CoreMinimal.h"
#include "BackToZaraysk/AI/BTZBotMotivationComponent.h"
#include "BTZBotSquadTypes.generated.h"

class ABTZBotCharacter;
class AActor;

UENUM(BlueprintType)
enum class EBTZBotSquadRole : uint8
{
	Leader UMETA(DisplayName = "Leader"),
	Assault UMETA(DisplayName = "Assault"),
	Sniper UMETA(DisplayName = "Sniper"),
	Support UMETA(DisplayName = "Support"),
	Heavy UMETA(DisplayName = "Heavy"),
	Medic UMETA(DisplayName = "Medic"),
	Engineer UMETA(DisplayName = "Engineer"),
};

UENUM(BlueprintType)
enum class EBTZSquadSpawnMode : uint8
{
	/** Случайное число ботов 1..5 и случайные роли (кроме одного Leader). */
	RandomSize1To5 UMETA(DisplayName = "Random 1-5"),
	/** Фиксированный шаблон (DA). */
	Template UMETA(DisplayName = "Template"),
	/** Явный список на спавнере (>5 допустимо). */
	ManualEntries UMETA(DisplayName = "Manual Entries"),
};

UENUM(BlueprintType)
enum class EBTZSquadDoctrine : uint8
{
	Idle UMETA(DisplayName = "Idle"),
	Patrol UMETA(DisplayName = "Patrol"),
	Engage UMETA(DisplayName = "Engage"),
	Hold UMETA(DisplayName = "Hold"),
	Retreat UMETA(DisplayName = "Retreat"),
	Regroup UMETA(DisplayName = "Regroup"),
	/** Лидеры идут навстречу для объединения сквадов. */
	Merge UMETA(DisplayName = "Merge"),
};

UENUM(BlueprintType)
enum class EBTZSquadOrder : uint8
{
	None UMETA(DisplayName = "None"),
	FollowLeader UMETA(DisplayName = "Follow Leader"),
	HoldPosition UMETA(DisplayName = "Hold Position"),
	AdvanceWithSquad UMETA(DisplayName = "Advance"),
	RetreatToRally UMETA(DisplayName = "Retreat To Rally"),
	FlankLeft UMETA(DisplayName = "Flank Left"),
	FlankRight UMETA(DisplayName = "Flank Right"),
	SuppressFire UMETA(DisplayName = "Suppress Fire"),
	AssistWounded UMETA(DisplayName = "Assist Wounded"),
	/** Лидер идёт к лидеру партнёрского сквада для объединения. */
	MergeMeetLeader UMETA(DisplayName = "Merge Meet Leader"),
};

/** Снимок одного члена сквада для blackboard (сервер). */
USTRUCT(BlueprintType)
struct FBTZSquadMemberSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	TWeakObjectPtr<ABTZBotCharacter> Member;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	EBTZBotSquadRole Role = EBTZBotSquadRole::Assault;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	EBTZSquadOrder SquadOrder = EBTZSquadOrder::None;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	TWeakObjectPtr<AActor> CombatTarget;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	FVector LastKnownEnemyLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	bool bInCover = false;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	FVector CoverLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	float HealthRatio = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	bool bIsDead = false;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	bool bIsKnockedDown = false;
};

USTRUCT(BlueprintType)
struct FBTZSquadBlackboard
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	TArray<FBTZSquadMemberSnapshot> Members;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	TWeakObjectPtr<ABTZBotCharacter> Leader;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	TWeakObjectPtr<AActor> SharedEnemy;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	FVector SharedEnemyLastKnown = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	EBTZSquadDoctrine Doctrine = EBTZSquadDoctrine::Idle;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	FVector RallyPoint = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	int32 AliveCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	float SquadStrength = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	bool bLeaderChangedRecently = false;

	UPROPERTY(BlueprintReadOnly, Category = "Squad")
	EBTZBotLongTermGoal SquadLongTermGoal = EBTZBotLongTermGoal::None;
};

USTRUCT(BlueprintType)
struct FBTZSquadManualSpawnEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Squad")
	TSubclassOf<ABTZBotCharacter> BotClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Squad")
	EBTZBotSquadRole Role = EBTZBotSquadRole::Assault;

	/** Смещение от точки спавнера (см). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Squad")
	FVector RelativeLocation = FVector::ZeroVector;
};
