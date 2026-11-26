# Диалоги: как устроены и как заводить новый

Архитектурная памятка BackToZaraysk: dialogue asset, graph → compile, сессия, условия/эффекты, coop-голосование и чеклист настройки.

Исходники: `Source/BackToZaraysk/Narrative/Dialogue/` (+ Components, UI)  
Редактор: `Source/BackToZarayskEditor/Dialogue/`  
Настройки: Project Settings → **BTZ Narrative** (`UBTZNarrativeSettings`)  
Квесты (эффекты Start/Complete): см. `Docs/Quest_Setup_Guide.md`  
Магазин (OpenShop): см. `Docs/Trade_Setup_Guide.md`  
NPC / участники: см. `Docs/Characters_Setup_Guide.md`

---

## Главная идея

Авторский граф (Start / Line / Choice) **компилируется** в flat-данные `UBTZDialogueAsset`. Runtime читает только compiled nodes. Authority ведёт `UBTZDialogueSession`; UI — `UBTZDialogueWidget`. Эффекты на узлах/выборах двигают квесты и факты.

```
Interact  →  Participant → ResolveDialogueAsset → Start candidate
          →  DialogueSession (solo / coop)
          →  Client view → DialogueWidget
          →  OnEnter / OnPick Effects → NarrativeSubsystem
```

---

## Основные сущности

| Сущность | Класс | Роль |
|----------|-------|------|
| **Asset** | `UBTZDialogueAsset` | Runtime data: Nodes + StartNodeCandidates |
| **Graph nodes** | `UBTZDialogueGraphNode_Start/Line/Choice` | Authoring в редакторе |
| **Compiler** | `BTZDialogueGraphCompiler` | Graph → flat asset |
| **Session** | `UBTZDialogueSession` | Authority flow, vote |
| **Voting** | `BTZDialogueVoting` | Majority + host tie-break |
| **NPC** | `UBTZNarrativeParticipantComponent` | PrimaryDialogue, bindings, story |
| **Player** | `UBTZPlayerNarrativeComponent` | Talk target, start RPC |
| **UI** | `UBTZDialogueWidget` / `UBTZTalkPromptWidget` | Реплики и choices |

---

## Поля `UBTZDialogueAsset`

| Поле | Назначение |
|------|------------|
| `DialogueId` | Стабильный id ассета |
| `DefaultSpeakerName` | Имя говорящего по умолчанию |
| `bStoryDialogue` | «Сюжетный диалог» — нужен для coop-сессии |
| `StartNodeCandidates` | Точки входа (Priority + Conditions) |
| `Nodes` | Flat nodes после Compile |
| `bGraphCompiled` | Флаг успешной компиляции |

Runtime **не** читает graph — только после Compile.

---

## Типы узлов (graph → runtime)

| Graph | Runtime | Ключевые поля |
|-------|---------|---------------|
| **Start** | `FBTZDialogueStartCandidate` | `StartNodeId`, `Priority`, `Conditions` |
| **Line** | `FBTZDialogueNode` (`bIsChoiceNode=false`) | `LineText`/`LineId`, `NextNodeId`, `EnterConditions`, `OnEnterEffects`, `bEndsDialogue`, `GestureTag`, `MinDisplaySec` |
| **Choice** | `FBTZDialogueNode` (`bIsChoiceNode=true`) | `Choices[]`, `bIsHubNode`, `bRequirePartyVote` |

### Choice option (`FBTZDialogueChoice`)

| Поле | Назначение |
|------|------------|
| `ChoiceText` / `ChoiceTextKey` | Текст / ключ String Table |
| `TargetNodeId` | Куда ведёт выбор |
| `ShowConditions` | Видимость опции |
| `OnPickEffects` | Эффекты при выборе |

Старт: среди кандидатов, прошедших Conditions, берётся **максимальный Priority** (при равенстве — меньший `StartNodeId` лексикографически).

При входе в узел: `EnterConditions` fail → конец диалога; иначе `OnEnterEffects`. Choices фильтруются `ShowConditions`; пустой список → конец.

Hub (`bIsHubNode`) сбрасывает счётчик revisits; non-hub >16 revisit → force end. Max steps сессии ≈ 512.

---

## Как стартует диалог

1. Игрок в радиусе Talk → prompt.
2. Interact → `Server_RequestStartDialogue`.
3. `AuthorityTryStartDialogue` → `ResolveDialogueAsset`.
4. `ResolveStartNode` → создаётся `UBTZDialogueSession`.
5. Клиентам уходит view → `UBTZDialogueWidget`.

### Разрешение ассета на NPC

1. `DialogueBindings` — max `Priority` среди прошедших `StartConditions` (не bark).
2. Иначе `PrimaryDialogue`.
3. Иначе builtin gym, если `bUseBuiltinTestDialogueIfNoAsset`.

Дистанции (settings): `TalkInteractDistanceCm` / `TalkPromptDistanceCm` (часто ~200).

---

## NPC (`UBTZNarrativeParticipantComponent`)

| Поле | Назначение |
|------|------------|
| `PrimaryDialogue` | Диалог по умолчанию |
| `BarkDialogue` | Короткие реплики |
| `DialogueBindings` | Несколько ассетов с Conditions + Priority |
| `bStoryCritical` | «Сюжетный персонаж» — для coop |
| `NarrativeIdentityId` | Факт `Narrative.NpcDead.{Id}` |
| `FailQuestIdsOnDeath` | Провал квестов при смерти |
| `ShopDefinition` | Effect OpenShop |
| `BotQuestOffers` | Поручения Continuum после trade |

---

## Coop и голосование

### Когда сессия coop (несколько игроков в одном диалоге)

Нужны **все** условия:

1. NPC: `bStoryCritical == true`
2. Asset: `bStoryDialogue == true`
3. Другие игроки в радиусе `StoryDialoguePartyRadiusCm` (default ~1000 см) от NPC

Иначе — solo только для initiator.

### Голосование на choice

- На choice-ноде с `bRequirePartyVote == true` и **>1** участника → фаза Voting.
- Без флага в coop выбор применяет сразу нажавший.
- Таймаут: `DialogueVoteTimeoutSec` (default 30).
- Победитель: большинство; ничья → голос Host; иначе первый из tie.
- Snapshot голосов: `ABTZGameState` (`FBTZDialogueVoteSnapshot`).

---

## Conditions / Effects на узлах

| Место | Conditions | Effects |
|-------|------------|---------|
| Start candidate | кто может войти | — |
| Line / Choice node | `EnterConditions` | `OnEnterEffects` |
| Choice option | `ShowConditions` | `OnPickEffects` |

Типичный quest flow на choice:

```
OnPickEffects:
  StartQuest     ParamA = MyQuestId
  CompleteQuest  ParamA = MyQuestId
  SetFact        ParamA = Some.Fact
  GiveReward
  OpenShop
  EndDialogue
```

Полные таблицы типов — в `Docs/Quest_Setup_Guide.md`.

Полезные условия для веток:

| Condition | Пример |
|-----------|--------|
| HasFact | `Zone.Visited.2` — после ReachLocation |
| QuestStateEquals | квест Active / Completed |
| QuestCounterAtLeast | этап выполнен |
| HasFact + Invert | «пока факта нет» |

---

## Localization / compile

1. Редактировать graph в Dialogue Asset Editor.
2. **Compile** → заполняет `Nodes`, `StartNodeCandidates`, `bGraphCompiled`.
3. `LineId` / `ChoiceTextKey` → String Table (`DialogueStringTable` в settings).
4. Fallback: inline `LineText` / `ChoiceText`.
5. VO: `DialogueVODataTable` (row = LineId); gestures: `DialogueGestureDataTable` (row = GestureTag).

Без Compile runtime не увидит изменения графа.

---

## Чеклист нового диалога

1. Создать `UBTZDialogueAsset`, задать `DialogueId`, `DefaultSpeakerName`.
2. Graph: минимум один Start → Line/Choice; при необходимости несколько Start с Conditions/Priority.
3. Compile без ошибок; проверить Compile Diff / Validation.
4. Сюжетный coop: `bStoryDialogue` на asset + `bStoryCritical` на NPC; `bRequirePartyVote` на критичных choices.
5. Повесить effects/conditions (квесты, факты, shop, EndDialogue).
6. На NPC: `PrimaryDialogue` и/или `DialogueBindings` (квестовая ветка — выше Priority).
7. Loc keys + String Table / VO / gestures по необходимости.
8. PIE: Talk → advance/choice; для квеста — journal / `BTZ.Narrative.Dump`.

---

## Практические правила

- Всегда **Compile** после правок графа.
- Гейты «можно ли начать квест» — на Start / binding / choice conditions, не только на `StartConditions` дефа квеста.
- Сюжетный coop требует **и** NPC `bStoryCritical`, **и** asset `bStoryDialogue`, **и** партию у NPC.
- `bRequirePartyVote` по умолчанию **false** — включайте точечно на важных choices.
- Hub-ноды для меню «поговорить / торговать / уйти», чтобы не упираться в revisit-лимит.

---

## Что проверить в игре

- Prompt Talk → открывается нужный ассет / binding.
- Ветки с ShowConditions появляются только когда нужно.
- StartQuest / CompleteQuest обновляют журнал.
- Coop: все в радиусе → общая сессия; vote на flagged choices.
- Смерть story NPC → `Narrative.NpcDead.*` и FailQuestIds.
- OpenShop открывает магазин с `ShopDefinition` NPC.

---

## Связанные файлы

| Путь | Содержание |
|------|------------|
| `Narrative/Dialogue/BTZDialogueAsset.*` | Runtime asset |
| `Narrative/Dialogue/BTZDialogueSession.*` | Сессия / vote |
| `Narrative/Dialogue/BTZDialogueVoting.*` | Голосование |
| `Narrative/Components/BTZNarrativeParticipantComponent.*` | NPC |
| `Narrative/Components/BTZPlayerNarrativeComponent.*` | Игрок |
| `Narrative/UI/BTZDialogueWidget.*` | UI |
| `Narrative/BTZNarrativeSubsystem.*` | Start dialogue |
| `Editor/Dialogue/BTZDialogueGraphCompiler.*` | Compile |
| `Docs/Quest_Setup_Guide.md` | Квесты |
| `Docs/Continuum_Setup_Guide.md` | Зоны / facts Zone.Visited |
