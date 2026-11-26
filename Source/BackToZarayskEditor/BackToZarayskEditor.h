// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

class FObjectPreSaveContext;

class FBackToZarayskEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void OnObjectPreSave(UObject* Object, FObjectPreSaveContext SaveContext);

	FDelegateHandle PreSaveHandle;
};
