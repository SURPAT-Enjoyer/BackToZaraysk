#include "BackToZaraysk/Narrative/BTZNarrativeEffects.h"

#include "BackToZaraysk/Narrative/BTZNarrativeSubsystem.h"
#include "BackToZaraysk/Narrative/Dialogue/BTZDialogueSession.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestDefinition.h"
#include "BackToZaraysk/Narrative/Quest/BTZQuestRegistry.h"
#include "BackToZaraysk/Characters/BTZBaseCharacter.h"
#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "BackToZaraysk/Characters/PlayerCharacter.h"
#include "BackToZaraysk/Narrative/Components/BTZNarrativeParticipantComponent.h"
#include "BackToZaraysk/Trade/BTZShopSubsystem.h"
#include "BackToZaraysk/GameData/Items/Test/PickupBase.h"
#include "BackToZaraysk/Inventory/InventoryComponent.h"
#include "BackToZaraysk/Inventory/InventoryItemData.h"

namespace BTZNarrativeRewardPrivate
{
	static UInventoryItemData* CreateItemFromPickup(UObject* Outer, const TSubclassOf<APickupBase> PickupBlueprintClass)
	{
		if (!Outer || !PickupBlueprintClass)
		{
			return nullptr;
		}

		APickupBase* PickupCDO = PickupBlueprintClass->GetDefaultObject<APickupBase>();
		if (!PickupCDO || !PickupCDO->ItemClass)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Narrative] GiveReward: pickup '%s' has no ItemClass."),
				*PickupBlueprintClass->GetName());
			return nullptr;
		}

		UInventoryItemData* Item = NewObject<UInventoryItemData>(Outer, PickupCDO->ItemClass);
		if (!Item)
		{
			return nullptr;
		}

		PickupCDO->SyncActorDefaultsToItemInstance(Item);
		Item->AuthoritativePickupActorClass = PickupBlueprintClass;
		return Item;
	}

	static int32 GetMaxStack(const UInventoryItemData* Item)
	{
		if (const UMoneyItemData* Money = Cast<UMoneyItemData>(Item))
		{
			return FMath::Max(1, Money->MaxStack);
		}
		if (const UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(Item))
		{
			return FMath::Max(1, Ammo->MaxStack);
		}
		return 1;
	}

	static void SetCurrentStack(UInventoryItemData* Item, const int32 Stack)
	{
		if (UMoneyItemData* Money = Cast<UMoneyItemData>(Item))
		{
			Money->CurrentStack = FMath::Max(1, Stack);
			return;
		}
		if (UAmmoBaseItemData* Ammo = Cast<UAmmoBaseItemData>(Item))
		{
			Ammo->CurrentStack = FMath::Max(1, Stack);
		}
	}

	static ABTZBaseCharacter* ResolveRewardRecipient(const FBTZNarrativeContext& Context)
	{
		if (ABTZBaseCharacter* Instigator = Context.InstigatorPlayer.Get())
		{
			return Instigator;
		}
		for (const TObjectPtr<ABTZBaseCharacter>& Participant : Context.Participants)
		{
			if (Participant)
			{
				return Participant.Get();
			}
		}
		return nullptr;
	}

	static UInventoryComponent* ResolveInventory(ABTZBaseCharacter* Character)
	{
		if (!Character)
		{
			return nullptr;
		}
		if (APlayerCharacter* Player = Cast<APlayerCharacter>(Character))
		{
			if (Player->InventoryComponent)
			{
				return Player->InventoryComponent;
			}
		}
		return Character->FindComponentByClass<UInventoryComponent>();
	}

	static void AuthorityGrantRewardItems(const FBTZNarrativeContext& Context, const TArray<FBTZQuestRewardItem>& Rewards)
	{
		ABTZBaseCharacter* Recipient = ResolveRewardRecipient(Context);
		UInventoryComponent* Inventory = ResolveInventory(Recipient);
		if (!Inventory || !Inventory->GetOwner() || !Inventory->GetOwner()->HasAuthority())
		{
			UE_LOG(LogTemp, Warning, TEXT("[Narrative] GiveReward skipped: no authority inventory for recipient."));
			return;
		}

		AActor* Outer = Inventory->GetOwner();
		int32 GrantedStacks = 0;
		int32 DroppedStacks = 0;

		for (const FBTZQuestRewardItem& Entry : Rewards)
		{
			if (!Entry.PickupBlueprintClass || Entry.Quantity <= 0)
			{
				continue;
			}

			int32 Remaining = Entry.Quantity;
			while (Remaining > 0)
			{
				UInventoryItemData* Item = CreateItemFromPickup(Outer, Entry.PickupBlueprintClass);
				if (!Item)
				{
					break;
				}

				const int32 MaxStack = GetMaxStack(Item);
				const int32 Take = FMath::Min(Remaining, MaxStack);
				SetCurrentStack(Item, Take);
				Remaining -= Take;

				// Full pickup path (including backpack grids). ReloadPriority omits backpack.
				if (Inventory->TryPickupItem(Item))
				{
					++GrantedStacks;
					continue;
				}

				// TryPickupItem already RegisterInventoryItemForReplication'd the item (Outer=owner).
				Item->AuthoritativePickupActorClass = Entry.PickupBlueprintClass;

				if (Inventory->AuthorityDropItemToWorld(Item))
				{
					++DroppedStacks;
					UE_LOG(LogTemp, Log, TEXT("[Narrative] GiveReward: no grid space, dropped '%s' x%d to world."),
						*Entry.PickupBlueprintClass->GetName(),
						Take);
				}
				else
				{
					UE_LOG(LogTemp, Error, TEXT("[Narrative] GiveReward: failed to place AND drop '%s' x%d — item lost."),
						*Entry.PickupBlueprintClass->GetName(),
						Take);
					break;
				}
			}
		}

		if (GrantedStacks > 0 || DroppedStacks > 0)
		{
			Inventory->PushInventoryReplicationNow();
			UE_LOG(LogTemp, Log, TEXT("[Narrative] GiveReward done: placed=%d dropped=%d entries=%d"),
				GrantedStacks,
				DroppedStacks,
				Rewards.Num());
		}
	}
}

void UBTZNarrativeEffectLibrary::AuthorityApplyAll(
	const FBTZNarrativeContext& Context,
	const TArray<FBTZNarrativeEffect>& Effects,
	UBTZDialogueSession* ActiveSession)
{
	for (const FBTZNarrativeEffect& Effect : Effects)
	{
		AuthorityApply(Context, Effect, ActiveSession);
	}
}

void UBTZNarrativeEffectLibrary::AuthorityApply(
	const FBTZNarrativeContext& Context,
	const FBTZNarrativeEffect& Effect,
	UBTZDialogueSession* ActiveSession)
{
	if (!Context.Narrative)
	{
		return;
	}

	UBTZNarrativeSubsystem* Narrative = Context.Narrative;

	switch (Effect.Type)
	{
	case EBTZNarrativeEffectType::SetFact:
	{
		FBTZFactId FactId;
		FactId.Value = Effect.ParamA;
		if (Effect.bBoolParam)
		{
			Narrative->AuthoritySetFact(FactId, true, Effect.IntParam);
		}
		else
		{
			Narrative->AuthoritySetFact(FactId, false, Effect.IntParam);
		}
		break;
	}

	case EBTZNarrativeEffectType::ClearFact:
	{
		FBTZFactId FactId;
		FactId.Value = Effect.ParamA;
		Narrative->AuthorityClearFact(FactId);
		break;
	}

	case EBTZNarrativeEffectType::StartQuest:
	{
		FBTZQuestId QuestId;
		QuestId.Value = Effect.ParamA;
		Narrative->AuthorityStartQuest(QuestId, &Context);
		break;
	}

	case EBTZNarrativeEffectType::AdvanceQuest:
	{
		FBTZQuestId QuestId;
		QuestId.Value = Effect.ParamA;
		Narrative->AuthorityAdvanceQuest(QuestId, Effect.IntParam, Effect.ParamB, 1);
		break;
	}

	case EBTZNarrativeEffectType::CompleteQuest:
	{
		FBTZQuestId QuestId;
		QuestId.Value = Effect.ParamA;
		Narrative->AuthorityCompleteQuest(QuestId, &Context);
		break;
	}

	case EBTZNarrativeEffectType::FailQuest:
	{
		FBTZQuestId QuestId;
		QuestId.Value = Effect.ParamA;
		Narrative->AuthorityFailQuest(QuestId);
		break;
	}

	case EBTZNarrativeEffectType::AddReputation:
	{
		const EBTZFactionId Faction = static_cast<EBTZFactionId>(Effect.IntParam);
		Narrative->AuthorityAddReputation(Faction, FCString::Atoi(*Effect.ParamA.ToString()));
		break;
	}

	case EBTZNarrativeEffectType::EndDialogue:
		if (ActiveSession)
		{
			ActiveSession->AuthorityEndSession();
		}
		break;

	case EBTZNarrativeEffectType::OpenShop:
	{
		ABTZPlayerController* ShopController = nullptr;
		if (ABTZBaseCharacter* Initiator = Context.InstigatorPlayer.Get())
		{
			ShopController = Cast<ABTZPlayerController>(Initiator->GetController());
		}
		if (!ShopController && Context.Participants.Num() > 0)
		{
			if (ABTZBaseCharacter* Participant = Context.Participants[0].Get())
			{
				ShopController = Cast<ABTZPlayerController>(Participant->GetController());
			}
		}

		UBTZShopDefinition* ShopDef = nullptr;
		if (Context.DialogueTarget)
		{
			if (const UBTZNarrativeParticipantComponent* Participant =
				Context.DialogueTarget->FindComponentByClass<UBTZNarrativeParticipantComponent>())
			{
				ShopDef = Participant->ShopDefinition;
			}
		}

		if (ShopController && ShopDef && Context.DialogueTarget && Context.World)
		{
			if (UBTZShopSubsystem* Shop = UBTZShopSubsystem::Get(Context.World))
			{
				Shop->AuthorityOpenShop(ShopController, Context.DialogueTarget, ShopDef);
			}
		}
		break;
	}

	case EBTZNarrativeEffectType::GiveReward:
		BTZNarrativeRewardPrivate::AuthorityGrantRewardItems(Context, Effect.RewardItems);
		break;

	default:
		break;
	}
}
