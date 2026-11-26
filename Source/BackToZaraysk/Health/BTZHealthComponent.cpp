#include "BTZHealthComponent.h"

#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/AI/BTZAIController.h"
#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/Health/BTZKnockdownSettings.h"
#include "Net/UnrealNetwork.h"

UBTZHealthComponent::UBTZHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	SetIsReplicatedByDefault(true);
	SetDefaults(DefaultBodyHealth, 20.f, 20.f);
	BodyHealth = DefaultBodyHealth;
}

void UBTZHealthComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}

	// --- Bleeding damage over time (server) ---
	if (bEnableBleedingDamage && (HasMedicalStatus(EBTZMedicalStatus::BleedingWeak) || HasMedicalStatus(EBTZMedicalStatus::BleedingStrong)))
	{
		BleedingAccumulatorSeconds += FMath::Max(0.f, DeltaTime);
		if (BleedingAccumulatorSeconds >= BleedingTickIntervalSeconds)
		{
			const float StepBleed = BleedingAccumulatorSeconds;
			BleedingAccumulatorSeconds = 0.f;

			const float Dps =
				HasMedicalStatus(EBTZMedicalStatus::BleedingStrong) ? BleedingStrongDamagePerSecond :
				HasMedicalStatus(EBTZMedicalStatus::BleedingWeak) ? BleedingWeakDamagePerSecond :
				0.f;

			const float Dmg = FMath::Max(0.f, Dps * StepBleed);
			if (Dmg > KINDA_SMALL_NUMBER)
			{
				FBTZDamageSpec Spec;
				Spec.DamageHuman = Dmg;
				Spec.BleedingChance = 0.f;
				Spec.FractureChance = 0.f;
				Spec.PainChance = 0.f;
				AuthorityApplyDamage(EBTZBodyPart::Thorax, Spec, nullptr);
			}
		}
	}
	else
	{
		BleedingAccumulatorSeconds = 0.f;
	}

	if (!bEnablePassiveRegen)
	{
		return;
	}

	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	if (LastDamageTimeSeconds >= 0.f && (Now - LastDamageTimeSeconds) < PassiveRegenDelayAfterDamage)
	{
		return;
	}

	RegenAccumulatorSeconds += FMath::Max(0.f, DeltaTime);
	if (RegenAccumulatorSeconds < PassiveRegenIntervalSeconds)
	{
		return;
	}

	const float Step = RegenAccumulatorSeconds;
	RegenAccumulatorSeconds = 0.f;

	if (RegenBoostRemainingSeconds > 0.f)
	{
		RegenBoostRemainingSeconds = FMath::Max(0.f, RegenBoostRemainingSeconds - Step);
		if (RegenBoostRemainingSeconds <= 0.f)
		{
			RegenBoostMultiplier = 1.f;
		}
	}

	const float EffectiveMult = FMath::Clamp(RegenBoostMultiplier, 0.f, 100.f);
	const float RegenDelta = PassiveRegenRatePerSecond * Step * EffectiveMult;
	if (RegenDelta <= 0.f)
	{
		return;
	}

	bool bAnyChanged = false;
	auto RegenPart = [&](const EBTZBodyPart Part)
	{
		if (IsRegenLockedForPart(Part))
		{
			return;
		}

		FBTZBodyPartHealth& P = ResolvePartRef(BodyHealth, Part);
		if (P.Current <= 0.f)
		{
			return;
		}
		if (P.Current >= P.Max)
		{
			return;
		}

		const float Old = P.Current;
		P.Current = FMath::Clamp(P.Current + RegenDelta, 0.f, P.Max);
		bAnyChanged |= !FMath::IsNearlyEqual(Old, P.Current);
	};

	RegenPart(EBTZBodyPart::Head);
	RegenPart(EBTZBodyPart::Thorax);
	RegenPart(EBTZBodyPart::Stomach);
	RegenPart(EBTZBodyPart::LeftArm);
	RegenPart(EBTZBodyPart::RightArm);
	RegenPart(EBTZBodyPart::LeftLeg);
	RegenPart(EBTZBodyPart::RightLeg);

	if (bAnyChanged)
	{
		OnHealthChanged.Broadcast();
	}
}

void UBTZHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	// Server is authoritative; initialize runtime health from editable defaults.
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		Normalize(DefaultBodyHealth);
		BodyHealth = DefaultBodyHealth;
		RegenLockMask = 0;
		MedicalStatusMask = 0;
		LastDamageTimeSeconds = -1.f;
		RegenAccumulatorSeconds = 0.f;
		RegenBoostMultiplier = 1.f;
		RegenBoostRemainingSeconds = 0.f;
	}
}

void UBTZHealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UBTZHealthComponent, BodyHealth);
	DOREPLIFETIME(UBTZHealthComponent, RegenLockMask);
	DOREPLIFETIME(UBTZHealthComponent, MedicalStatusMask);
}

void UBTZHealthComponent::OnRep_BodyHealth()
{
	OnHealthChanged.Broadcast();
}

void UBTZHealthComponent::OnRep_RegenLockMask()
{
	OnHealthChanged.Broadcast();
}

void UBTZHealthComponent::OnRep_MedicalStatusMask()
{
	OnHealthChanged.Broadcast();
}

bool UBTZHealthComponent::IsPartEligibleForRegenLock(const EBTZBodyPart Part)
{
	return Part == EBTZBodyPart::Stomach
		|| Part == EBTZBodyPart::LeftArm
		|| Part == EBTZBodyPart::RightArm
		|| Part == EBTZBodyPart::LeftLeg
		|| Part == EBTZBodyPart::RightLeg;
}

uint8 UBTZHealthComponent::PartToLockBit(const EBTZBodyPart Part)
{
	switch (Part)
	{
	case EBTZBodyPart::Stomach: return 1 << 0;
	case EBTZBodyPart::LeftArm: return 1 << 1;
	case EBTZBodyPart::RightArm: return 1 << 2;
	case EBTZBodyPart::LeftLeg: return 1 << 3;
	case EBTZBodyPart::RightLeg: return 1 << 4;
	default: return 0;
	}
}

uint8 UBTZHealthComponent::StatusToBit(const EBTZMedicalStatus Status)
{
	switch (Status)
	{
	case EBTZMedicalStatus::BleedingWeak: return 1 << 0;
	case EBTZMedicalStatus::BleedingStrong: return 1 << 1;
	case EBTZMedicalStatus::Fracture: return 1 << 2;
	case EBTZMedicalStatus::Pain: return 1 << 3;
	default: return 0;
	}
}

bool UBTZHealthComponent::IsRegenLockedForPart(const EBTZBodyPart Part) const
{
	const uint8 Bit = PartToLockBit(Part);
	if (Bit == 0)
	{
		return false;
	}
	return (RegenLockMask & Bit) != 0;
}

TArray<EBTZBodyPart> UBTZHealthComponent::GetLockedZeroParts() const
{
	TArray<EBTZBodyPart> Out;

	auto Check = [&](const EBTZBodyPart Part)
	{
		if (!IsRegenLockedForPart(Part))
		{
			return;
		}
		const FBTZBodyPartHealth& P = ResolvePartRefConst(BodyHealth, Part);
		if (P.Current <= 0.f)
		{
			Out.Add(Part);
		}
	};

	Check(EBTZBodyPart::Stomach);
	Check(EBTZBodyPart::LeftArm);
	Check(EBTZBodyPart::RightArm);
	Check(EBTZBodyPart::LeftLeg);
	Check(EBTZBodyPart::RightLeg);
	return Out;
}

bool UBTZHealthComponent::HasMedicalStatus(const EBTZMedicalStatus Status) const
{
	const uint8 Bit = StatusToBit(Status);
	if (Bit == 0)
	{
		return false;
	}
	return (MedicalStatusMask & Bit) != 0;
}

float UBTZHealthComponent::GetMedicalMovementSpeedMultiplier() const
{
	float Mult = 1.f;
	if (HasMedicalStatus(EBTZMedicalStatus::Pain))
	{
		Mult *= FMath::Clamp(PainMoveSpeedMultiplier, 0.f, 10.f);
	}
	if (HasMedicalStatus(EBTZMedicalStatus::Fracture))
	{
		Mult *= FMath::Clamp(FractureMoveSpeedMultiplier, 0.f, 10.f);
	}
	return Mult;
}

void UBTZHealthComponent::SetDefaults(FBTZCharacterBodyHealth& H, float Max, float Current)
{
	auto Init = [&](FBTZBodyPartHealth& P)
	{
		P.Max = Max;
		P.Current = FMath::Clamp(Current, 0.f, Max);
	};

	Init(H.Head);
	Init(H.Thorax);
	Init(H.Stomach);
	Init(H.LeftArm);
	Init(H.RightArm);
	Init(H.LeftLeg);
	Init(H.RightLeg);
}

void UBTZHealthComponent::Normalize(FBTZCharacterBodyHealth& H)
{
	auto ClampPart = [&](FBTZBodyPartHealth& P)
	{
		P.Max = FMath::Max(0.f, P.Max);
		P.Current = FMath::Clamp(P.Current, 0.f, P.Max);
	};
	ClampPart(H.Head);
	ClampPart(H.Thorax);
	ClampPart(H.Stomach);
	ClampPart(H.LeftArm);
	ClampPart(H.RightArm);
	ClampPart(H.LeftLeg);
	ClampPart(H.RightLeg);
}

float UBTZHealthComponent::GetTotalHealth() const
{
	return BodyHealth.Head.Current
		+ BodyHealth.Thorax.Current
		+ BodyHealth.Stomach.Current
		+ BodyHealth.LeftArm.Current
		+ BodyHealth.RightArm.Current
		+ BodyHealth.LeftLeg.Current
		+ BodyHealth.RightLeg.Current;
}

float UBTZHealthComponent::GetMaxTotalHealth() const
{
	return BodyHealth.Head.Max
		+ BodyHealth.Thorax.Max
		+ BodyHealth.Stomach.Max
		+ BodyHealth.LeftArm.Max
		+ BodyHealth.RightArm.Max
		+ BodyHealth.LeftLeg.Max
		+ BodyHealth.RightLeg.Max;
}

void UBTZHealthComponent::AuthorityResetToDefaults()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	Normalize(DefaultBodyHealth);
	BodyHealth = DefaultBodyHealth;
	RegenLockMask = 0;
	MedicalStatusMask = 0;
	LastDamageTimeSeconds = -1.f;
	RegenAccumulatorSeconds = 0.f;
	RegenBoostMultiplier = 1.f;
	RegenBoostRemainingSeconds = 0.f;
	BleedingAccumulatorSeconds = 0.f;
	OnHealthChanged.Broadcast();
}

FBTZBodyPartHealth& UBTZHealthComponent::ResolvePartRef(FBTZCharacterBodyHealth& H, EBTZBodyPart Part)
{
	switch (Part)
	{
	case EBTZBodyPart::Head: return H.Head;
	case EBTZBodyPart::Thorax: return H.Thorax;
	case EBTZBodyPart::Stomach: return H.Stomach;
	case EBTZBodyPart::LeftArm: return H.LeftArm;
	case EBTZBodyPart::RightArm: return H.RightArm;
	case EBTZBodyPart::LeftLeg: return H.LeftLeg;
	case EBTZBodyPart::RightLeg: return H.RightLeg;
	default: return H.Thorax;
	}
}

const FBTZBodyPartHealth& UBTZHealthComponent::ResolvePartRefConst(const FBTZCharacterBodyHealth& H, EBTZBodyPart Part)
{
	return ResolvePartRef(const_cast<FBTZCharacterBodyHealth&>(H), Part);
}

void UBTZHealthComponent::AuthorityRestoreAfterRevive(const float HealthRatio)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	const float Ratio = FMath::Clamp(HealthRatio, 0.01f, 1.f);
	auto RestorePart = [&](FBTZBodyPartHealth& P)
	{
		P.Current = FMath::Clamp(P.Max * Ratio, 0.f, P.Max);
	};

	RestorePart(BodyHealth.Head);
	RestorePart(BodyHealth.Thorax);
	RestorePart(BodyHealth.Stomach);
	RestorePart(BodyHealth.LeftArm);
	RestorePart(BodyHealth.RightArm);
	RestorePart(BodyHealth.LeftLeg);
	RestorePart(BodyHealth.RightLeg);
	RegenLockMask = 0;
	MedicalStatusMask = 0;
	LastDamageTimeSeconds = -1.f;
	RegenAccumulatorSeconds = 0.f;
	RegenBoostMultiplier = 1.f;
	RegenBoostRemainingSeconds = 0.f;
	BleedingAccumulatorSeconds = 0.f;
	OnHealthChanged.Broadcast();
}

void UBTZHealthComponent::AuthorityApplyDamage(EBTZBodyPart HitPart, const FBTZDamageSpec& Spec, AActor* DamageCauser)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	ABTZBaseCharacter* Char = Cast<ABTZBaseCharacter>(GetOwner());
	if (!Char)
	{
		return;
	}

	// Finish kill: any damage while knocked down → instant death.
	if (Char->IsKnockedDown())
	{
		Char->AuthorityDie(DamageCauser);
		return;
	}

	if (Char->IsDead())
	{
		return;
	}

	// Armor is a stub for now: caller should gate, but keep safety.
	if (Spec.DamageHuman <= 0.f)
	{
		return;
	}

	// Faction/species does not block damage (friendly fire allowed). AI uses attitude separately.

	// +-5% random around DamageHuman as requested.
	static uint32 DamageCounter = 0;
	++DamageCounter;
	const int32 OwnerId = GetOwner() ? GetOwner()->GetUniqueID() : 0;
	const int32 CauserId = DamageCauser ? DamageCauser->GetUniqueID() : 0;
	FRandomStream Rand((uint32)(OwnerId ^ CauserId ^ (int32)DamageCounter));
	const float Mult = 1.f + Rand.FRandRange(-0.05f, 0.05f);
	float Remaining = FMath::Max(0.f, Spec.DamageHuman * Mult);
	if (Remaining <= 0.f)
	{
		return;
	}

	// --- Medical statuses from the damage source (ammo/explosion/etc.) ---
	// Server-authoritative and applies to players and bots equally (same HealthComponent).
	auto RollChance = [&](const float Chance01) -> bool
	{
		const float C = FMath::Clamp(Chance01, 0.f, 1.f);
		return (C > 0.f) && (Rand.FRand() <= C);
	};

	// Split generic bleeding into weak/strong (tunable, data-driven later).
	// Strong is rarer; if both "hit", strong wins.
	const float Bleed = FMath::Clamp(Spec.BleedingChance, 0.f, 1.f);
	const float StrongChance = FMath::Clamp(Bleed * 0.25f, 0.f, 1.f);
	const float WeakChance = FMath::Clamp(Bleed * 0.75f, 0.f, 1.f);

	if (RollChance(StrongChance))
	{
		AuthorityAddMedicalStatus(EBTZMedicalStatus::BleedingStrong);
		AuthorityRemoveMedicalStatus(EBTZMedicalStatus::BleedingWeak);
	}
	else if (!HasMedicalStatus(EBTZMedicalStatus::BleedingStrong) && RollChance(WeakChance))
	{
		AuthorityAddMedicalStatus(EBTZMedicalStatus::BleedingWeak);
	}

	if (RollChance(Spec.FractureChance))
	{
		AuthorityAddMedicalStatus(EBTZMedicalStatus::Fracture);
	}

	if (RollChance(Spec.PainChance))
	{
		AuthorityAddMedicalStatus(EBTZMedicalStatus::Pain);
	}

	FBTZBodyPartHealth& Hit = ResolvePartRef(BodyHealth, HitPart);
	const float OldHit = Hit.Current;
	const float HitTake = FMath::Min(Remaining, FMath::Max(0.f, Hit.Current));
	Hit.Current = FMath::Clamp(Hit.Current - HitTake, 0.f, Hit.Max);
	Remaining -= HitTake;

	// Regen lock: if stomach/limb reached 0 due to damage, block passive regen until restored with a special item.
	if (IsPartEligibleForRegenLock(HitPart) && OldHit > 0.f && Hit.Current <= 0.f)
	{
		RegenLockMask |= PartToLockBit(HitPart);
	}

	// Overflow: distribute evenly across the other parts.
	if (Remaining > 0.f)
	{
		TArray<EBTZBodyPart, TInlineAllocator<7>> Parts;
		Parts = {
			EBTZBodyPart::Head,
			EBTZBodyPart::Thorax,
			EBTZBodyPart::Stomach,
			EBTZBodyPart::LeftArm,
			EBTZBodyPart::RightArm,
			EBTZBodyPart::LeftLeg,
			EBTZBodyPart::RightLeg
		};
		Parts.Remove(HitPart);

		const float Per = Remaining / (float)FMath::Max(1, Parts.Num());
		for (const EBTZBodyPart P : Parts)
		{
			FBTZBodyPartHealth& PartH = ResolvePartRef(BodyHealth, P);
			const float Old = PartH.Current;
			PartH.Current = FMath::Clamp(PartH.Current - Per, 0.f, PartH.Max);

			if (IsPartEligibleForRegenLock(P) && Old > 0.f && PartH.Current <= 0.f)
			{
				RegenLockMask |= PartToLockBit(P);
			}
		}
	}

	LastDamageTimeSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;

	OnHealthChanged.Broadcast();

	// Notify AI controller about being under fire (even if attacker is behind / not in sight).
	if (Char)
	{
		auto ResolveAttacker = [&](AActor* Causer) -> AActor*
		{
			if (!Causer) return nullptr;
			AActor* A = Causer->GetOwner();
			if (!A)
			{
				A = Causer->GetInstigator();
			}
			if (AController* C = Cast<AController>(A))
			{
				if (APawn* P = C->GetPawn())
				{
					A = P;
				}
			}
			if (!A)
			{
				if (APawn* P = Causer->GetInstigator())
				{
					A = P;
				}
			}
			return A;
		};
		AActor* Attacker = ResolveAttacker(DamageCauser);
		if (ABTZAIController* AIC = Cast<ABTZAIController>(Char->GetController()))
		{
			if (IsValid(Attacker) && Attacker != Char)
			{
				AIC->AuthorityNotifyUnderFire(Attacker, DamageCauser ? DamageCauser->GetActorLocation() : Char->GetActorLocation());
			}
		}
	}

	// Lethal conditions (server authoritative).
	const float Total = GetTotalHealth();
	const bool bHeadLethal = (HitPart == EBTZBodyPart::Head && BodyHealth.Head.Current <= 0.f);
	const bool bKnockdownLethal = (Total <= 0.f) || (BodyHealth.Thorax.Current <= 0.f);

	if (bHeadLethal)
	{
		Char->AuthorityDie(DamageCauser);
		return;
	}

	if (bKnockdownLethal)
	{
		const UBTZKnockdownSettings* Settings = GetDefault<UBTZKnockdownSettings>();
		if (const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(Char))
		{
			if (Settings && Settings->AuthorityRollBotKnockdown(Bot, DamageCauser))
			{
				Char->AuthorityEnterKnockdown(DamageCauser);
			}
			else
			{
				Char->AuthorityDie(DamageCauser);
			}
		}
		else
		{
			Char->AuthorityEnterKnockdown(DamageCauser);
		}
	}
}

void UBTZHealthComponent::AuthorityUnlockRegenForPart(const EBTZBodyPart Part)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	const uint8 Bit = PartToLockBit(Part);
	if (Bit == 0)
	{
		return;
	}

	RegenLockMask &= ~Bit;
	OnHealthChanged.Broadcast();
}

void UBTZHealthComponent::AuthorityRestoreDestroyedPartForRegen(const EBTZBodyPart Part, const float StartHealthRatio)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	if (!IsPartEligibleForRegenLock(Part))
	{
		return;
	}

	FBTZBodyPartHealth& P = ResolvePartRef(BodyHealth, Part);
	if (P.Max <= 0.f)
	{
		return;
	}

	// Only intended for the "destroyed" case; avoid being a generic heal.
	if (P.Current > 0.f)
	{
		return;
	}

	const float Ratio = FMath::Clamp(StartHealthRatio, 0.01f, 1.f);
	const float StartHp = FMath::Clamp(P.Max * Ratio, 1.f, P.Max);
	P.Current = StartHp;

	AuthorityUnlockRegenForPart(Part);
	OnHealthChanged.Broadcast();
}

void UBTZHealthComponent::AuthorityApplyRegenBoost(const float Multiplier, const float DurationSeconds)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	RegenBoostMultiplier = FMath::Max(0.f, Multiplier);
	RegenBoostRemainingSeconds = FMath::Max(0.f, DurationSeconds);
}

void UBTZHealthComponent::AuthorityAddMedicalStatus(const EBTZMedicalStatus Status)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	const uint8 Bit = StatusToBit(Status);
	if (Bit == 0)
	{
		return;
	}

	MedicalStatusMask |= Bit;
	OnHealthChanged.Broadcast();
}

void UBTZHealthComponent::AuthorityRemoveMedicalStatus(const EBTZMedicalStatus Status)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	const uint8 Bit = StatusToBit(Status);
	if (Bit == 0)
	{
		return;
	}

	MedicalStatusMask &= ~Bit;
	OnHealthChanged.Broadcast();
}

