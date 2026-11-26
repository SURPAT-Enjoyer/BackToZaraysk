// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"

class FAmmoBaseDetailsCustomization : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance() { return MakeShared<FAmmoBaseDetailsCustomization>(); }
	virtual void CustomizeDetails(IDetailLayoutBuilder& LayoutBuilder) override;
};

