// Copyright Epic Games, Inc. All Rights Reserved.

#include "BackToZarayskEditor/Dialogue/Property/BTZDialogueNarrativePropertyCustomizations.h"

#include "BackToZarayskEditor/Dialogue/BTZDialogueGraphNarrativeValidation.h"

#include "BackToZaraysk/Narrative/BTZNarrativeTypes.h"

#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "IDetailChildrenBuilder.h"
#include "IPropertyTypeCustomization.h"
#include "IPropertyUtilities.h"
#include "PropertyCustomizationHelpers.h"
#include "PropertyEditorModule.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
bool TryReadCondition(const TSharedPtr<IPropertyHandle>& Handle, FBTZNarrativeCondition& OutCondition)
{
	if (!Handle.IsValid())
	{
		return false;
	}

	void* RawData = nullptr;
	if (Handle->GetValueData(RawData) != FPropertyAccess::Success || !RawData)
	{
		return false;
	}

	OutCondition = *static_cast<FBTZNarrativeCondition*>(RawData);
	return true;
}

bool TryReadEffect(const TSharedPtr<IPropertyHandle>& Handle, FBTZNarrativeEffect& OutEffect)
{
	if (!Handle.IsValid())
	{
		return false;
	}

	void* RawData = nullptr;
	if (Handle->GetValueData(RawData) != FPropertyAccess::Success || !RawData)
	{
		return false;
	}

	OutEffect = *static_cast<FBTZNarrativeEffect*>(RawData);
	return true;
}

bool ShouldShowConditionField(const EBTZNarrativeConditionType Type, const FName FieldName)
{
	if (FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeCondition, Type)
		|| FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeCondition, bInvert))
	{
		return true;
	}

	switch (Type)
	{
	case EBTZNarrativeConditionType::Always:
		return false;
	case EBTZNarrativeConditionType::HasFact:
		return FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeCondition, ParamA);
	case EBTZNarrativeConditionType::QuestStateEquals:
		return FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeCondition, ParamA)
			|| FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeCondition, IntParam);
	case EBTZNarrativeConditionType::QuestCounterAtLeast:
		return FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeCondition, ParamA)
			|| FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeCondition, ParamB)
			|| FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeCondition, IntParam);
	case EBTZNarrativeConditionType::ReputationAtLeast:
		return FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeCondition, ParamA)
			|| FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeCondition, IntParam);
	case EBTZNarrativeConditionType::FactionAttitude:
		return FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeCondition, ParamA);
	case EBTZNarrativeConditionType::WorldActorDead:
		return false;
	case EBTZNarrativeConditionType::CustomTag:
		return FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeCondition, ParamA);
	default:
		return true;
	}
}

bool ShouldShowEffectField(const EBTZNarrativeEffectType Type, const FName FieldName)
{
	if (FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeEffect, Type))
	{
		return true;
	}

	switch (Type)
	{
	case EBTZNarrativeEffectType::SetFact:
		return FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeEffect, ParamA)
			|| FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeEffect, IntParam)
			|| FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeEffect, bBoolParam);
	case EBTZNarrativeEffectType::ClearFact:
		return FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeEffect, ParamA);
	case EBTZNarrativeEffectType::StartQuest:
	case EBTZNarrativeEffectType::CompleteQuest:
	case EBTZNarrativeEffectType::FailQuest:
		return FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeEffect, ParamA);
	case EBTZNarrativeEffectType::AdvanceQuest:
		return FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeEffect, ParamA)
			|| FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeEffect, ParamB)
			|| FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeEffect, IntParam);
	case EBTZNarrativeEffectType::AddReputation:
		return FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeEffect, ParamA)
			|| FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeEffect, IntParam);
	case EBTZNarrativeEffectType::GiveReward:
		return FieldName == GET_MEMBER_NAME_CHECKED(FBTZNarrativeEffect, RewardItems);
	case EBTZNarrativeEffectType::EndDialogue:
	case EBTZNarrativeEffectType::OpenShop:
		return false;
	default:
		return true;
	}
}

void AddVisibleChildProperties(
	const TSharedPtr<IPropertyHandle>& PropertyHandle,
	IDetailChildrenBuilder& ChildBuilder,
	const TFunctionRef<bool(const FName&)> ShouldShowField)
{
	uint32 NumChildren = 0;
	PropertyHandle->GetNumChildren(NumChildren);
	for (uint32 ChildIndex = 0; ChildIndex < NumChildren; ++ChildIndex)
	{
		const TSharedPtr<IPropertyHandle> ChildHandle = PropertyHandle->GetChildHandle(ChildIndex);
		if (!ChildHandle.IsValid() || !ChildHandle->GetProperty())
		{
			continue;
		}

		const FName FieldName = ChildHandle->GetProperty()->GetFName();
		if (!ShouldShowField(FieldName))
		{
			continue;
		}

		ChildBuilder.AddProperty(ChildHandle.ToSharedRef());
	}
}
}

TSharedRef<IPropertyTypeCustomization> FBTZNarrativeConditionCustomization::MakeInstance()
{
	return MakeShared<FBTZNarrativeConditionCustomization>();
}

void FBTZNarrativeConditionCustomization::CustomizeHeader(
	TSharedRef<IPropertyHandle> PropertyHandle,
	FDetailWidgetRow& HeaderRow,
	IPropertyTypeCustomizationUtils& CustomizationUtils)
{
	HeaderRow
		.NameContent()
		[
			PropertyHandle->CreatePropertyNameWidget()
		]
		.ValueContent()
		.MaxDesiredWidth(512.f)
		[
			SNew(STextBlock)
			.Font(IDetailLayoutBuilder::GetDetailFont())
			.Text_Lambda([PropertyHandle]()
			{
				FBTZNarrativeCondition Condition;
				if (!TryReadCondition(PropertyHandle, Condition))
				{
					return FText::GetEmpty();
				}
				return FText::FromString(BTZDialogueGraphNarrativeValidation::FormatConditionSummary(Condition));
			})
		];
}

void FBTZNarrativeConditionCustomization::CustomizeChildren(
	TSharedRef<IPropertyHandle> PropertyHandle,
	IDetailChildrenBuilder& ChildBuilder,
	IPropertyTypeCustomizationUtils& CustomizationUtils)
{
	FBTZNarrativeCondition Condition;
	if (!TryReadCondition(PropertyHandle, Condition))
	{
		return;
	}

	AddVisibleChildProperties(
		PropertyHandle,
		ChildBuilder,
		[Condition](const FName FieldName)
		{
			return ShouldShowConditionField(Condition.Type, FieldName);
		});

	if (const TSharedPtr<IPropertyHandle> TypeHandle = PropertyHandle->GetChildHandle(GET_MEMBER_NAME_CHECKED(FBTZNarrativeCondition, Type)))
	{
		TypeHandle->SetOnPropertyValueChanged(FSimpleDelegate::CreateLambda([&CustomizationUtils]()
		{
			CustomizationUtils.GetPropertyUtilities()->ForceRefresh();
		}));
	}
}

TSharedRef<IPropertyTypeCustomization> FBTZNarrativeEffectCustomization::MakeInstance()
{
	return MakeShared<FBTZNarrativeEffectCustomization>();
}

void FBTZNarrativeEffectCustomization::CustomizeHeader(
	TSharedRef<IPropertyHandle> PropertyHandle,
	FDetailWidgetRow& HeaderRow,
	IPropertyTypeCustomizationUtils& CustomizationUtils)
{
	HeaderRow
		.NameContent()
		[
			PropertyHandle->CreatePropertyNameWidget()
		]
		.ValueContent()
		.MaxDesiredWidth(512.f)
		[
			SNew(STextBlock)
			.Font(IDetailLayoutBuilder::GetDetailFont())
			.Text_Lambda([PropertyHandle]()
			{
				FBTZNarrativeEffect Effect;
				if (!TryReadEffect(PropertyHandle, Effect))
				{
					return FText::GetEmpty();
				}
				return FText::FromString(BTZDialogueGraphNarrativeValidation::FormatEffectSummary(Effect));
			})
		];
}

void FBTZNarrativeEffectCustomization::CustomizeChildren(
	TSharedRef<IPropertyHandle> PropertyHandle,
	IDetailChildrenBuilder& ChildBuilder,
	IPropertyTypeCustomizationUtils& CustomizationUtils)
{
	FBTZNarrativeEffect Effect;
	if (!TryReadEffect(PropertyHandle, Effect))
	{
		return;
	}

	AddVisibleChildProperties(
		PropertyHandle,
		ChildBuilder,
		[Effect](const FName FieldName)
		{
			return ShouldShowEffectField(Effect.Type, FieldName);
		});

	if (const TSharedPtr<IPropertyHandle> TypeHandle = PropertyHandle->GetChildHandle(GET_MEMBER_NAME_CHECKED(FBTZNarrativeEffect, Type)))
	{
		TypeHandle->SetOnPropertyValueChanged(FSimpleDelegate::CreateLambda([&CustomizationUtils]()
		{
			CustomizationUtils.GetPropertyUtilities()->ForceRefresh();
		}));
	}
}

void BTZDialogueNarrativePropertyCustomizations::Register()
{
	FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
	PropertyModule.RegisterCustomPropertyTypeLayout(
		FBTZNarrativeCondition::StaticStruct()->GetFName(),
		FOnGetPropertyTypeCustomizationInstance::CreateStatic(&FBTZNarrativeConditionCustomization::MakeInstance));
	PropertyModule.RegisterCustomPropertyTypeLayout(
		FBTZNarrativeEffect::StaticStruct()->GetFName(),
		FOnGetPropertyTypeCustomizationInstance::CreateStatic(&FBTZNarrativeEffectCustomization::MakeInstance));
}

void BTZDialogueNarrativePropertyCustomizations::Unregister()
{
	if (FModuleManager::Get().IsModuleLoaded(TEXT("PropertyEditor")))
	{
		FPropertyEditorModule& PropertyModule = FModuleManager::GetModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
		PropertyModule.UnregisterCustomPropertyTypeLayout(FBTZNarrativeCondition::StaticStruct()->GetFName());
		PropertyModule.UnregisterCustomPropertyTypeLayout(FBTZNarrativeEffect::StaticStruct()->GetFName());
	}
}
