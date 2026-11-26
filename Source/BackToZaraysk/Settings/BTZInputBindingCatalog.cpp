#include "BackToZaraysk/Settings/BTZInputBindingCatalog.h"

#include "GameFramework/PlayerInput.h"
#include "Internationalization/Text.h"

namespace
{
	FInputActionKeyMapping MakeAction(
		const FName ActionName,
		const FKey Key,
		const bool bShift = false,
		const bool bCtrl = false,
		const bool bAlt = false)
	{
		FInputActionKeyMapping Mapping;
		Mapping.ActionName = ActionName;
		Mapping.Key = Key;
		Mapping.bShift = bShift;
		Mapping.bCtrl = bCtrl;
		Mapping.bAlt = bAlt;
		return Mapping;
	}

	FInputAxisKeyMapping MakeAxis(const FName AxisName, const FKey Key, const float Scale)
	{
		FInputAxisKeyMapping Mapping;
		Mapping.AxisName = AxisName;
		Mapping.Key = Key;
		Mapping.Scale = Scale;
		return Mapping;
	}

	TArray<FBTZInputBindingDescriptor> BuildDescriptors()
	{
		auto Action = [](const FName Name, const TCHAR* Label, const TCHAR* Category, const int32 Order, const bool bVisible = true)
		{
			FBTZInputBindingDescriptor Desc;
			Desc.Name = Name;
			Desc.bIsAxis = false;
			Desc.DisplayName = FText::FromString(Label);
			Desc.Category = FText::FromString(Category);
			Desc.SortOrder = Order;
			Desc.bPlayerVisible = bVisible;
			return Desc;
		};

		auto Axis = [](const FName Name, const TCHAR* Label, const TCHAR* Category, const int32 Order, const float Scale)
		{
			FBTZInputBindingDescriptor Desc;
			Desc.Name = Name;
			Desc.bIsAxis = true;
			Desc.AxisScale = Scale;
			Desc.DisplayName = FText::FromString(Label);
			Desc.Category = FText::FromString(Category);
			Desc.SortOrder = Order;
			Desc.bAllowChord = false;
			return Desc;
		};

		return {
			Axis(TEXT("MoveForward"), TEXT("Вперёд (W)"), TEXT("Движение"), 10, 1.f),
			Axis(TEXT("MoveForward"), TEXT("Назад (S)"), TEXT("Движение"), 11, -1.f),
			Axis(TEXT("MoveRight"), TEXT("Влево (A)"), TEXT("Движение"), 12, -1.f),
			Axis(TEXT("MoveRight"), TEXT("Вправо (D)"), TEXT("Движение"), 13, 1.f),
			Action(TEXT("Jump"), TEXT("Прыжок"), TEXT("Движение"), 20),
			Action(TEXT("Crouch"), TEXT("Присесть"), TEXT("Движение"), 21),
			Action(TEXT("Sprint"), TEXT("Бег"), TEXT("Движение"), 22),
			Action(TEXT("Prone"), TEXT("Лёжа"), TEXT("Движение"), 23),
			Action(TEXT("ClimbObstacle"), TEXT("Перелезть"), TEXT("Движение"), 24),
			Action(TEXT("CancelClimbObstacle"), TEXT("Прервать перелезание"), TEXT("Движение"), 25),
			Action(TEXT("StrafeLeft"), TEXT("Стрейф влево (A)"), TEXT("Движение"), 26),
			Action(TEXT("StrafeRight"), TEXT("Стрейф вправо (D)"), TEXT("Движение"), 27),
			Action(TEXT("StrafeSpace"), TEXT("Стрейф (Space)"), TEXT("Движение"), 28),
			Action(TEXT("SwimDive"), TEXT("Нырять"), TEXT("Движение"), 29),
			Action(TEXT("SwimSurface"), TEXT("Всплыть"), TEXT("Движение"), 30),
			Action(TEXT("LeanLeft"), TEXT("Наклон влево"), TEXT("Движение"), 31),
			Action(TEXT("LeanRight"), TEXT("Наклон вправо"), TEXT("Движение"), 32),
			Axis(TEXT("Turn"), TEXT("Поворот камеры"), TEXT("Камера"), 40, 1.f),
			Axis(TEXT("LookUp"), TEXT("Наклон камеры"), TEXT("Камера"), 41, -1.f),
			Action(TEXT("FreeLook"), TEXT("Свободный обзор"), TEXT("Камера"), 42),
			Action(TEXT("Fire"), TEXT("Стрельба"), TEXT("Бой"), 50),
			Action(TEXT("Reload"), TEXT("Перезарядка"), TEXT("Бой"), 51),
			Action(TEXT("RackBolt"), TEXT("Взвод затвора"), TEXT("Бой"), 52),
			Action(TEXT("ToggleFireMode"), TEXT("Режим огня"), TEXT("Бой"), 53),
			Action(TEXT("ToggleHolsterWeapon"), TEXT("Кобура / в руки"), TEXT("Бой"), 54),
			Action(TEXT("ToggleHolsterWeaponAnimAlt"), TEXT("Анимация кобуры"), TEXT("Бой"), 55),
			Action(TEXT("OpenInventory"), TEXT("Инвентарь"), TEXT("Интерфейс"), 60),
			Action(TEXT("Interact"), TEXT("Взаимодействие"), TEXT("Интерфейс"), 61),
			Action(TEXT("Drop"), TEXT("Выбросить"), TEXT("Интерфейс"), 62),
			Action(TEXT("InteractScrollUp"), TEXT("Смена взаимодействия (+)"), TEXT("Интерфейс"), 63),
			Action(TEXT("InteractScrollDown"), TEXT("Смена взаимодействия (-)"), TEXT("Интерфейс"), 64),
			Action(TEXT("OpenSettings"), TEXT("Меню паузы"), TEXT("Интерфейс"), 65),
			Action(TEXT("DialogueChoice1"), TEXT("Диалог: вариант 1"), TEXT("Интерфейс"), 70),
			Action(TEXT("DialogueChoice2"), TEXT("Диалог: вариант 2"), TEXT("Интерфейс"), 71),
			Action(TEXT("DialogueChoice3"), TEXT("Диалог: вариант 3"), TEXT("Интерфейс"), 72),
			Action(TEXT("DialogueChoice4"), TEXT("Диалог: вариант 4"), TEXT("Интерфейс"), 73),
			Action(TEXT("DialogueChoice5"), TEXT("Диалог: вариант 5"), TEXT("Интерфейс"), 74),
			Action(TEXT("DialogueChoice6"), TEXT("Диалог: вариант 6"), TEXT("Интерфейс"), 75),
			Action(TEXT("DialogueChoice7"), TEXT("Диалог: вариант 7"), TEXT("Интерфейс"), 76),
			Action(TEXT("DialogueChoice8"), TEXT("Диалог: вариант 8"), TEXT("Интерфейс"), 77),
			Action(TEXT("DialogueChoice9"), TEXT("Диалог: вариант 9"), TEXT("Интерфейс"), 78),
			Action(TEXT("ToggleDebug"), TEXT("Отладка"), TEXT("Прочее"), 90, false),
		};
	}
}

const TArray<FBTZInputBindingDescriptor>& FBTZInputBindingCatalog::GetDescriptors()
{
	static const TArray<FBTZInputBindingDescriptor> Descriptors = BuildDescriptors();
	return Descriptors;
}

TArray<FInputActionKeyMapping> FBTZInputBindingCatalog::BuildDefaultActionMappings()
{
	return {
		MakeAction(TEXT("Jump"), EKeys::SpaceBar),
		MakeAction(TEXT("Crouch"), EKeys::C),
		MakeAction(TEXT("Sprint"), EKeys::X),
		MakeAction(TEXT("Prone"), EKeys::LeftShift),
		MakeAction(TEXT("OpenInventory"), EKeys::I),
		MakeAction(TEXT("Interact"), EKeys::F),
		MakeAction(TEXT("Drop"), EKeys::G),
		MakeAction(TEXT("ToggleHolsterWeapon"), EKeys::Two),
		MakeAction(TEXT("ToggleHolsterWeaponAnimAlt"), EKeys::H),
		MakeAction(TEXT("ClimbObstacle"), EKeys::SpaceBar),
		MakeAction(TEXT("CancelClimbObstacle"), EKeys::LeftAlt),
		MakeAction(TEXT("CancelClimbObstacle"), EKeys::RightAlt),
		MakeAction(TEXT("LeanLeft"), EKeys::Q),
		MakeAction(TEXT("LeanRight"), EKeys::E),
		MakeAction(TEXT("StrafeLeft"), EKeys::A),
		MakeAction(TEXT("StrafeRight"), EKeys::D),
		MakeAction(TEXT("StrafeSpace"), EKeys::SpaceBar),
		MakeAction(TEXT("FreeLook"), EKeys::MiddleMouseButton),
		MakeAction(TEXT("Fire"), EKeys::LeftMouseButton),
		MakeAction(TEXT("Reload"), EKeys::R),
		MakeAction(TEXT("RackBolt"), EKeys::R, false, true),
		MakeAction(TEXT("ToggleFireMode"), EKeys::B),
		MakeAction(TEXT("SwimDive"), EKeys::LeftControl),
		MakeAction(TEXT("SwimDive"), EKeys::RightControl),
		MakeAction(TEXT("SwimSurface"), EKeys::SpaceBar),
		MakeAction(TEXT("DialogueChoice1"), EKeys::One),
		MakeAction(TEXT("DialogueChoice1"), EKeys::NumPadOne),
		MakeAction(TEXT("DialogueChoice2"), EKeys::Two),
		MakeAction(TEXT("DialogueChoice2"), EKeys::NumPadTwo),
		MakeAction(TEXT("DialogueChoice3"), EKeys::Three),
		MakeAction(TEXT("DialogueChoice3"), EKeys::NumPadThree),
		MakeAction(TEXT("DialogueChoice4"), EKeys::Four),
		MakeAction(TEXT("DialogueChoice4"), EKeys::NumPadFour),
		MakeAction(TEXT("DialogueChoice5"), EKeys::Five),
		MakeAction(TEXT("DialogueChoice5"), EKeys::NumPadFive),
		MakeAction(TEXT("DialogueChoice6"), EKeys::Six),
		MakeAction(TEXT("DialogueChoice6"), EKeys::NumPadSix),
		MakeAction(TEXT("DialogueChoice7"), EKeys::Seven),
		MakeAction(TEXT("DialogueChoice7"), EKeys::NumPadSeven),
		MakeAction(TEXT("DialogueChoice8"), EKeys::Eight),
		MakeAction(TEXT("DialogueChoice8"), EKeys::NumPadEight),
		MakeAction(TEXT("DialogueChoice9"), EKeys::Nine),
		MakeAction(TEXT("DialogueChoice9"), EKeys::NumPadNine),
		MakeAction(TEXT("ToggleDebug"), EKeys::Slash),
		MakeAction(TEXT("ToggleDebug"), EKeys::Divide),
		MakeAction(TEXT("InteractScrollUp"), EKeys::MouseScrollUp),
		MakeAction(TEXT("InteractScrollDown"), EKeys::MouseScrollDown),
		MakeAction(TEXT("OpenSettings"), EKeys::Escape),
	};
}

TArray<FInputAxisKeyMapping> FBTZInputBindingCatalog::BuildDefaultAxisMappings()
{
	return {
		MakeAxis(TEXT("MoveForward"), EKeys::W, 1.f),
		MakeAxis(TEXT("MoveForward"), EKeys::S, -1.f),
		MakeAxis(TEXT("MoveRight"), EKeys::A, -1.f),
		MakeAxis(TEXT("MoveRight"), EKeys::D, 1.f),
		MakeAxis(TEXT("Turn"), EKeys::MouseX, 1.f),
		MakeAxis(TEXT("LookUp"), EKeys::MouseY, -1.f),
	};
}

FString FBTZInputBindingCatalog::FormatActionMapping(const FInputActionKeyMapping& Mapping)
{
	FString Prefix;
	if (Mapping.bShift)
	{
		Prefix += TEXT("Shift + ");
	}
	if (Mapping.bCtrl)
	{
		Prefix += TEXT("Ctrl + ");
	}
	if (Mapping.bAlt)
	{
		Prefix += TEXT("Alt + ");
	}
	return Prefix + Mapping.Key.GetDisplayName().ToString();
}

FString FBTZInputBindingCatalog::FormatAxisMapping(const FInputAxisKeyMapping& Mapping)
{
	const FString ScaleSuffix = Mapping.Scale < 0.f ? TEXT(" (-)") : TEXT(" (+)");
	return Mapping.Key.GetDisplayName().ToString() + ScaleSuffix;
}

const FBTZInputBindingDescriptor* FBTZInputBindingCatalog::FindDescriptor(const FName Name, const bool bIsAxis)
{
	for (const FBTZInputBindingDescriptor& Desc : GetDescriptors())
	{
		if (Desc.Name == Name && Desc.bIsAxis == bIsAxis)
		{
			return &Desc;
		}
	}
	return nullptr;
}
