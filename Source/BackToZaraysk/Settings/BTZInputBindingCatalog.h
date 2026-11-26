#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerInput.h"
#include "InputCoreTypes.h"

struct FBTZInputBindingDescriptor
{
	FName Name;
	bool bIsAxis = false;
	float AxisScale = 1.f;
	FText DisplayName;
	FText Category;
	bool bAllowChord = true;
	bool bPlayerVisible = true;
	int32 SortOrder = 0;
};

class BACKTOZARAYSK_API FBTZInputBindingCatalog
{
public:
	static const TArray<FBTZInputBindingDescriptor>& GetDescriptors();

	static TArray<FInputActionKeyMapping> BuildDefaultActionMappings();
	static TArray<FInputAxisKeyMapping> BuildDefaultAxisMappings();

	static FString FormatActionMapping(const FInputActionKeyMapping& Mapping);
	static FString FormatAxisMapping(const FInputAxisKeyMapping& Mapping);

	static const FBTZInputBindingDescriptor* FindDescriptor(FName Name, bool bIsAxis);
};
