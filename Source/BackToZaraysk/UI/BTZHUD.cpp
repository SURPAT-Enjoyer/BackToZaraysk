#include "BackToZaraysk/UI/BTZHUD.h"

#include "BackToZaraysk/Characters/Controllers/BTZPlayerController.h"
#include "BackToZaraysk/Characters/BTZGameState.h"
#include "BackToZaraysk/Core/BTZGameInstance.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSettings.h"
#include "BackToZaraysk/Narrative/BTZNarrativeSubsystem.h"
#include "BackToZaraysk/Narrative/Components/BTZPlayerNarrativeComponent.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"

namespace BTZHudDraw
{
	static void DrawCenterPromptBox(
		UCanvas* DrawCanvas,
		UFont* Font,
		const FVector2D& Center,
		const FString& Line1,
		const FString& Line2,
		const bool bLine1Highlighted)
	{
		if (!DrawCanvas || !Font)
		{
			return;
		}

		constexpr float TextScale = 0.95f;
		constexpr float PaddingX = 14.f;
		constexpr float PaddingY = 8.f;
		constexpr float RowGap = 4.f;

		float Line1W = 0.f;
		float Line1H = 0.f;
		float Line2W = 0.f;
		float Line2H = 0.f;
		DrawCanvas->StrLen(Font, Line1, Line1W, Line1H);
		const bool bHasLine2 = !Line2.IsEmpty();
		if (bHasLine2)
		{
			DrawCanvas->StrLen(Font, Line2, Line2W, Line2H);
		}

		const float Row1H = Line1H * TextScale;
		const float Row2H = bHasLine2 ? Line2H * TextScale : 0.f;
		const float ContentW = FMath::Max(Line1W, Line2W) * TextScale;
		const float ContentH = Row1H + (bHasLine2 ? RowGap + Row2H : 0.f);
		const FVector2D BoxSize(
			FMath::Max(180.f, ContentW + PaddingX * 2.f),
			ContentH + PaddingY * 2.f);
		const FVector2D BoxPos(Center.X - BoxSize.X * 0.5f, Center.Y - BoxSize.Y * 0.5f);

		FCanvasTileItem Bg(BoxPos, BoxSize, FLinearColor(0.02f, 0.02f, 0.02f, 0.92f));
		Bg.BlendMode = SE_BLEND_Translucent;
		DrawCanvas->DrawItem(Bg);

		const FLinearColor Active = FLinearColor(1.f, 0.85f, 0.25f, 1.f);
		const FLinearColor Idle = FLinearColor(0.95f, 0.95f, 0.95f, 1.f);
		const FLinearColor Dim = FLinearColor(0.65f, 0.65f, 0.65f, 0.95f);

		FCanvasTextItem T1(FVector2D(BoxPos.X + PaddingX, BoxPos.Y + PaddingY), FText::FromString(Line1), Font, bLine1Highlighted ? Active : Idle);
		T1.EnableShadow(FLinearColor::Black);
		T1.Scale = FVector2D(TextScale, TextScale);
		DrawCanvas->DrawItem(T1);

		if (bHasLine2)
		{
			FCanvasTextItem T2(
				FVector2D(BoxPos.X + PaddingX, BoxPos.Y + PaddingY + Row1H + RowGap),
				FText::FromString(Line2),
				Font,
				bLine1Highlighted ? Idle : Dim);
			T2.EnableShadow(FLinearColor::Black);
			T2.Scale = FVector2D(TextScale, TextScale);
			DrawCanvas->DrawItem(T2);
		}
	}

	static void DrawTextLine(
		UCanvas* DrawCanvas,
		UFont* Font,
		const FString& Text,
		const FVector2D& Pos,
		const FLinearColor& Color,
		const float TextScale)
	{
		if (!DrawCanvas || !Font || Text.IsEmpty())
		{
			return;
		}

		FCanvasTextItem Item(Pos, FText::FromString(Text), Font, Color);
		Item.EnableShadow(FLinearColor::Black);
		Item.Scale = FVector2D(TextScale, TextScale);
		DrawCanvas->DrawItem(Item);
	}

	static float MeasureTextWidth(UCanvas* DrawCanvas, UFont* Font, const FString& Text, const float TextScale)
	{
		if (!DrawCanvas || !Font || Text.IsEmpty())
		{
			return 0.f;
		}
		float W = 0.f;
		float H = 0.f;
		DrawCanvas->StrLen(Font, Text, W, H);
		return W * TextScale;
	}

	static float MeasureTextHeight(UCanvas* DrawCanvas, UFont* Font, const FString& Text, const float TextScale)
	{
		if (!DrawCanvas || !Font)
		{
			return 0.f;
		}
		float W = 0.f;
		float H = 0.f;
		DrawCanvas->StrLen(Font, Text.IsEmpty() ? TEXT("Ag") : Text, W, H);
		return H * TextScale;
	}

	/** Перенос по словам без разрыва слов. Учитывает явные \\n. */
	static void WrapTextByWords(
		UCanvas* DrawCanvas,
		UFont* Font,
		const FString& Text,
		const float MaxWidth,
		const float TextScale,
		TArray<FString>& OutLines)
	{
		OutLines.Reset();
		if (!DrawCanvas || !Font || Text.IsEmpty() || MaxWidth <= 1.f)
		{
			if (!Text.IsEmpty())
			{
				OutLines.Add(Text);
			}
			return;
		}

		TArray<FString> Paragraphs;
		Text.ParseIntoArray(Paragraphs, TEXT("\n"), false);
		if (Paragraphs.Num() == 0)
		{
			Paragraphs.Add(Text);
		}

		for (const FString& Paragraph : Paragraphs)
		{
			if (Paragraph.IsEmpty())
			{
				OutLines.Add(FString());
				continue;
			}

			TArray<FString> Words;
			Paragraph.ParseIntoArrayWS(Words);
			if (Words.Num() == 0)
			{
				OutLines.Add(Paragraph);
				continue;
			}

			FString CurrentLine;
			for (const FString& Word : Words)
			{
				if (CurrentLine.IsEmpty())
				{
					CurrentLine = Word;
					continue;
				}

				const FString Candidate = CurrentLine + TEXT(" ") + Word;
				if (MeasureTextWidth(DrawCanvas, Font, Candidate, TextScale) <= MaxWidth)
				{
					CurrentLine = Candidate;
				}
				else
				{
					OutLines.Add(CurrentLine);
					CurrentLine = Word;
				}
			}
			if (!CurrentLine.IsEmpty())
			{
				OutLines.Add(CurrentLine);
			}
		}
	}

	/**
	 * Рисует текст с переносом по словам.
	 * bJustify: выравнивание по ширине (кроме последней строки абзаца и однословных строк).
	 * Возвращает занятую высоту.
	 */
	static float DrawWrappedText(
		UCanvas* DrawCanvas,
		UFont* Font,
		const FString& Text,
		const FVector2D& Pos,
		const float MaxWidth,
		const FLinearColor& Color,
		const float TextScale,
		const bool bJustify)
	{
		if (!DrawCanvas || !Font || Text.IsEmpty())
		{
			return 0.f;
		}

		TArray<FString> Lines;
		WrapTextByWords(DrawCanvas, Font, Text, MaxWidth, TextScale, Lines);
		if (Lines.Num() == 0)
		{
			return 0.f;
		}

		const float LineHeight = MeasureTextHeight(DrawCanvas, Font, TEXT("Ag"), TextScale);
		float CursorY = Pos.Y;

		for (int32 LineIndex = 0; LineIndex < Lines.Num(); ++LineIndex)
		{
			const FString& Line = Lines[LineIndex];
			const bool bLastLine = (LineIndex == Lines.Num() - 1);

			if (Line.IsEmpty())
			{
				CursorY += LineHeight;
				continue;
			}

			TArray<FString> Words;
			Line.ParseIntoArrayWS(Words);

			const bool bCanJustify = bJustify && !bLastLine && Words.Num() >= 2;
			if (!bCanJustify)
			{
				DrawTextLine(DrawCanvas, Font, Line, FVector2D(Pos.X, CursorY), Color, TextScale);
				CursorY += LineHeight;
				continue;
			}

			float WordsWidth = 0.f;
			for (const FString& Word : Words)
			{
				WordsWidth += MeasureTextWidth(DrawCanvas, Font, Word, TextScale);
			}

			const float Gaps = static_cast<float>(Words.Num() - 1);
			const float Extra = FMath::Max(0.f, MaxWidth - WordsWidth);
			const float GapW = Extra / Gaps;

			float CursorX = Pos.X;
			for (int32 WordIndex = 0; WordIndex < Words.Num(); ++WordIndex)
			{
				DrawTextLine(
					DrawCanvas,
					Font,
					Words[WordIndex],
					FVector2D(CursorX, CursorY),
					Color,
					TextScale);
				CursorX += MeasureTextWidth(DrawCanvas, Font, Words[WordIndex], TextScale);
				if (WordIndex + 1 < Words.Num())
				{
					CursorX += GapW;
				}
			}

			CursorY += LineHeight;
		}

		return CursorY - Pos.Y;
	}

	static void DrawCharacterPortrait(
		UCanvas* DrawCanvas,
		UTexture2D* IconTexture,
		const FVector2D& Pos,
		const float Size)
	{
		if (!DrawCanvas || !IconTexture)
		{
			return;
		}

		FCanvasTileItem Tile(Pos, IconTexture->GetResource(), FVector2D(Size, Size), FLinearColor::White);
		Tile.BlendMode = SE_BLEND_Translucent;
		DrawCanvas->DrawItem(Tile);
	}

	static void DrawDialoguePanel(UCanvas* DrawCanvas, UFont* Font, const FBTZDialogueClientView& View)
	{
		if (!DrawCanvas || !Font || !View.bSessionActive)
		{
			return;
		}

		constexpr float TextScale = 0.9f;
		constexpr float PaddingX = 16.f;
		constexpr float PaddingY = 12.f;
		constexpr float RowGap = 8.f;
		constexpr float ChoiceScale = TextScale * 0.95f;
		constexpr float HintScale = TextScale * 0.8f;
		constexpr float AdvanceScale = TextScale * 0.85f;

		const float PanelW = FMath::Min(760.f, DrawCanvas->SizeX - 40.f);
		const float TextMaxW = FMath::Max(40.f, PanelW - PaddingX * 2.f);

		const FString Speaker = View.SpeakerName.IsEmpty() ? TEXT("NPC") : View.SpeakerName.ToString();
		const FString Line = View.LineText.ToString();

		const float SpeakerH = MeasureTextHeight(DrawCanvas, Font, Speaker, TextScale);
		const float BodyLineH = MeasureTextHeight(DrawCanvas, Font, TEXT("Ag"), TextScale);
		const float ChoiceLineH = MeasureTextHeight(DrawCanvas, Font, TEXT("Ag"), ChoiceScale);

		TArray<FString> BodyLines;
		WrapTextByWords(DrawCanvas, Font, Line, TextMaxW, TextScale, BodyLines);
		const float BodyH = FMath::Max(BodyLineH, BodyLineH * static_cast<float>(FMath::Max(1, BodyLines.Num())));

		float ChoicesBlockH = 0.f;
		TArray<TArray<FString>> WrappedChoices;
		if (View.bIsChoiceNode)
		{
			WrappedChoices.SetNum(View.ChoiceTexts.Num());
			for (int32 Index = 0; Index < View.ChoiceTexts.Num(); ++Index)
			{
				const int32 Votes = View.VotesPerChoice.IsValidIndex(Index) ? View.VotesPerChoice[Index] : 0;
				const FString VoteSuffix = View.bIsVoting ? FString::Printf(TEXT("  [%d]"), Votes) : FString();
				const FString ChoiceLine = FString::Printf(
					TEXT("%d) %s%s"),
					Index + 1,
					*View.ChoiceTexts[Index].ToString(),
					*VoteSuffix);
				WrapTextByWords(DrawCanvas, Font, ChoiceLine, TextMaxW, ChoiceScale, WrappedChoices[Index]);
				ChoicesBlockH += ChoiceLineH * static_cast<float>(FMath::Max(1, WrappedChoices[Index].Num())) + 4.f;
			}
			ChoicesBlockH += MeasureTextHeight(DrawCanvas, Font, TEXT("Ag"), HintScale);
		}
		else if (View.bCanAdvance)
		{
			ChoicesBlockH = MeasureTextHeight(DrawCanvas, Font, TEXT("Ag"), AdvanceScale);
		}

		const float ContentH = SpeakerH + RowGap + BodyH + RowGap + 4.f + ChoicesBlockH;
		const float PanelH = FMath::Clamp(ContentH + PaddingY * 2.f, 140.f, DrawCanvas->SizeY * 0.55f);
		const FVector2D PanelPos(
			(DrawCanvas->SizeX - PanelW) * 0.5f,
			DrawCanvas->SizeY - PanelH - 28.f);

		constexpr float PortraitSize = 96.f;
		constexpr float PortraitGap = 12.f;
		const float PortraitY = PanelPos.Y + (PanelH - PortraitSize) * 0.5f;
		DrawCharacterPortrait(
			DrawCanvas,
			View.PlayerCharacterIcon,
			FVector2D(PanelPos.X - PortraitGap - PortraitSize, PortraitY),
			PortraitSize);
		DrawCharacterPortrait(
			DrawCanvas,
			View.NpcCharacterIcon,
			FVector2D(PanelPos.X + PanelW + PortraitGap, PortraitY),
			PortraitSize);

		FCanvasTileItem Bg(PanelPos, FVector2D(PanelW, PanelH), FLinearColor(0.02f, 0.02f, 0.05f, 0.96f));
		Bg.BlendMode = SE_BLEND_Translucent;
		DrawCanvas->DrawItem(Bg);

		float CursorY = PanelPos.Y + PaddingY;
		const float TextX = PanelPos.X + PaddingX;

		DrawTextLine(DrawCanvas, Font, Speaker, FVector2D(TextX, CursorY), FLinearColor(1.f, 0.85f, 0.25f, 1.f), TextScale);
		CursorY += SpeakerH + RowGap;

		CursorY += DrawWrappedText(
			DrawCanvas,
			Font,
			Line,
			FVector2D(TextX, CursorY),
			TextMaxW,
			FLinearColor(0.95f, 0.95f, 0.96f, 1.f),
			TextScale,
			/*bJustify=*/true);
		CursorY += RowGap + 4.f;

		if (View.bIsChoiceNode)
		{
			for (int32 Index = 0; Index < WrappedChoices.Num(); ++Index)
			{
				for (const FString& ChoiceRow : WrappedChoices[Index])
				{
					DrawTextLine(
						DrawCanvas,
						Font,
						ChoiceRow,
						FVector2D(TextX, CursorY),
						FLinearColor(0.88f, 0.92f, 1.f, 1.f),
						ChoiceScale);
					CursorY += ChoiceLineH;
				}
				CursorY += 4.f;
			}
			{
				const FString VoteLine = View.bIsVoting
					? FString::Printf(TEXT("[1-9] голосовать | %d/%d | %.0fs"), View.VotesReceived, View.TotalEligibleVoters, View.VoteTimeRemainingSec)
					: TEXT("[1-9] выбрать ответ");
				DrawTextLine(
					DrawCanvas,
					Font,
					VoteLine,
					FVector2D(TextX, CursorY),
					FLinearColor(0.55f, 0.55f, 0.55f, 0.95f),
					HintScale);
			}
		}
		else if (View.bCanAdvance)
		{
			DrawTextLine(
				DrawCanvas,
				Font,
				TEXT("Далее [F]"),
				FVector2D(TextX, CursorY),
				FLinearColor(0.75f, 0.75f, 0.75f, 1.f),
				AdvanceScale);
		}
	}

	static void DrawQuestJournal(
		UCanvas* DrawCanvas,
		UFont* Font,
		const FBTZNarrativeReplicatedSnapshot& Snapshot,
		FName PinnedQuestId)
	{
		if (!DrawCanvas || !Font || PinnedQuestId.IsNone())
		{
			return;
		}

		const FBTZQuestJournalEntry* PinnedEntry = Snapshot.JournalEntries.FindByPredicate(
			[PinnedQuestId](const FBTZQuestJournalEntry& Entry)
			{
				return Entry.QuestId == PinnedQuestId;
			});
		if (!PinnedEntry)
		{
			return;
		}

		constexpr float TextScale = 0.82f;
		constexpr float PaddingX = 12.f;
		constexpr float PaddingY = 10.f;
		constexpr float RowGap = 4.f;
		const FVector2D Origin(18.f, 18.f);

		FString Row = PinnedEntry->DisplayName.ToString();
		if (PinnedEntry->StageIndex > 0)
		{
			Row += FString::Printf(TEXT(" (%d)"), PinnedEntry->StageIndex);
		}

		const FString Header = TEXT("Квесты");
		float HeaderW = 0.f;
		float HeaderH = 0.f;
		DrawCanvas->StrLen(Font, Header, HeaderW, HeaderH);

		float RowW = 0.f;
		float RowH = 0.f;
		DrawCanvas->StrLen(Font, Row, RowW, RowH);

		const float MaxRowW = FMath::Max(HeaderW * TextScale, RowW * TextScale);
		const float TotalH = HeaderH * TextScale + RowGap + 2.f + RowH * TextScale + RowGap;

		const FVector2D BoxSize(
			FMath::Max(160.f, MaxRowW + PaddingX * 2.f),
			TotalH + PaddingY * 2.f);

		FCanvasTileItem Bg(Origin, BoxSize, FLinearColor(0.02f, 0.02f, 0.02f, 0.88f));
		Bg.BlendMode = SE_BLEND_Translucent;
		DrawCanvas->DrawItem(Bg);

		float CursorY = Origin.Y + PaddingY;
		const float TextX = Origin.X + PaddingX;

		DrawTextLine(
			DrawCanvas,
			Font,
			Header,
			FVector2D(TextX, CursorY),
			FLinearColor(1.f, 0.85f, 0.25f, 1.f),
			TextScale);
		CursorY += HeaderH * TextScale + RowGap + 2.f;

		DrawTextLine(
			DrawCanvas,
			Font,
			Row,
			FVector2D(TextX, CursorY),
			FLinearColor(0.92f, 0.92f, 0.92f, 1.f),
			TextScale);
	}
}

void ABTZHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas && !DebugCanvas)
	{
		return;
	}

	// DebugCanvas — верхний слой HUD, рисуем поверх обычного Canvas и UMG.
	UCanvas* DrawCanvas = DebugCanvas ? DebugCanvas : Canvas;
	if (!DrawCanvas)
	{
		return;
	}

	ABTZPlayerController* PC = Cast<ABTZPlayerController>(PlayerOwner);
	if (!PC)
	{
		return;
	}

	const FVector2D View(DrawCanvas->SizeX, DrawCanvas->SizeY);
	const FVector2D Center(View.X * 0.5f, View.Y * 0.5f);

	if (const UBTZGameInstance* GI = GetGameInstance<UBTZGameInstance>())
	{
		const float Countdown = GI->GetTravelCountdownDisplay();
		if (Countdown > 0.f)
		{
			if (UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr)
			{
				const int32 SecondsLeft = FMath::Max(1, FMath::CeilToInt(Countdown));
				const FString Text = FString::Printf(TEXT("%d"), SecondsLeft);

				constexpr float TextScale = 2.2f;
				constexpr float PadX = 22.f;
				constexpr float PadY = 10.f;
				float TextW = 0.f;
				float TextH = 0.f;
				DrawCanvas->StrLen(Font, Text, TextW, TextH);
				TextW *= TextScale;
				TextH *= TextScale;

				const float BoxW = TextW + PadX * 2.f;
				const float BoxH = TextH + PadY * 2.f;
				const float BoxX = (View.X - BoxW) * 0.5f;
				const float BoxY = View.Y - BoxH - 48.f;

				FCanvasTileItem Bg(
					FVector2D(BoxX, BoxY),
					FVector2D(BoxW, BoxH),
					FLinearColor(0.05f, 0.55f, 0.12f, 0.92f));
				Bg.BlendMode = SE_BLEND_Translucent;
				DrawCanvas->DrawItem(Bg);

				FCanvasTextItem TextItem(
					FVector2D(BoxX + PadX, BoxY + PadY),
					FText::FromString(Text),
					Font,
					FLinearColor::White);
				TextItem.Scale = FVector2D(TextScale, TextScale);
				TextItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.65f));
				DrawCanvas->DrawItem(TextItem);
			}
		}
	}

	if (const UBTZNarrativeSettings* NarrativeSettings = UBTZNarrativeSettings::Get())
	{
		if (NarrativeSettings->bShowQuestJournalOnHud)
		{
			if (const UBTZNarrativeSubsystem* Narrative = UBTZNarrativeSubsystem::Get(GetWorld()))
			{
				const FBTZNarrativeReplicatedSnapshot& Snapshot = Narrative->GetJournalSnapshotForUI();
				FName PinnedQuestId = NAME_None;
				if (UBTZPlayerNarrativeComponent* PlayerNarrative = PC->GetPlayerNarrativeComponent())
				{
					PlayerNarrative->SanitizePinnedQuest(Snapshot.JournalEntries);
					PinnedQuestId = PlayerNarrative->GetPinnedQuestId();
				}

				if (UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr)
				{
					BTZHudDraw::DrawQuestJournal(DrawCanvas, Font, Snapshot, PinnedQuestId);
				}
			}
		}
	}

	if (PC->IsDebugModeActive())
	{
		constexpr float Len = 8.f;
		constexpr float Gap = 3.f;
		const FLinearColor Red(1.f, 0.f, 0.f, 1.f);

		auto Line = [&](const FVector2D A, const FVector2D B)
		{
			FCanvasLineItem L(A, B);
			L.SetColor(Red);
			L.LineThickness = 1.0f;
			DrawCanvas->DrawItem(L);
		};

		Line(FVector2D(Center.X - Gap - Len, Center.Y), FVector2D(Center.X - Gap, Center.Y));
		Line(FVector2D(Center.X + Gap, Center.Y), FVector2D(Center.X + Gap + Len, Center.Y));
		Line(FVector2D(Center.X, Center.Y - Gap - Len), FVector2D(Center.X, Center.Y - Gap));
		Line(FVector2D(Center.X, Center.Y + Gap), FVector2D(Center.X, Center.Y + Gap + Len));
	}

	if (PC->IsDebugModeActive() && GEngine)
	{
		const FBTZLootSearchClientState& S = PC->GetLootSearchClientState();
		const FBTZLootSearchTargetKey& K = S.ActiveKey;

		const FString Line1 = FString::Printf(
			TEXT("LootSearch: active=%d fully=%d revealed=%d total=%d interval=%.2f"),
			static_cast<int32>(S.bSearchActive),
			static_cast<int32>(S.bFullySearched),
			S.RevealedItemIds.Num(),
			S.TotalItems,
			S.RevealIntervalSec);

		const FString Line2 = FString::Printf(
			TEXT("Key: valid=%d srcUid=%u rootId=%u scope=%u"),
			static_cast<int32>(K.IsValid()),
			K.SourceActorUid,
			K.StorageRootId,
			static_cast<uint32>(K.Scope));

		if (UFont* Font = GEngine->GetSmallFont())
		{
			FCanvasTextItem T1(FVector2D(20.f, 20.f), FText::FromString(Line1), Font, FLinearColor(0.85f, 0.9f, 1.f, 1.f));
			T1.EnableShadow(FLinearColor::Black);
			DrawCanvas->DrawItem(T1);

			FCanvasTextItem T2(FVector2D(20.f, 38.f), FText::FromString(Line2), Font, FLinearColor(0.85f, 0.9f, 1.f, 1.f));
			T2.EnableShadow(FLinearColor::Black);
			DrawCanvas->DrawItem(T2);
		}
	}

	const bool bCanPickup = PC->GetCenterCanPickup();
	const bool bCanOpen = PC->GetCenterCanOpen();
	if (bCanPickup || bCanOpen)
	{
		const bool bOpenSelected = PC->GetCenterOpenSelected();
		const FVector2D LootCenter(Center.X, Center.Y + 72.f);

		if (UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr)
		{
			constexpr float TextScale = 0.75f;
			constexpr float PaddingX = 10.f;
			constexpr float PaddingY = 6.f;

			const FString PickupStr(TEXT("Поднять"));
			const FString OpenStr(TEXT("Открыть"));

			float PickupW = 0.f;
			float PickupH = 0.f;
			float OpenW = 0.f;
			float OpenH = 0.f;
			DrawCanvas->StrLen(Font, PickupStr, PickupW, PickupH);
			DrawCanvas->StrLen(Font, OpenStr, OpenW, OpenH);

			const float RowTextH = FMath::Max(PickupH, OpenH) * TextScale;
			const float RowH = RowTextH + PaddingY * 2.f;
			const float BoxH = RowH * (bCanOpen ? 2.f : 1.f);
			const float TextMaxW = FMath::Max(PickupW, bCanOpen ? OpenW : 0.f) * TextScale;
			const float BoxW = FMath::Max(90.f, TextMaxW + PaddingX * 2.f);

			const FVector2D BoxSize(BoxW, BoxH);
			const FVector2D BoxPos(LootCenter.X - BoxSize.X * 0.5f, LootCenter.Y - BoxSize.Y * 0.5f);

			FCanvasTileItem Bg(BoxPos, BoxSize, FLinearColor(0.02f, 0.02f, 0.02f, 0.85f));
			Bg.BlendMode = SE_BLEND_Translucent;
			DrawCanvas->DrawItem(Bg);

			auto DrawRow = [&](const int32 RowIdx, const FString& Text, const bool bActive, const bool bSelected)
			{
				const FVector2D RowPos(BoxPos.X, BoxPos.Y + RowH * static_cast<float>(RowIdx));
				const FVector2D RowSize(BoxSize.X, RowH);

				const FLinearColor RowColor = bSelected
					? FLinearColor(0.20f, 0.20f, 0.20f, 0.95f)
					: FLinearColor(1.f, 1.f, 1.f, 0.10f);
				FCanvasTileItem Row(RowPos, RowSize, RowColor);
				Row.BlendMode = SE_BLEND_Translucent;
				DrawCanvas->DrawItem(Row);

				const FLinearColor Active = FLinearColor(1.f, 1.f, 1.f, 1.f);
				const FLinearColor Inactive = FLinearColor(0.45f, 0.45f, 0.45f, 0.9f);
				const FLinearColor Selected = FLinearColor(1.0f, 0.85f, 0.25f, 1.f);
				const FLinearColor TxtCol = bActive ? (bSelected ? Selected : Active) : Inactive;

				FCanvasTextItem Txt(FVector2D(RowPos.X + PaddingX, RowPos.Y + PaddingY), FText::FromString(Text), Font, TxtCol);
				Txt.EnableShadow(FLinearColor::Black);
				Txt.Scale = FVector2D(TextScale, TextScale);
				DrawCanvas->DrawItem(Txt);
			};

			DrawRow(0, PickupStr, bCanPickup, !bOpenSelected);
			if (bCanOpen)
			{
				DrawRow(1, OpenStr, true, bOpenSelected);
			}
		}
	}

	// Подсказка «Говорить» (скрыта во время диалога).
	if (!PC->IsDialogueSessionActive())
	{
		if (UBTZPlayerNarrativeComponent* Narrative = PC->GetPlayerNarrativeComponent())
		{
			Narrative->UpdateTalkPrompt();

			if (Narrative->ShouldDrawTalkPromptOnHud())
			{
				if (UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr)
				{
					BTZHudDraw::DrawCenterPromptBox(
						DrawCanvas,
						Font,
						Center,
						TEXT("Говорить [F]"),
						Narrative->GetTalkTargetDisplayName(),
						Narrative->HasTalkTargetInRange());
				}
			}
		}
	}

	// Окно диалога — последним, поверх HUD/UMG/всего остального (скрыто во время торговли).
	if (PC->IsDialogueSessionActive()
		&& PC->GetActiveDialogueView().bSessionActive
		&& !PC->IsShopSessionActive())
	{
		if (UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr)
		{
			BTZHudDraw::DrawDialoguePanel(DrawCanvas, Font, PC->GetActiveDialogueView());
		}
	}
}
