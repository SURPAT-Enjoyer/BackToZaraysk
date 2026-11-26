# Continuum: как устроен и как заводить новую локацию

Архитектурная памятка BackToZaraysk: зоны, якоря, offline/online симуляция, **гибридный inter-map travel** между отдельными `.umap`, миграция и чеклист настройки.

Исходники: `Source/BackToZaraysk/AI/Continuum/`, `Source/BackToZaraysk/Travel/`  
Настройки: Project Settings → **BTZ Continuum** (`UBTZContinuumSettings`, `Config/DefaultGame.ini`)  
Глобальный граф карт: `UBTZGameInstance::GlobalWorldGraph` (выбор Data Asset)  
Связанные гайды: `Docs/Project_Overview.md` (§3.2, §6.1), `Docs/Quest_Setup_Guide.md`, `Docs/Dialogue_Setup_Guide.md`, `Docs/Characters_Setup_Guide.md`, `Docs/Trade_Setup_Guide.md`, `Docs/Save_Load_Guide.md`

---

## Главная идея

Continuum держит ботов рядом с игроком как полноценных pawn-ов (`ABTZBotCharacter` с AI), а далеко — как lightweight records (`FBTZContinuumAgentRecord`), которые всё равно живут: ходят по зонам, дерутся, торгуют и сохраняются.

На **активной карте** симуляцией владеет локальный `UBTZContinuumSubsystem` (WorldSubsystem) — в его `Agents` лежат **все** records сессии (и on-map, и off-map).  
`UBTZGlobalContinuumSubsystem` (GameInstanceSubsystem) хранит канонический runtime snapshot, переживает `ServerTravel` и **сам** тикает off-map агентов только когда local Continuum отсутствует (между картами / tear-down).

```
Игрок рядом  →  online pawn (полный AI)
Игрок далеко →  offline record (симуляция шагами)
Игрок вернулся → wake / respawn pawn из record

Карта A → ServerTravel → Карта B:
  local Continuum A  →  Capture snapshot  →  Global Continuum
  (нет local)        →  Global тикает off-map
  Global Continuum   →  Restore snapshot  →  local Continuum B
```

Модель близка к гибриду Stalker 1935: **отдельные level-файлы**, но **единая persistent-симуляция** поверх них.

---

## Полный обзор системы Continuum

### Что это

`Continuum` — это система “живого мира” для NPC, которая удерживает их присутствие в игре **независимо от того, рядом ли игрок**.

Ключевая идея: NPC в Continuum хранится как **record** (каноническое состояние агента: позиция, presence, цели, `AssignedJobId`, squad, travel-состояние, HP и т.п.), а “полноценный” pawn (`ABTZBotCharacter` + AI) создаётся **только** когда игрок достаточно близко.

В итоге:
- **online** — игрок видит NPC как настоящего бота (полный AI + анимации/поведение);
- **offline** — игрок видит сохранённую/абстрактную копию: record продолжает жить шагами (offline step + offline combat + offline trade + миграция).

### Зачем это нужно (почему так)

1. **Непрерывность мира**  
   В больших локациях невозможно держать всех NPC активными на каждом фрейме. Continuum даёт ощущение, что мир “шевелится”: патрули, работа на точках, стычки, торговля, миграции и респавн.

2. **Производительность**  
   Offline-модули специально рассчитаны на то, чтобы не требовать NavMesh/полного Behavior Tree на всю карту: симуляция идёт по правилам и шагам.

3. **Связность событий через смену карт**  
   Дальний travel и `ServerTravel` не должны “замораживать” мир. Поэтому runtime переносится между картами через `UBTZGlobalContinuumSubsystem`.

4. **Одинаковая модель для single + co-op**  
   Authority — на сервере/хосте; у игроков рендер “близости”, но состояние record’ов единое.

### Откуда бралась задумка

Вдохновение — гибридная модель “живого мира” из `Stalker 1935`: разные level’ы, но ощущение единой экосистемы.

В BackToZaraysk это реализовано как более модульный pipeline:
- records вместо тяжелых AI вдали;
- online pawn как представление при приближении;
- **двухслойная архитектура Local + Global**, чтобы переносить runtime через travel **без двойной симуляции**.

Дополнительно, “job/anchor” логика нужна, чтобы offline-агенты не превращались в бесцельный патруль: они имеют направленную жизнь (работа на Job Points, миграция, оффлайн-боестолкновения и trade по правилам).

### Как устроено (основные части)

1. **Двухслойный runtime**
   - `UBTZContinuumSubsystem` (Local, `UWorld`) — владеет records на загруженной карте и отвечает за online/offline, offline step, combat/trade/economy и локальные таймеры.
   - `UBTZGlobalContinuumSubsystem` (Global, `UGameInstance`) — хранит канонический snapshot и тикает off-map только в моменты, когда локального Continuum нет (между картами/tear-down).

2. **Граф карт и travel-context**
   - `UBTZGlobalWorldGraphAsset` — граф `.umap` (рёбра travel, `BotCapacity`, population seeds, `AnchorRespawns`).
   - `ABTZLevelChanger` + `ABTZTravelSpawnZone` — перевод “путешествующих” на нужную карту.

3. **Зоны и якоря**
   - `ABTZContinuumZoneNode` — зоны и рёбра графа переходов внутри карты.
   - `ABTZContinuumAnchor` — “smart terrain”: дом/патруль/отдых/trade, плюс опционально `bEnableRespawn` и job hint/schedule.

4. **Offline-модули**
   - `BTZContinuumOfflineStep` — движение/цели без NavMesh;
   - `BTZContinuumOfflineCombat` — абстрактные стычки;
   - `BTZContinuumOfflineTrade` — торговля у `VendorActor` (abstract grants → применяются при wake).

5. **Событийность: респавн и контроль якорей**
   - `AnchorRespawns` создаёт offline records сквадов на якорях.
   - `InitialControlling*` / `PermanentControlling*` задают стартовую и постоянную “базу” контроля; дальше контроль перезаписывается по правилам живых агентов, **если** он не locked.

### Как это работает (high-level тик)

Local Continuum на каждой карте держит цикл (в общих чертах):
1) обновление goal/value якорей по игровым минутам;  
2) тик `InterMapTravelRemainingSec` и materialize pending arrivals;  
3) presence switch (online/offline) по радиусу и бюджетам online;  
4) offline step / zone travel и offline модули (combat/trade/economy);  
5) online-side enrichment: job/anchor motivation, job assignment и rebind;  
6) периодическая оценка anchor respawn.

Между картами Global дожимает off-map state и инициирует migration только когда local отсутствует (чтобы не ускорять таймеры двойным тиком).

### Что в итоге получает игрок

- NPC рядом с игроком выглядят живыми (полноценный AI).
- Вдали NPC продолжают “жить по правилам мира”: работа, конфликты, торги, миграции и респавн.
- При возвращении игрока мир не обнуляется: record’ы восстановлены в виде pawn’ов.
- Если включены Job Points, offline-работники удерживаются на рабочей точке (wake выглядит консистентно, без “кружков вокруг anchor center”).

## Двухслойная архитектура

| Слой | Класс | Scope | Что делает |
|------|-------|-------|------------|
| **Local** | `UBTZContinuumSubsystem` | `UWorld` | Владеет records, пока мир загружен; online/offline, zone graph, combat/trade, wake/spawn, transfer, inter-map timers / off-map migration |
| **Global** | `UBTZGlobalContinuumSubsystem` | `UGameInstance` | Канонический runtime snapshot; off-map tick **только без** local Continuum; bootstrap population; travel cost / destination resolve |

### Владение и анти-двойной тик

Пока `World` имеет `UBTZContinuumSubsystem`, Global в `Tick` **не симулирует агентов** (только `RuntimeSimulationSeconds++` и early-return). Иначе Capture с local затирал бы прогресс Global, а timers ускорялись бы дважды.

| Состояние | Кто тикает `InterMapTravelRemainingSec` | Кто стартует off-map migration |
|-----------|----------------------------------------|--------------------------------|
| Есть local Continuum (обычный gameplay) | **Local** (`Tick`, все records) | **Local** (`EvaluateOffMapInterMapTravel`) |
| Нет local (между картами / unload) | **Global** | **Global** (тот же граф / goal affinity) |

### Разделение ответственности

**Local Continuum** (в `Agents` — все records; materialize/presence/offline step — только `CanRecordMaterializeOnCurrentMap`):
- presence switch online/offline по радиусу игрока (сквад целиком; OR по игрокам в co-op)
- offline step, zone travel, anchor motivation, combat, trade, economy — **только on-map** offline
- каждый кадр: тик `InterMapTravelRemainingSec` у всех records → смена `CurrentMapId` по прибытии
- `AuthorityMaterializePendingTravelArrivals` — wake прибывших **сразу**, без ожидания `OnlineRadius`
- `AuthorityTransferAgentToMap` / `AuthorityTransferSquadToMap` при входе в `LevelChanger`
- `EvaluateOffMapInterMapTravel` — шанс `OffMapInterMapMigrationChance` у off-map solo / squad leader
- dirty-sync в global: `MarkRuntimeSnapshotDirty()` → `SyncGlobalRuntimeSnapshotIfNeeded()` → `CaptureFromWorldContinuum`

**Global Continuum** (когда local **нет**):
- принудительно держит off-map агентов в `Offline` presence
- тикает `InterMapTravelRemainingSec` для off-map; обновляет `CurrentMapId` по прибытии
- базовое off-map движение к `OfflineMoveGoal`
- завершает off-map zone travel (`OfflineZoneTravelRemainingSec`)
- инициирует inter-map migration по `UBTZGlobalWorldGraphAsset` (affinity scores + предпочтение карты игрока)

**Global всегда** (и при живом local): `ResolveInterMapTravelCost`, `TryResolvePreferredInterMapDestination`, `AuthorityBootstrapPopulationFromGraph`, `AuthorityExportToSaveGame`.

### Snapshot lifecycle

```
Initialize(local)  → RestoreToWorldContinuum(global)
Deinitialize(local) → CaptureFromWorldContinuum(global)
                     (+ optional AuthoritySaveContinuum, если bAutoSaveContinuumOnWorldTearDown)

Любое изменение record → dirty → push в global
SaveCampaign → приоритетно AuthorityExportToSaveGame из global
NewGame / ReturnToMainMenu → ClearRuntimeSnapshot()
NewGame (пусто) → AuthorityBootstrapPopulationFromGraph (seeds из World Graph)
```

`Continue` загружает continuum с диска **один раз** (`bPendingCampaignRestore` в `UBTZGameInstance`); последующие map travel внутри сессии не перезаписывают runtime snapshot с диска.

### Порядок Tick local Continuum

1. Refresh `GoalValue` якорей по игровым минутам (`UBTZTimeSubsystem`)
2. Тик `InterMapTravelRemainingSec` → прибытие / смена `CurrentMapId` / apply spawn location
3. `AuthorityMaterializePendingTravelArrivals`
4. Presence switch + corpse spawn (`SwitchEvaluationIntervalSec`)
5. `EvaluateOffMapInterMapTravel` + `EvaluateOfflineSimulation` (`OfflineStepIntervalSec`)
6. Online zone goals (`bEnableZoneGraph`)
7. Anchor motivation / dynamic rebind / job assignment
8. Anchor respawn (`bEnableAnchorRespawn`, `AnchorRespawnEvaluationIntervalSec`)
9. Debug draw (`bDrawContinuumDebug`)

---

## Основные сущности

### Continuum (локация / зоны)

| Сущность | Класс | Роль |
|----------|-------|------|
| **Local subsystem** | `UBTZContinuumSubsystem` | Регистрация, тик, online/offline, save/load **на активной карте** |
| **Global subsystem** | `UBTZGlobalContinuumSubsystem` | Канонический snapshot и off-map симуляция между картами |
| **Zone** | `ABTZContinuumZoneNode` | Круглая зона уровня + рёбра графа переходов |
| **Anchor** | `ABTZContinuumAnchor` | «Умный ландшафт»: дом, патруль, отдых, торговля |
| **Portal** | `ABTZContinuumZonePortal` | Точка точного входа/выхода между зонами |
| **Record** | `FBTZContinuumAgentRecord` | Каноничное состояние бота (online pawn — лишь представление) |
| **Settings** | `UBTZContinuumSettings` | Радиусы, лимиты, шансы миграции, debug |
| **World graph** | `UBTZGlobalWorldGraphAsset` | Граф карт: рёбра, affinity scores, population seeds |
| **Offline modules** | `OfflineStep` / `OfflineCombat` / `OfflineTrade` / `OfflineEconomy` | Шаговая симуляция без NavMesh/AI |
| **Zone Graph V2** | `FBTZContinuumZoneGraphV2` | Взвешенные рёбра (threat/anomaly/dynamic), порталы, выбор цели |

### Inter-map travel (между `.umap`)

| Сущность | Класс | Роль |
|----------|-------|------|
| **Map descriptor** | `ABTZMapDescriptor` | Стабильный `MapId` + выбор `.umap` (`MapAsset`) |
| **Level changer** | `ABTZLevelChanger` | Trigger: переход игрока / бота / сквада на другую карту |
| **Travel spawn zone** | `ABTZTravelSpawnZone` | Точка прибытия после travel (`TravelSpawnZoneId`) |
| **Travel context** | `FBTZPendingTravelSpawnContext` | В `UBTZGameInstance`: spawn zone для всех traveling players |
| **Arrival** | `UBTZTravelArrivalSubsystem` | Применение player spawn context после travel |

`CanRecordMaterializeOnCurrentMap` = `CurrentMapId == активная карта` **и** `InterMapTravelRemainingSec <= 0`.

---

## Поток жизни агента

### На одной карте

1. Бот спавнится как `ABTZBotCharacter` (спавнер / сквад / bootstrap population).
2. Local Continuum регистрирует его и создаёт `AgentRecord` с `CurrentMapId` активной карты.
3. Бот привязывается к лучшему Anchor или к заданному `ContinuumHomeAnchor`.
4. Рядом с игроком бот остаётся **online** (сквад online/offline **целиком**).
5. Далеко от игрока бот уходит в **offline-record** (по умолчанию pawn despawn; иначе suspend).
6. Record продолжает миграцию, trade, combat и quest progress.
7. При возвращении игрока бот wake/spawn обратно в мир; pending trade grants применяются при spawn.

### Между картами

1. **Игрок** входит в `ABTZLevelChanger` → при готовности всех игроков (если `bRequireAllPlayersInside`) → countdown → опц. `TravelTimeAdvanceMinutes` → `UBTZGameInstance::AuthorityTravelToMapViaSpawnZone()` → seamless/server travel → spawn в `ABTZTravelSpawnZone`.
2. **Бот solo** входит в `LevelChanger` → `AuthorityTransferAgentToMap()`: snapshot, despawn, выставляются `InterMapTravel*` + `PendingTravelSpawnZoneId`; `CurrentMapId` меняется **после** обнуления таймера.
3. **Сквад** → `AuthorityTransferSquadToMap()`: все живые члены уходят вместе.
4. Пока `InterMapTravelRemainingSec > 0`, агент **не материализуется** (`CanRecordMaterializeOnCurrentMap == false`).
5. Timer тикает в **local Continuum** (пока мир загружен). Global **не** дублирует тик. Между картами (без local) тикает Global.
6. После прибытия на активную карту: `AuthorityMaterializePendingTravelArrivals` → spawn в `TravelSpawnZone` **без** ожидания `OnlineRadius`; затем zone/anchor rebind.

---

## Настройка inter-map слоя

### 1. Map Descriptor (`ABTZMapDescriptor`)

На **каждую** playable-карту поставить один актор:

| Поле | Назначение |
|------|------------|
| `MapId` | Стабильный id карты (`Gym`, `Demo`, `Forest`…) — используется в records, графе, travel |
| `MapAsset` | Эта `.umap` — **выбор из Content Browser** |

Runtime: `BTZMapDescriptorUtils::ResolveActiveMapId(World)` — источник правды для `CurrentMapId`.  
Не полагайся на `UWorld::GetMapName()` в Continuum-логике.

### 2. Global World Graph (`UBTZGlobalWorldGraphAsset`)

Data Asset с узлами, рёбрами, AI-affinity и стартовой популяцией:

```
Node: MapId = Forest, Map = L_Forest (asset picker)
  BotCapacity = 6                 // макс. сквадов (0 = без лимита)
  ExplorationScore / TradeScore / WealthScore / SafetyScore / ConflictScore  (0..1)
  Edge: TargetMapId = Gym, TravelCostSec = 45
  Edge: TargetMapId = Village, TravelCostSec = 90
  Population: SquadSeed → SpawnAnchorId + Members[]
```

Ссылка на asset задаётся в `UBTZGameInstance::GlobalWorldGraph` (выбор Data Asset в Class Defaults).  
`ResolveInterMapTravelCost(From, To)` читает `TravelCostSec` из графа; fallback — **30 сек**.

**BotCapacity** — лимит сквадов на локации (люди / животные / монстры; solo = 1 слот):
- считаются живые агенты **на карте** + **inbound** (`InterMapTravelDestinationMapId` + timer > 0);
- `occupying < BotCapacity` → обычные сквады могут выбрать карту целью миграции / transfer / **респавн**;
- `occupying >= BotCapacity` → обычные **не** выбирают карту; **story-critical** (`bStoryCritical`) игнорируют лимит;
- для **респавна** в occupying считаются только **несюжетные** сквады (`CountOccupyingNonStorySquads`);
- `BotCapacity = 0` → без лимита (обратная совместимость);
- bootstrap `Population` тоже обрезается по `BotCapacity`.

API: `GetMapBotCapacity`, `ResolveOccupyingSquadCount`, `CanMapAcceptIncomingSquad`, `CanMapAcceptIncomingNonStorySquad` на `UBTZGlobalContinuumSubsystem`.

Граф используется:
- при `LevelChanger` / `AuthorityTransferAgentToMap` — стоимость перехода + capacity gate
- при off-map migration (`TryResolvePreferredInterMapDestination`):
  1. прямой сосед = активная карта игрока (если есть и есть слот);
  2. иначе лучший neighbor по affinity под long-term goal (с свободным слотом);
  3. иначе любой neighbor со свободным слотом
- при NewGame: `AuthorityBootstrapPopulationFromGraph` создаёт offline records из `Population` seeds (у `SpawnAnchorId`; не больше `BotCapacity`)

### 3. Travel Spawn Zone (`ABTZTravelSpawnZone`)

| Поле | Назначение |
|------|------------|
| `TravelSpawnZoneId` | Уникальный id точки прибытия на этой карте |
| `SpawnRadiusCm` | Радиус случайного смещения spawn (default **120**) |
| `FacingArrow` | Направление spawn |

Визуализация editor-only; в игре скрыта.

### 4. Level Changer (`ABTZLevelChanger`)

| Поле | Назначение |
|------|------------|
| `TargetMap` | Целевая `.umap` — **выбор из Content Browser** (`TSoftObjectPtr<UWorld>`) |
| `TargetMapId` | Continuum MapId для bot transfer; при выборе `TargetMap` заполняется автоматически (граф → short name). Задай вручную, только если MapId ≠ short name ассета |
| `TargetTravelSpawnZoneId` | Id `TravelSpawnZone` на целевой карте |
| `PlayerTravelCountdownSec` | Реальный countdown UI перед travel (`<=0` → graph `TravelCostSec`) |
| `TravelTimeAdvanceMinutes` | Сдвиг **внутриигрового** времени в минутах при commit travel (0 = без прыжка) |
| `bRequireAllPlayersInside` | В мультиплеере: travel только когда **все** игроки внутри trigger |

Поведение:
- **Игроки**: overlap trigger → countdown → `AdvanceByGameMinutes(TravelTimeAdvanceMinutes)` → `AuthorityTravelToMapViaSpawnZone`; часы переживают смену `.umap` через GameInstance.
- **Боты**: solo → `AuthorityTransferAgentToMap`; сквад → `AuthorityTransferSquadToMap`.
- Повторный overlap не запускает transfer, если агент уже в пути на ту же карту.
- Multiplayer: проверяется физический overlap pawn-а (`IsPlayerControllerInsideTrigger`), не только membership в set.

---

## Cross-map поля в Agent Record

Дополнительные поля `FBTZContinuumAgentRecord` / `FBTZContinuumAgentSaveData`:

| Поле | Назначение |
|------|------------|
| `CurrentMapId` | На какой карте сейчас «находится» агент |
| `PendingTravelSpawnZoneId` | Точка прибытия: **`>0`** = конкретный `TravelSpawnZoneId`; **`-1`** = любая/default зона на карте; **`0`** = уже применено / нет pending |
| `InterMapTravelRemainingSec` | Оставшееся время в пути между картами |
| `InterMapTravelTotalSec` | Полная длительность текущего перехода |
| `InterMapTravelOriginMapId` | Откуда ушёл |
| `InterMapTravelDestinationMapId` | Куда едет |

При inter-map travel сбрасываются локальные zone/anchor состояния (`CurrentZoneId`, `TargetZoneId`, `AnchorId`, offline zone travel / move goal).  
`PendingTravelSpawnZoneId` сбрасывается в `0` после успешного spawn pawn из record.

---

## Presence switch (online / offline)

| Правило | Детали |
|---------|--------|
| Радиус | Online при `Dist <= OnlineRadiusCm`; Offline при `Dist > OnlineRadius + Hysteresis` |
| Сквад | Группа online/offline **целиком** (по ближайшему к игроку члену) |
| Co-op | `bUnionOnlinePresenceAcrossPlayers`: online, если рядом **хотя бы один** игрок |
| Бюджет | `MaxOnlineAgents` + опц. `MaxOnlineAgentsPerPlayer`; ближайшие к focus выигрывают слот |
| Лимит переходов | `MaxPresenceTransitionsPerSwitch` за один проход (сглаживание спайка) |
| Despawn | `bDespawnPawnWhenOffline=true` (default) — уничтожить pawn; `false` — suspend (скрытый pawn) |
| Arrival override | Агенты с `PendingTravelSpawnZoneId != 0` считаются «рядом» для бюджета и materialize сразу |

Трупы: `bSpawnDeadAgentCorpses` — spawn corpse pawn, когда игрок рядом с Dead-record (`MaxVisibleDeadCorpses`).

---

## Чеклист новой локации

### Continuum (зоны на карте)

1. Расставить `ABTZContinuumZoneNode` с **ручными** `ZoneId`.
2. Для каждой зоны поставить хотя бы один `ABTZContinuumAnchor`.
3. Указать `DefaultAnchorId` у зоны.
4. Связать зоны рёбрами `OutgoingEdges`.
5. Для дверей/тоннелей поставить Portal и portal-edge.
6. Спавнеры сквадов направить в `ContinuumHomeAnchor`.
7. Проверить radii, faction filters и patrol points.
8. Для bot/player quests `ReachLocation` использовать `ParamA = ZoneId`.
8b. При необходимости респавна: `bEnableRespawn` + `RespawnSquads` (DA сквадов) на якоре; для непосещенных карт — дублировать в World Graph `AnchorRespawns`.

### Inter-map (если карта в глобальном графе)

9. Поставить `ABTZMapDescriptor` с уникальным `MapId`.
10. Добавить узел в `UBTZGlobalWorldGraphAsset` + рёбра к соседним картам; задать `BotCapacity`, при желании — affinity scores, `Population` seeds и `AnchorRespawns`.
11. Расставить `ABTZTravelSpawnZone` с уникальными id на этой и соседних картах.
12. Поставить `ABTZLevelChanger` на выходах; выбрать `TargetMap` из списка карт, проверить автозаполненный `TargetMapId` + `TargetTravelSpawnZoneId`.
13. Убедиться, что `GlobalWorldGraph` задан в GameInstance (выбор Data Asset в Class Defaults).
14. Для bootstrap population: `SpawnAnchorId` в seed должен существовать на целевой карте как `ABTZContinuumAnchor`.

---

## Практические правила

- Не полагайся на авто-ID для production — вручную задавай `ZoneId`, `AnchorId`, `PortalId`, `MapId`, `TravelSpawnZoneId`.
- `MapId` в `ABTZMapDescriptor` должен совпадать с `MapId` в `UBTZGlobalWorldGraphAsset` и автозаполненным / заданным `TargetMapId` у `LevelChanger`.
- Задавай `BotCapacity` на каждом узле графа; иначе `0` = без лимита. Учитывай, что inbound travel тоже занимает слот.
- Anchor должен физически лежать **внутри** своей зоны (`ZoneId` + позиция).
- Если нужен стабильный offline trade — держи Anchor рядом с `VendorActor`.
- На больших outdoor-картах увеличивай `OnlineRadiusCm`, иначе будут частые wake/suspend. Сейчас в `DefaultGame.ini` часто стоит debug **1500** — для playtest outdoor верни к ~15000.
- Если зоны якорей сильно перекрываются, dynamic rebind может перекидывать ботов между ними.
- Принадлежность к зоне — **2D** (`ContainsLocation2D`): высота не учитывается.
- Off-map агенты **лежат в local `Agents`**, но **не** проходят presence / offline step / wake (`CanRecordMaterializeOnCurrentMap`). Inter-map timer и `EvaluateOffMapInterMapTravel` для них идут в local, пока мир загружен.
- Бот материализуется на карте только если `CurrentMapId` совпадает **и** `InterMapTravelRemainingSec == 0`.
- Не полагайся на «таймер только в Global» — при живом local тикает local; Global early-return защищает от double-speed.
- При `Continue` continuum с диска грузится один раз; runtime snapshot между map travel не сбрасывается.
- `SaveCampaign` пишет continuum из global subsystem; world state — per-map cache (`WorldStates[]`).

---

## Zone Node (`ABTZContinuumZoneNode`)

| Поле | Назначение |
|------|------------|
| `ZoneId` | Уникальный id зоны (квесты, рёбра, порталы) |
| `QuestGrantsOnEnter` | Квесты при входе игрока + условия (см. ниже) |
| `DisplayName` | Человекочитаемое имя |
| `ZoneRadiusCm` | Радиус действия (default **8000** = 80 м) |
| `OutgoingEdges` | Переходы в другие зоны (стоимость, портал) |
| `DefaultAnchorId` | Якорь по умолчанию в этой зоне |
| `ZoneThreatLevel` | 0–1, влияет на offline-миграцию |
| `AnomalyLevel` | 0–1, повышает стоимость прохода |
| `ControllingFaction` | Контролирующая фракция |
| `bShowEditorVisualization` | Диск + wireframe радиуса в редакторе |

В редакторе радиус рисуется заливкой диска и wireframe-сферой; в игре скрыт.

---

## Anchor (`ABTZContinuumAnchor`)

| Поле | Назначение |
|------|------------|
| `AnchorId` | Уникальный id якоря |
| `ZoneId` | Зона Zone Graph (0 = определить по позиции) |
| `InfluenceRadiusCm` | Радиус привязки / влияния job |
| `PatrolRadiusCm` / `PatrolPoints` | Патруль |
| `JobHint` | Patrol / Rest / Trade / … |
| `bUseDailySchedule` + `DailySchedule` | Job по часу суток |
| `FactionFilter` | Применяется только если `bExclusiveFaction` (Neutral = любая) |
| `bExclusiveFaction` | false = разные фракции на одном якоре (бои); true = только FactionFilter |
| `AvailableForAnimals` / `AvailableForHumans` / `AvailableForMonsters` | Кто по виду может занимать якорь (default true) |
| `MaxOccupants` | 0 = без лимита; общий пул на все фракции/виды |
| `VendorActor` | NPC-торговец для bot trade |
| `*GoalValueRange` (Money/RevealZone/…) | Min..Max ценности якоря под long-term goal |
| `GoalValueRefreshIntervalGameMinutes` | Период реролла current values (игровые минуты; 0 = только при старте) |
| `*GoalValue` (runtime) | Текущая ценность после reroll |
| `bEnableRespawn` / `RespawnSquads` | Респавн сквадов (см. выше) |
| `ControllingFaction` (runtime) | Кто контролирует якорь для респавна |

Выбор якоря: `Score = GoalValue + DistanceBias / (1 + DistCm)` (`AnchorGoalValueDistanceBias` в Continuum settings). При `Goal=None` — только дистанция.

### Job Points (гибрид с JobHint)

Если у `AnchorId` зарегистрирован ≥1 валидный `ABTZContinuumJobPoint`, назначение работы идёт **только** через Job Points (`AssignedJobId` в record). Иначе — `JobHint` + `TryEnrichJobFromAnchor` + patrol на якоре.

- Setup: [`Docs/Jobs_Setup_Guide.md`](Jobs_Setup_Guide.md)
- Классы: `AI/Continuum/Jobs/` (`JobPoint`, `PathNode`, `LookArrow`, assignment helpers)
- Claim сохраняется при offline/wake; release при death / zone / inter-map / distant anchor travel
- **Offline с AssignedJobId:** агент идёт и стоит на Job Point / path node (не патруль якоря); при wake spawn без formation-jitter на точке работы
- **Offline без job:** прежнее поведение (JobHint / патруль / центр якоря)
- Online: JobComponent enrich → движение Search/Patrol → montage на точке; combat/assist interrupt → resume
- Миграция сквада (`PendingAnchorTravelId` / zone / inter-map) по-прежнему сбрасывает job; расписание Job Point снимает assign через `CanAgentKeepJob`

### Дальняя миграция к якорю (distant anchor travel)

Помимо local rebind (бот уже внутри `InfluenceRadius`), Continuum умеет **целенаправленно вести** лидера/solo к более привлекательному якорю на карте:

1. Тик motivation → `TryStartDistantAnchorMigration` (шанс `DistantAnchorMigrationChance`).
2. Ищется лучший accepting-якорь **по всей карте** (`FindNearestAcceptingAnchor` + GoalValue).
3. Если score лучше текущего на ≥ `DistantAnchorMinScoreImprovement` и якорь **вне** текущего InfluenceRadius → `PendingAnchorTravelId` + движение к центру.
4. Сквад: `AuthorityBeginSquadAnchorTravel` — все члены получают тот же pending id.
5. Online: лидер идёт NavMesh (`GetAnchorMigrationDestinationForBot` через migration move); followers — follow.
6. Offline: step к `OfflineMoveGoal`; по прибытии (`ContainsLocation2D` или arrival radius) → assign anchor + SuggestedLongTermGoal + новый job/patrol.
7. Пока `PendingAnchorTravelId > 0`, local rebind и offline trade на старом лагере не мешают переходу.
8. Zone travel и inter-map имеют приоритет и сбрасывают pending.

Настройки: `bEnableDistantAnchorMigration`, `DistantAnchorMigrationChance`, `DistantAnchorMinScoreImprovement`.

Час суток для расписания берётся из мировой системы времени (`UBTZTimeLibrary` / GameState), не из «сырого» `World->GetTimeSeconds`.

### Respawn (респавн сквадов)

Раздел **Continuum|Respawn** на `ABTZContinuumAnchor` (вид/фракция не важны — одна система для всех):

| Поле | Назначение |
|------|------------|
| `bEnableRespawn` | Галочка; **по умолчанию false** |
| `RespawnSquads[]` | Варианты спавна |
| `RespawnSquads[].SpawnProbability` | Вес выбора среди готовых записей |
| `RespawnSquads[].MinGameMinutesBeforeSpawn` | Игровые минуты до первого / следующего спавна этой записи |
| `RespawnSquads[].SpawnConditions` | Массив `FBTZNarrativeCondition` (все должны пройти) |
| `RespawnSquads[].SquadDefinition` | Data Asset `UBTZContinuumRespawnSquadDefinition` (выпадающий список) |
| `InitialControllingFaction` | Стартовый хозяин: **None** / **Random** / конкретная фракция (можно перехватить) |
| `InitialControllingSpecies` | Стартовый вид: **None** / **Random** / конкретный вид |
| `PermanentControllingFaction` | **Постоянная база:** фракция-хозяин навсегда (**None** = не задано) |
| `PermanentControllingSpecies` | **Постоянная база:** вид-хозяин навсегда; достаточно задать одно из Permanent* |
| `ControllingFaction` / `ControllingSpecies` | Runtime: кто контролирует якорь сейчас |
| `bRespawnContested` | Runtime: на якоре враждебные фракции → респавн блокируется (не для Permanent) |

**Постоянные базы (`PermanentControlling*`):** если хотя бы одно поле не **None**, якорь — база фракции/вида с начала игры. Контроль фиксируется (`bControlLocked`), **не** меняется живыми агентами и **не** становится contested. Приоритет над `Initial*`. Совместимость Random/конфликтов — как у стартового контроля. Для непосещенных карт дублируйте Permanent* в World Graph.

**Стартовый контроль (`Initial*`):** задаётся в редакторе. Применяется **один раз** при создании respawn-runtime, если Permanent не задан. `None`+`None` — респавн ждёт появления ботов. `Random` — детерминированный ролл от `MapId`+`AnchorId`; фракция и вид всегда совместимы. Дальше — runtime-правила ниже (Initial больше не перечитывается).

**Контроль якоря (runtime, если не Permanent):** среди живых ботов на якоре, если все присутствующие фракции **не враждебны** друг другу, контролирующей считается фракция с большим числом ботов; параллельно считается доминирующий вид. Если есть хотя бы одна пара Hostile — `bRespawnContested`, респавн не идёт. Пустой якорь **сохраняет** последний контроль (лагерь может пополняться).

**Кто может заспавниться:** только `SquadDefinition`, у которого `FactionId == ControllingFaction` **или** `ResolveSpecies() == ControllingSpecies`.

**Общие гейты:**
1. Non-story occupying squads на `MapId` < `BotCapacity` узла World Graph (`0` = без лимита). Story-critical в счётчик не входят.
2. `MaxOccupants` якоря (если > 0).
3. Спавн создаёт **offline records** Continuum (online/offline materialize — через presence switch). Работает на активной карте, off-map и непосещенных (конфиг с якоря + зеркало `AnchorRespawns` на узле World Graph).

**Authoring сквада:** создать Data Asset `UBTZContinuumRespawnSquadDefinition` (Faction / Species / Rank / Goal — с вариантом **Random**, Species ещё **From Bot Class**).

При `Faction/Species = Random` на респавне подставляется **контролирующая** фракция/вид якоря (чтобы не нарушить гейт контроля). Rank/Goal Random — чистый ролл из пула.

**Off-map / unvisited:** на узле `UBTZGlobalWorldGraphAsset` → `AnchorRespawns` (тот же состав + `InitialControlling*` / `PermanentControlling*` + `FallbackWorldLocation`). После первого визита якорь перезаписывает entries/локацию runtime; Permanent продолжает фиксировать контроль. NewGame сидирует runtime из World Graph.

**Settings:** Project Settings → BTZ Continuum → `bEnableAnchorRespawn`, `AnchorRespawnEvaluationIntervalSec`, `MaxRespawnSquadsPerEvaluation`.

**Сейв:** кулдауны, контроль и `bControlLocked` в `UBTZContinuumSaveGame::AnchorRespawns`.

---

## Ключевые настройки (`UBTZContinuumSettings`)

| Параметр | Смысл |
|----------|--------|
| `OnlineRadiusCm` | Радиус полного AI рядом с игроком (default в коде **15000**; в `DefaultGame.ini` для отладки часто **1500**) |
| `OnlineHysteresisCm` | Чтобы бот не дёргался online/offline на границе (default **3000**) |
| `MaxOnlineAgents` | Глобальный лимит online (default **32**) |
| `MaxOnlineAgentsPerPlayer` | Бюджет на игрока (default **16**; `bUsePerPlayerOnlineBudget`) |
| `MaxPresenceTransitionsPerSwitch` | Макс. wake/suspend за один проход (default **12**) |
| `bDespawnPawnWhenOffline` | Уничтожать pawn offline (иначе suspend) |
| `OfflineStepIntervalSec` | Частота шага offline-симуляции |
| `OfflineWalkSpeedCmPerSec` | Скорость offline-записи (default **280**) |
| `OfflineZoneMigrationChance` | Шанс начать offline-переход в другую зону (default **0.15**) |
| `OffMapInterMapMigrationChance` | Шанс off-map лидера начать переход на другую карту (default **0.35**) |
| `bEnableOfflineCombat` / `OfflineCombatChancePerStep` | Абстрактные стычки offline |
| `bEnableBotTrade` / `bEnableBotQuests` | Offline trade + offer quest после сделки |
| `bEnableAnchorMotivation` / `bEnableDynamicAnchorRebind` | Job/goal с якоря и local rebind |
| `bEnableDistantAnchorMigration` / chance / min score | Дальний переход к лучшему якорю по GoalValue |
| `bEnableZoneGraph` / threat weights | Zone Graph V2: threat / anomaly / dynamic cost |
| `bDrawContinuumDebug` | Визуализация радиусов/агентов |

---

## Offline-модули (on-map)

| Модуль | Файл | Роль |
|--------|------|------|
| Step | `BTZContinuumOfflineStep.*` | Движение к цели, патруль якоря, zone travel без NavMesh |
| Combat | `BTZContinuumOfflineCombat.*` | Стычки по зоне/фракции → HP + loot strip; story-critical не участвуют |
| Trade | `BTZContinuumOfflineTrade.*` | Торговля у `VendorActor` → abstract currency/ammo/food → pending grants при wake |
| Economy | `BTZContinuumOfflineEconomy.*` | Лут после боя, `bCorpseFullyLooted` / `bZoneCombatLooted` |
| Zone Graph V2 | `BTZContinuumZoneGraphV2.*` | Взвешенный путь, порталы, `TryPickMigrationTarget` |

---

## Пример: 3 зоны на новой карте

| ZoneId | Name | Radius (cm) | DefaultAnchorId | Threat | Anomaly |
|--------|------|-------------|-----------------|--------|---------|
| 1 | Village | 6000 | 101 | 0.15 | 0.0 |
| 2 | Forest | 9000 | 201 | 0.45 | 0.20 |
| 3 | Checkpoint | 5000 | 301 | 0.35 | 0.0 |

### Якоря

| AnchorId | ZoneId | Name | JobHint | FactionFilter |
|----------|--------|------|---------|---------------|
| 101 | 1 | Village Camp | Trade | Civilians |
| 201 | 2 | Forest Patrol | Patrol | Bandits |
| 301 | 3 | Checkpoint | Rest / Patrol | Military |

Рёбра: Village ↔ Forest ↔ Checkpoint (и обратно), с разумным `TravelCostSec`.

---

## Квесты и зоны

### Выдача квеста при входе (`QuestGrantsOnEnter`)

На **ABTZContinuumZoneNode** в Details → **Continuum|Zone|Narrative**:

```
QuestGrantsOnEnter[]:
  QuestId = DA_Demo_Quest_Test
  GrantConditions[]     // пусто = всегда, если квест Inactive
  OnGrantEffects[]    // опционально: SetFact, GiveReward, …
  bEnabled = true
```

- Игрок **вошёл** в зону (сменился `ZoneId`) → narrative проверяет каждую запись.
- `StartQuest` только если квест **Inactive** и условия пройдены.
- Повторный вход не дублирует выдачу (квест уже Active/Completed/Failed).
- Спавн внутри зоны считается входом (первый poll после загрузки).

### Reach Location (цель квеста)

Цель **Reach Location** для игрока/бота:

```
Type = ReachLocation
ParamA = "2"          // ZoneId леса
ObjectiveId = ReachedForest
RequiredCount = 1
```

Факт посещения зоны игроком (`Zone.Visited.{ZoneId}`) выставляется narrative-подсистемой, когда есть **активный** квест с `ReachLocation` на эту зону (не при простом проходе мимо).

---

## Что обязательно проверить в игре

### На одной карте

- Боты рядом с игроком online, далеко — offline.
- Offline-боты мигрируют между зонами по графу.
- При росте GoalValue удалённого якоря лидер/сквад с подходящим long-term goal уходит к нему (`PendingAnchorTravelId`) и перепривязывается по прибытии.
- Порталы приводят в правильную точку прибытия.
- Patrol / Trade / Rest соответствуют JobHint якоря **или** Job Points, если они расставлены у якоря (см. `Docs/Jobs_Setup_Guide.md`).
- Bot/player quests на ReachLocation используют правильный `ZoneId`.
- В редакторе у Zone Node виден диск радиуса (`bShowEditorVisualization`).

### Inter-map / hybrid travel

Полный smoke checklist: `Docs/Project_Overview.md` §6.1. Кратко:

1. **A → B → A (игрок):** spawn в `TravelSpawnZone`, world state (drops/containers) не откатывается.
2. **Bot / squad travel:** solo и сквад через `LevelChanger`; timer не ускоряется дважды (local владеет тиком, Global early-return); pawn только после `InterMapTravelRemainingSec == 0`; materialize без OnlineRadius.
3. **Continue + runtime:** несколько переходов → save → Continue; continuum + world state посещённых карт.
4. **Save во время travel:** bot с `InterMapTravelRemainingSec > 0` продолжает путь после load (не сброс / не ускорение).
5. **Multiplayer:** travel только когда все в trigger; выход одного блокирует; оба в целевой `TravelSpawnZone`.
6. **Off-map simulation:** бот на другой карте: inter-map timer / migration в local (если мир загружен) или в Global (между картами); не materialize, пока `CurrentMapId` чужой или таймер > 0.

---

## Связанные файлы

| Путь | Содержание |
|------|------------|
| `AI/Continuum/BTZContinuumSubsystem.*` | Local Continuum: ядро, presence, transfer, materialize |
| `AI/Continuum/BTZGlobalContinuumSubsystem.*` | Snapshot, off-map tick без local, bootstrap, travel resolve |
| `AI/Continuum/BTZGlobalWorldGraphAsset.*` | Граф карт + population seeds + affinity |
| `AI/Continuum/BTZContinuumZoneNode.*` | Зоны |
| `AI/Continuum/BTZContinuumAnchor.*` / `BTZContinuumAnchorMotivation.*` | Якоря и motivation |
| `AI/Continuum/Jobs/*` | Job Points (hybrid work slots) |
| `AI/Continuum/BTZContinuumZonePortal.*` | Порталы |
| `AI/Continuum/BTZContinuumZoneGraph*.*` | Zone Graph / V2 |
| `AI/Continuum/BTZContinuumOffline*.*` | Offline step / combat / trade / economy |
| `AI/Continuum/BTZContinuumAgentRecord.h` | Record + cross-map поля |
| `AI/Continuum/BTZContinuumSettings.*` | Project Settings |
| `AI/Continuum/BTZContinuumPersistence.*` / `BTZContinuumSaveGame.*` | Save/load |
| `Travel/BTZMapDescriptor.*` | MapId на карте |
| `Travel/BTZLevelChanger.*` | Trigger перехода |
| `Travel/BTZTravelSpawnZone.*` | Точка прибытия |
| `Travel/BTZTravelArrivalSubsystem.*` | Player arrival после travel |
| `Core/BTZGameInstance.*` | Travel context, global graph, campaign restore, NewGame bootstrap |
| `Save/BTZSaveSubsystem.*` | Multi-map world state + continuum export |
| `Config/DefaultGame.ini` | Оверрайды (debug radii и т.п.) |
