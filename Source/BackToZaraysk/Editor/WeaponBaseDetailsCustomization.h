// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"

class AEquipmentBase;

class FWeaponBaseDetailsCustomization : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance() { return MakeShared<FWeaponBaseDetailsCustomization>(); }

	virtual void CustomizeDetails(IDetailLayoutBuilder& LayoutBuilder) override;

private:
	FReply OnEditModGridsClicked();
	TWeakObjectPtr<AEquipmentBase> EquipmentPtr;
};
