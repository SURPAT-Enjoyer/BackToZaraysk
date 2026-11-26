#include "BackToZaraysk/AI/Economy/BTZBotTradeComponent.h"

#include "BackToZaraysk/AI/BTZBotCharacter.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumAnchor.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumAnchorMotivation.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumAgentRecord.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSettings.h"
#include "BackToZaraysk/AI/Continuum/BTZContinuumSubsystem.h"
#include "BackToZaraysk/AI/Economy/BTZBotTradePlanner.h"
#include "BackToZaraysk/AI/Economy/BTZBotQuestSubsystem.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Narrative/Components/BTZNarrativeParticipantComponent.h"
#include "BackToZaraysk/Trade/BTZShopSubsystem.h"
#include "BackToZaraysk/Trade/BTZShopTypes.h"

UBTZBotTradeComponent::UBTZBotTradeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.5f;
}

void UBTZBotTradeComponent::BeginPlay()
{
	Super::BeginPlay();
	TradeEvalAccum = 0.f;
}

void UBTZBotTradeComponent::TickComponent(
	const float DeltaTime,
	const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}

	ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(Owner);
	if (!Bot || Bot->IsDead() || Bot->IsContinuumSuspended() || IsStoryCriticalBot())
	{
		return;
	}

	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Settings || !Settings->bEnableBotTrade)
	{
		return;
	}

	TradeEvalAccum += DeltaTime;
	if (TradeEvalAccum < Settings->BotTradeEvaluationIntervalSec)
	{
		return;
	}
	TradeEvalAccum = 0.f;

	if (!CanTradeNow())
	{
		return;
	}

	UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(GetWorld());
	if (!Continuum)
	{
		return;
	}

	ABTZContinuumAnchor* Anchor = Continuum->ResolveAnchorForAgent(Bot);
	if (!Anchor)
	{
		return;
	}

	AActor* Vendor = nullptr;
	UBTZShopDefinition* Shop = nullptr;
	if (!Anchor->ResolveTradeVendor(Vendor, Shop))
	{
		return;
	}

	const EBTZContinuumAnchorJobHint JobHint =
		UBTZContinuumAnchorMotivation::GetEffectiveJobHint(*Anchor, GetWorld(), *Settings);
	const bool bScheduledTrade = JobHint == EBTZContinuumAnchorJobHint::Trade;
	if (!bScheduledTrade && !WantsToVisitTrader())
	{
		return;
	}

	if (!IsAtTradeLocation(Bot, Vendor, Anchor))
	{
		return;
	}

	if (AuthorityTryExecuteTradeAtVendor(Vendor, Shop))
	{
		AuthorityMarkTradeCompleted(Bot);
		if (FBTZContinuumAgentRecord* Record = Continuum->FindMutableAgentRecord(Bot->GetContinuumAgentId()))
		{
			UBTZBotQuestSubsystem::AuthorityNotifyBotVisitedVendor(*Record, Vendor, GetWorld());
			UBTZBotQuestSubsystem::AuthorityTryOfferQuestAtVendor(*Record, Vendor, GetWorld());
			UBTZBotQuestSubsystem::AuthoritySyncOnlineMotivationFromRecord(*Record, Bot);
		}
	}
}

bool UBTZBotTradeComponent::IsStoryCriticalBot() const
{
	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetOwner());
	if (!Bot)
	{
		return false;
	}
	if (const UBTZNarrativeParticipantComponent* Narrative = Bot->NarrativeParticipantComponent)
	{
		if (Narrative->bStoryCritical)
		{
			return true;
		}
	}
	if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(GetWorld()))
	{
		FBTZContinuumAgentRecord RecordCopy;
		if (Continuum->TryGetAgentRecord(Bot->GetContinuumAgentId(), RecordCopy))
		{
			return RecordCopy.bStoryCritical;
		}
	}
	return false;
}

bool UBTZBotTradeComponent::WantsToVisitTrader() const
{
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Settings || !Settings->bEnableBotTrade || !CanTradeNow())
	{
		return false;
	}

	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetOwner());
	if (!Bot)
	{
		return false;
	}

	UInventoryComponent* Inventory = Bot->FindComponentByClass<UInventoryComponent>();
	if (!Inventory)
	{
		return false;
	}

	UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(GetWorld());
	ABTZContinuumAnchor* Anchor = Continuum ? Continuum->ResolveAnchorForAgent(Bot) : nullptr;
	if (!Anchor)
	{
		return false;
	}

	AActor* Vendor = nullptr;
	UBTZShopDefinition* Shop = nullptr;
	if (!Anchor->ResolveTradeVendor(Vendor, Shop))
	{
		return false;
	}

	return UBTZBotTradePlanner::EvaluateNeedsTradeVisit(Inventory, Shop, *Settings);
}

bool UBTZBotTradeComponent::CanTradeNow() const
{
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Settings)
	{
		return false;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const double Now = World->GetTimeSeconds();
	if (LastLocalTradeTimeSeconds > 0.0
		&& (Now - LastLocalTradeTimeSeconds) < Settings->BotTradeCooldownSec)
	{
		return false;
	}

	const ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetOwner());
	if (!Bot)
	{
		return false;
	}

	if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(World))
	{
		FBTZContinuumAgentRecord RecordCopy;
		if (Continuum->TryGetAgentRecord(Bot->GetContinuumAgentId(), RecordCopy))
		{
			if (RecordCopy.LastTradeTimeSeconds > 0.0
				&& (Now - RecordCopy.LastTradeTimeSeconds) < Settings->BotTradeCooldownSec)
			{
				return false;
			}
		}
	}

	return true;
}

bool UBTZBotTradeComponent::IsAtTradeLocation(
	const ABTZBotCharacter* Bot,
	AActor* Vendor,
	const ABTZContinuumAnchor* Anchor) const
{
	if (!Bot)
	{
		return false;
	}

	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	const float ArrivalRadius = Settings ? Settings->BotTradeArrivalRadiusCm : 250.f;
	const FVector BotLoc = Bot->GetActorLocation();
	const FVector TargetLoc = Vendor ? Vendor->GetActorLocation()
		: (Anchor ? Anchor->GetAnchorCenter() : BotLoc);
	return FVector::Dist2D(BotLoc, TargetLoc) <= ArrivalRadius;
}

bool UBTZBotTradeComponent::AuthorityTryExecuteTradeAtVendor(
	AActor* Vendor,
	UBTZShopDefinition* ShopDefinition)
{
	ABTZBotCharacter* Bot = Cast<ABTZBotCharacter>(GetOwner());
	if (!Bot || !Vendor || !ShopDefinition)
	{
		return false;
	}

	UInventoryComponent* Inventory = Bot->FindComponentByClass<UInventoryComponent>();
	UBTZShopSubsystem* Shop = UBTZShopSubsystem::Get(GetWorld());
	const UBTZContinuumSettings* Settings = UBTZContinuumSettings::Get();
	if (!Inventory || !Shop || !Settings)
	{
		return false;
	}

	FBTZBotTradePlan Plan;
	if (!UBTZBotTradePlanner::BuildTradePlan(Shop, Inventory, Vendor, ShopDefinition, *Settings, Plan))
	{
		return false;
	}

	FBTZShopTraderContext TraderContext;
	TraderContext.Inventory = Inventory;
	TraderContext.Trader = Bot;
	TraderContext.Vendor = Vendor;
	TraderContext.ShopDefinition = ShopDefinition;
	TraderContext.TraderFaction = Bot->GetFactionId();
	if (const FBTZContinuumAgentId AgentId = Bot->GetContinuumAgentId(); AgentId.IsValid())
	{
		TraderContext.LifetimeActorKey = UBTZShopSubsystem::MakeBotTraderLifetimeKey(AgentId.Value);
	}

	bool bDidAnything = false;

	if (Plan.ItemsToSell.Num() > 0)
	{
		bDidAnything |= Shop->AuthorityTraderSellItems(TraderContext, Plan.ItemsToSell);
	}

	for (const FBTZBotTradeBuyRequest& BuyReq : Plan.BuyRequests)
	{
		if (BuyReq.RowId.IsNone() || BuyReq.Count <= 0)
		{
			continue;
		}
		bDidAnything |= Shop->AuthorityTraderBuyItem(TraderContext, BuyReq.RowId, BuyReq.Count);
	}

	return bDidAnything;
}

void UBTZBotTradeComponent::AuthorityMarkTradeCompleted(ABTZBotCharacter* Bot)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	LastLocalTradeTimeSeconds = Now;

	if (!Bot)
	{
		return;
	}

	if (UBTZContinuumSubsystem* Continuum = UBTZContinuumSubsystem::Get(World))
	{
		Continuum->AuthoritySetAgentLastTradeTime(Bot->GetContinuumAgentId(), Now);
	}
}
