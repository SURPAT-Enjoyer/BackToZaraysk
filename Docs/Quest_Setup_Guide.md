# Квесты: как устроены и как заводить новый

Архитектурная памятка BackToZaraysk: определения квестов, цели, факты, журнал, bot-quests Continuum и чеклист настройки.

Обзор всего проекта: `Docs/Project_Overview.md`

Исходники: `Source/BackToZaraysk/Narrative/` (+ `AI/Economy/BTZBotQuestSubsystem.*` для ботов)  
Редактор: `Source/BackToZarayskEditor/Quest/`  
Настройки: Project Settings → **BTZ Narrative** (`UBTZNarrativeSettings`)  
Зоны для ReachLocation: см. `Docs/Continuum_Setup_Guide.md`  
Диалоги (старт/сдача): см. `Docs/Dialogue_Setup_Guide.md`  
Персонажи / NPC: см. `Docs/Characters_Setup_Guide.md`  
Магазины: см. `Docs/Trade_Setup_Guide.md`

---

## Главная идея

Квесты игрока живут **authority-only** в `UBTZNarrativeSubsystem`. Старт/прогресс/сдача чаще всего идут через **эффекты диалога**. Журнал реплицируется клиентам через `ABTZNarrativeNetState`. Поручения Continuum-ботов — отдельный путь и **не** попадают в журнал игрока.

```
Диалог / зона / console  →  Start / Advance / Complete + Facts
Active + shared           →  Journal snapshot → NetState → HUD / вкладка «Журнал»
Continuum-бот у торговца  →  FBTZBotActiveQuest (свой прогресс)
```

---

## Основные сущности

| Сущность | Класс | Роль |
|----------|-------|------|
| **Subsystem** | `UBTZNarrativeSubsystem` | Факты, runtime-квесты, zone poll, save, journal |
| **Quest def** | `UBTZQuestDefinition` | Primary Data Asset квеста |
| **Objective** | `FBTZQuestObjectiveDef` | Тип цели + `ParamA` + `RequiredCount` |
| **Registry** | `BTZQuestRegistry` | Поиск дефа по `QuestId` из settings |
| **Conditions / Effects** | `FBTZNarrativeCondition` / `FBTZNarrativeEffect` | Гейты и действия |
| **Net journal** | `ABTZNarrativeNetState` | Реплицируемый snapshot журнала |
| **Save** | `UBTZNarrativeSaveGame` | Facts + quests + reputation |
| **Bot quests** | `UBTZBotQuestSubsystem` | Поручения Continuum у vendor |

---

## Поля `UBTZQuestDefinition`

| Поле | Назначение |
|------|------------|
| `QuestId` | Стабильный id (эффекты, registry, console) |
| `DisplayName` / `Description` | Журнал / UI |
| `Objectives` | Список целей |
| `StartConditions` | Гейты для **bot offer** (не для `AuthorityStartQuest` игрока) |
| `OnStartEffects` / `OnCompleteEffects` | При первом старте / первой сдаче |
| `bAvailableToBots` | Можно выдать Continuum-боту у торговца |
| `BotMappedGoal` | Long-term goal бота при принятии |
| `bSharedWithAllPlayers` | `true` → попадает в общий journal snapshot (default) |

---

## Цели (`FBTZQuestObjectiveDef`)

| Поле | Назначение |
|------|------------|
| `ObjectiveId` | Ключ счётчика / id цели |
| `Type` | `EBTZQuestObjectiveType` |
| `ParamA` | Смысл зависит от Type |
| `RequiredCount` | Минимум 1 |

| Type | ParamA | Как двигается у игрока | У бота Continuum |
|------|--------|------------------------|------------------|
| **ReachLocation** | Continuum `ZoneId` (`"2"`) | Poll зон (~0.5 с) при **Active** квесте | `AuthorityNotifyBotReachedZone` |
| **KillCount** | `Faction_*` или пусто | Авто **нет** — через effects / custom | Online kill + offline combat |
| **CollectItem** | item id | Авто **нет** | Через Progress |
| **TalkToNpc** | `NarrativeIdentityId` giver | Обычно effect в диалоге | Return to vendor |
| **Custom** | — | Effects | Progress |
| **None** | — | Ошибка валидатора | — |

Пример ReachLocation (как в Continuum guide):

```
Type = ReachLocation
ParamA = "2"
ObjectiveId = ReachedForest
RequiredCount = 1
```

---

## Zone.Visited и ReachLocation

1. Игрок стоит в зоне с `ZoneId > 0`.
2. Есть **Active** квест с `ReachLocation` на эту зону → counter до `RequiredCount`.
3. Тогда ставится факт `Zone.Visited.{ZoneId}`.
4. Без активного ReachLocation на зону проход **ничего не делает**.

---

## Выдача квеста при входе в зону

На **`ABTZContinuumZoneNode`** → **Continuum|Zone|Narrative** → **`QuestGrantsOnEnter`**:

| Поле | Назначение |
|------|------------|
| `QuestId` | Id квеста (как в Quest DA) |
| `GrantConditions` | Условия (HasFact, QuestStateEquals, …); пусто = Always |
| `OnGrantEffects` | Доп. эффекты после `StartQuest` (SetFact, GiveReward, …) |
| `bEnabled` | Включить/выключить запись |

**Поведение:**

- Срабатывает при **первом входе** игрока в зону (переход `ZoneId`, не каждый poll).
- Authority-only; shared journal как у обычного `StartQuest`.
- Квест **не выдаётся**, если его `State != Inactive` (Active / Completed / Failed).
- Условия `FactionAttitude` / `WorldActorDead` в зоне **не работают** (нет DialogueTarget) — используйте HasFact / QuestState / Reputation.

Пример: старт демо-квеста при входе в сектор — на Zone Node добавить grant с `QuestId = DA_Demo_Quest_Test`.

Подробнее: `Docs/Continuum_Setup_Guide.md` § «Квесты и зоны».

---

## Журнал и мультиплеер

- В snapshot попадают только `State == Active`.
- Если `bSharedWithAllPlayers == false` — запись в общий journal **не** уходит.
- Completed / Failed в journal snapshot не отображаются.
- UI: HUD (`bShowQuestJournalOnHud`) и вкладка «Журнал» в инвентаре.
- **Закрепление:** в журнале — галочка у строки квеста; на HUD (левый верх) показывается **только закреплённый** квест (один или ни одного). Состояние локально на `UBTZPlayerNarrativeComponent`.
- Клиенты читают через `GetJournalSnapshotForUI()` → NetState (fallback GameState / local).

---

## Игрок vs Continuum bot

| | Игрок | Continuum bot |
|--|-------|---------------|
| Хранение | `NarrativeSubsystem::Quests` | `AgentRecord::ActiveBotQuests` |
| Старт | Effect `StartQuest` / console / **Zone enter grant** | После trade: `BotQuestOffers` + `bAvailableToBots` |
| Журнал | Да (если shared) | Нет |
| Сдача | Effect `CompleteQuest` | Return to giver vendor |
| Story NPC | — | `bStoryCritical` боты **не** берут bot-quests |

---

## Conditions (гейты)

| Type | ParamA | ParamB / IntParam |
|------|--------|-------------------|
| Always | — | — |
| HasFact | FactId | — |
| QuestStateEquals | QuestId | IntParam = `EBTZQuestState` (0 Inactive … 3 Failed) |
| QuestCounterAtLeast | QuestId | ParamB = CounterId, IntParam = min |
| ReputationAtLeast | порог (atoi) | IntParam = faction |
| FactionAttitude | desired attitude | vs DialogueTarget |
| WorldActorDead | — | DialogueTarget dead |
| CustomTag | tag | сейчас всегда true |
| `bInvert` | — | инверсия |

Пустой список условий = true.

---

## Effects (действия)

| Type | ParamA | Примечание |
|------|--------|------------|
| SetFact / ClearFact | FactId | `bBoolParam`, `IntParam` |
| **StartQuest** | QuestId | Active + `OnStartEffects` |
| **AdvanceQuest** | QuestId | ParamB = CounterId; counter += 1; StageDelta = IntParam |
| **CompleteQuest** | QuestId | Completed + `OnCompleteEffects` |
| **FailQuest** | QuestId | Failed |
| AddReputation | delta | Faction в IntParam |
| GiveReward | — | `RewardItems[]` |
| EndDialogue / OpenShop | — | контекст диалога |

Где вешаются: dialogue nodes/choices, `OnStart`/`OnComplete` квеста, binding `StartConditions`.

---

## Как создать квест и привязать

1. Content Browser → `UBTZQuestDefinition`.
2. Уникальный `QuestId`, `DisplayName`, objectives.
3. **Обязательно** добавить в Project Settings → BTZ Narrative → **Quest Definition Assets**.
4. На NPC (`UBTZNarrativeParticipantComponent`):
   - игрок — диалог с effects Start / Complete (`ParamA` = QuestId);
   - боты — `BotQuestOffers[]` + на дефе `bAvailableToBots`.
5. Опционально: `FailQuestIdsOnDeath`, `NarrativeIdentityId`, `bStoryCritical`.

---

## Чеклист нового квеста

1. Создать `UBTZQuestDefinition`, уникальный `QuestId`, непустой `DisplayName`.
2. Заполнить `Objectives` (валидные Type, ObjectiveId, ParamA).
3. Добавить в **Quest Definition Assets**.
4. Для игрока: в диалоге effects Start / Advance / Complete.
5. Для ReachLocation: `ParamA = ZoneId`, зоны Continuum размечены.
6. Shared journal: `bSharedWithAllPlayers = true` (если нужен всем).
7. Для bot: `bAvailableToBots`, `BotMappedGoal`, offer на vendor.
8. Сюжетный NPC: `FailQuestIdsOnDeath` + `NarrativeIdentityId`.
9. PIE: `BTZ.Narrative.StartQuest <Id>`, `BTZ.Narrative.Dump`, HUD/журнал.
10. Quest validator в asset editor.

---

## Практические правила

- Без записи в `QuestDefinitionAssets` Start может сработать, но journal/registry «слепые».
- `StartConditions` на дефе гейтят **bot offer**, не старт игрока — гейты игрока ставьте в диалог / bindings.
- Player KillCount / CollectItem **без** авто-hooks — планируйте через effects.
- `Zone.Visited` ставится только при активном ReachLocation.

---

## Console (PIE)

| Команда | Действие |
|---------|----------|
| `BTZ.Narrative.Dump` | Facts, quests, journal |
| `BTZ.Narrative.StartQuest <QuestId>` | Старт |
| `BTZ.Narrative.SetFact <Id> <0\|1> [int]` | Fact |
| `BTZ.Narrative.Save` / `Load` | Persistence |

---

## Связанные файлы

| Путь | Содержание |
|------|------------|
| `Narrative/Quest/BTZQuestDefinition.*` | Деф квеста |
| `Narrative/Quest/BTZQuestObjectiveTypes.h` | Objectives |
| `Narrative/Quest/BTZQuestRegistry.*` | Lookup |
| `Narrative/BTZNarrativeSubsystem.*` | Runtime |
| `Narrative/BTZNarrativeNetState.*` | Journal net |
| `Narrative/BTZNarrativeConditions.*` / `BTZNarrativeEffects.*` | Evaluate / Apply |
| `Narrative/BTZNarrativeSettings.*` | Project Settings |
| `AI/Economy/BTZBotQuestSubsystem.*` | Bot quests |
| `Docs/Dialogue_Setup_Guide.md` | Диалоги |
| `Docs/Continuum_Setup_Guide.md` | Зоны |
