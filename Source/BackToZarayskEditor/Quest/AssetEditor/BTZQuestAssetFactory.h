// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Factories/Factory.h"
#include "BTZQuestAssetFactory.generated.h"

UCLASS()
class UBTZQuestAssetFactory : public UFactory
{
	GENERATED_BODY()

public:
	UBTZQuestAssetFactory(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual UObject* FactoryCreateNew(
		UClass* InClass,
		UObject* InParent,
		FName InName,
		EObjectFlags Flags,
		UObject* Context,
		FFeedbackContext* Warn) override;

	virtual bool ShouldShowInNewMenu() const override { return true; }
	virtual FText GetDisplayName() const override;
	virtual uint32 GetMenuCategories() const override;
};
