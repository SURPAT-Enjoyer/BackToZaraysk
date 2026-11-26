#include "BackToZaraysk/UI/Menu/BTZAudioSettingsPanel.h"

#include "BackToZaraysk/Settings/BTZSettingsSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ScrollBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

namespace
{
	USlider* MakeLabeledSlider(
		UWidgetTree* Tree,
		UVerticalBox* Parent,
		const FName& Name,
		const FText& Label,
		UTextBlock*& OutValueText)
	{
		if (!Tree || !Parent)
		{
			return nullptr;
		}

		UTextBlock* LabelText = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(*(Name.ToString() + TEXT("_Label"))));
		if (LabelText)
		{
			LabelText->SetText(Label);
			LabelText->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.85f, 1.f)));
			if (UVerticalBoxSlot* LabelSlot = Parent->AddChildToVerticalBox(LabelText))
			{
				LabelSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 2.f));
			}
		}

		USlider* Slider = Tree->ConstructWidget<USlider>(USlider::StaticClass(), Name);
		if (Slider)
		{
			Slider->SetMinValue(0.f);
			Slider->SetMaxValue(1.f);
			Slider->SetStepSize(0.01f);
			if (UVerticalBoxSlot* SliderSlot = Parent->AddChildToVerticalBox(Slider))
			{
				SliderSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
			}
		}

		OutValueText = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(*(Name.ToString() + TEXT("_Value"))));
		if (OutValueText)
		{
			OutValueText->SetColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.7f, 0.7f, 1.f)));
			if (UVerticalBoxSlot* ValueSlot = Parent->AddChildToVerticalBox(OutValueText))
			{
				ValueSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
			}
		}

		return Slider;
	}
}

void UBTZAudioSettingsPanel::NativeOnInitialized()
{
	EnsureBuilt();
	Super::NativeOnInitialized();
}

void UBTZAudioSettingsPanel::InitializePanel(UBTZSettingsSubsystem* InSettings)
{
	SettingsSubsystem = InSettings;
	EnsureBuilt();
	RefreshFromSettings();
}

void UBTZAudioSettingsPanel::EnsureBuilt()
{
	if (bBuilt)
	{
		return;
	}

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("AudioWidgetTree"));
	}

	ScrollBox = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("AudioScroll"));
	WidgetTree->RootWidget = ScrollBox;

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("AudioVBox"));
	ScrollBox->AddChild(Box);

	auto AddSliderRow = [&](const FName& Name, const FText& Label, const EBTZAudioBus Bus)
	{
		FAudioSliderRow Row;
		Row.Bus = Bus;
		UTextBlock* ValueText = nullptr;
		Row.Slider = MakeLabeledSlider(WidgetTree, Box, Name, Label, ValueText);
		Row.ValueText = ValueText;
		if (Row.Slider)
		{
			SliderRows.Add(Row);
		}
	};

	AddSliderRow(TEXT("MasterVolume"), FText::FromString(TEXT("Общая громкость")), EBTZAudioBus::Master);
	AddSliderRow(TEXT("MusicVolume"), FText::FromString(TEXT("Музыка")), EBTZAudioBus::Music);
	AddSliderRow(TEXT("SFXVolume"), FText::FromString(TEXT("Эффекты")), EBTZAudioBus::SFX);
	AddSliderRow(TEXT("UIVolume"), FText::FromString(TEXT("Интерфейс")), EBTZAudioBus::UI);
	AddSliderRow(TEXT("DialogueVolume"), FText::FromString(TEXT("Диалоги")), EBTZAudioBus::Dialogue);

	BindControls();
	bBuilt = true;
}

void UBTZAudioSettingsPanel::BindControls()
{
	for (const FAudioSliderRow& Row : SliderRows)
	{
		if (!Row.Slider)
		{
			continue;
		}

		switch (Row.Bus)
		{
		case EBTZAudioBus::Master:
			Row.Slider->OnValueChanged.AddDynamic(this, &UBTZAudioSettingsPanel::HandleMasterVolumeChanged);
			break;
		case EBTZAudioBus::Music:
			Row.Slider->OnValueChanged.AddDynamic(this, &UBTZAudioSettingsPanel::HandleMusicVolumeChanged);
			break;
		case EBTZAudioBus::SFX:
			Row.Slider->OnValueChanged.AddDynamic(this, &UBTZAudioSettingsPanel::HandleSFXVolumeChanged);
			break;
		case EBTZAudioBus::UI:
			Row.Slider->OnValueChanged.AddDynamic(this, &UBTZAudioSettingsPanel::HandleUIVolumeChanged);
			break;
		case EBTZAudioBus::Dialogue:
			Row.Slider->OnValueChanged.AddDynamic(this, &UBTZAudioSettingsPanel::HandleDialogueVolumeChanged);
			break;
		default:
			break;
		}
	}
}

void UBTZAudioSettingsPanel::RefreshFromSettings()
{
	if (!SettingsSubsystem)
	{
		return;
	}

	bRefreshing = true;
	for (const FAudioSliderRow& Row : SliderRows)
	{
		const float Value = SettingsSubsystem->GetPendingAudioVolume(Row.Bus);
		SetSliderValue(Row.Slider, Value);
		UpdateValueLabel(Row, Value);
	}
	bRefreshing = false;
}

void UBTZAudioSettingsPanel::SetSliderValue(USlider* Slider, const float Value01) const
{
	if (Slider)
	{
		Slider->SetValue(FMath::Clamp(Value01, 0.f, 1.f));
	}
}

void UBTZAudioSettingsPanel::UpdateValueLabel(const FAudioSliderRow& Row, const float Value01) const
{
	if (Row.ValueText)
	{
		const int32 Percent = FMath::RoundToInt(FMath::Clamp(Value01, 0.f, 1.f) * 100.f);
		Row.ValueText->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), Percent)));
	}
}

void UBTZAudioSettingsPanel::HandleBusVolumeChanged(const EBTZAudioBus Bus, const float Value)
{
	if (bRefreshing || !SettingsSubsystem)
	{
		return;
	}

	SettingsSubsystem->SetPendingAudioVolume(Bus, Value);

	for (const FAudioSliderRow& Row : SliderRows)
	{
		if (Row.Bus == Bus)
		{
			UpdateValueLabel(Row, Value);
			break;
		}
	}
}

void UBTZAudioSettingsPanel::HandleMasterVolumeChanged(const float Value)
{
	HandleBusVolumeChanged(EBTZAudioBus::Master, Value);
}

void UBTZAudioSettingsPanel::HandleMusicVolumeChanged(const float Value)
{
	HandleBusVolumeChanged(EBTZAudioBus::Music, Value);
}

void UBTZAudioSettingsPanel::HandleSFXVolumeChanged(const float Value)
{
	HandleBusVolumeChanged(EBTZAudioBus::SFX, Value);
}

void UBTZAudioSettingsPanel::HandleUIVolumeChanged(const float Value)
{
	HandleBusVolumeChanged(EBTZAudioBus::UI, Value);
}

void UBTZAudioSettingsPanel::HandleDialogueVolumeChanged(const float Value)
{
	HandleBusVolumeChanged(EBTZAudioBus::Dialogue, Value);
}
