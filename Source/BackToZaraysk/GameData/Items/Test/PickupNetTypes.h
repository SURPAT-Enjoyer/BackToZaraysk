#pragma once

#include "CoreMinimal.h"
#include "PickupNetTypes.generated.h"

/** Авторитетное состояние пикапа для сети: минимум 30 Гц, приоритет — сервер. */
USTRUCT(BlueprintType)
struct BACKTOZARAYSK_API FPickupAuthoritativeSnapshot
{
	GENERATED_BODY()

	/** Монотонно растёт на сервере при каждом push (упорядочивание кадров на клиенте). */
	UPROPERTY()
	uint32 Sequence = 0;

	UPROPERTY()
	FVector_NetQuantize100 Location = FVector::ZeroVector;

	UPROPERTY()
	FRotator Rotation = FRotator::ZeroRotator;

	/** см/с (линейная скорость корня меша в мире). */
	UPROPERTY()
	FVector_NetQuantize100 LinearVelocityCmPerSec = FVector::ZeroVector;

	/** град/с (угловая скорость физики). */
	UPROPERTY()
	FVector_NetQuantize100 AngularVelocityDegPerSec = FVector::ZeroVector;

	/** Для экипировки в мире: надет на персонажа (AEquipmentBase). */
	UPROPERTY()
	bool bEquipped = false;

	/** Версия содержимого хранилищ/модов (хеш дерева ItemInstance). */
	UPROPERTY()
	uint32 StorageContentVersion = 0;

	/** Идентификатор инстанса на сервере (для сопоставления субобъекта). */
	UPROPERTY()
	uint32 ItemInstanceServerKey = 0;
};
