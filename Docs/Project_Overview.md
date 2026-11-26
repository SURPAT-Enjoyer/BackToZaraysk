# BackToZaraysk — полный обзор проекта

Архитектурная памятка всего проекта: модули, системы, flow, сеть, конфиг, Content и точки входа.

Связанные гайды по системам:

| Файл | Тема |
|------|------|
| `Docs/Концепт_Актуализация.md` | Концепт игры + статус реализации (дополнение к `Концепт.pdf`) |
| `Docs/Continuum_Setup_Guide.md` | Зоны, якоря, online/offline AI |
| `Docs/Characters_Setup_Guide.md` | Игрок, боты, сквады, фракции |
| `Docs/Dialogue_Setup_Guide.md` | Диалоги, coop-vote, compile |
| `Docs/Quest_Setup_Guide.md` | Квесты, журнал, bot-quests |
| `Docs/Квесты.md` | Концепты квестов, ветки, реестр |
| `Docs/Trade_Setup_Guide.md` | Магазины, валюта, bot trade |

---

## 1. Что это за проект

| | |
|--|--|
| **Проект** | BackToZaraysk (`BackToZaraysk.uproject`) |
| **Engine** | Unreal Engine **5.7** (C++20) |
| **Жанр** | Survival / tactical TPS: фракции, Continuum-мир NPC, квесты/диалоги, торговля, баллистика, сеточный инвентарь |
| **Стек** | C++ runtime + UMG (меню часто в коде) + Blueprint (GM, персонажи, контент) |
| **Сеть** | Listen server, `IpNetDriver`, порт **7777**, `MaxPlayers=4` |
| **Рендер** | DX12 / SM6; Lumen/VSM выключены в baseline; outdoor + TonemapOverride; Ray Tracing on |
| **Модули** | Runtime `BackToZaraysk`, Editor `BackToZarayskEditor` |

Зависимости модуля (кратко): Engine, UMG/Slate, AIModule, NavigationSystem, Water, IrisCore/NetCore, OnlineSubsystemUtils, PhysicsCore, ProceduralMeshComponent, Sockets.

---

## 2. Структура репозитория

```
BackToZaraysk/
├── BackToZaraysk.uproject
├── Config/                 DefaultEngine / DefaultGame / Input / Editor
├── Content/                UE assets (BackToZaraysk/, Fab/, Military/, …)
├── Docs/                   этот overview + setup-гайды
├── Plugins/                GaeaUnrealTools, TonemapOverride, Runtime/DLSS/*
├── Source/
│   ├── BackToZaraysk/          runtime
│   ├── BackToZarayskEditor/    dialogue / quest editors
│   ├── BackToZaraysk.Target.cs
│   └── BackToZarayskEditor.Target.cs
├── Binaries/, Build/, Intermediate/, Saved/, …
```

### `Source/BackToZaraysk/` — каталоги

| Папка | Назначение |
|-------|------------|
| `Actors/` | Containers, platforms / invokators |
| `AI/` | Bots, Continuum, Squad, Loadout, Behavior, Economy |
| `Audio/` | GI/world audio, footsteps, weapons, UI |
| `Ballistics/` | Drag, surface, debug flight |
| `Characters/` | Base/player hierarchy, GameState, Anim, PC |
| `Components/` | Equipment, Climb, Strafe, Movement |
| `Core/` | `UBTZGameInstance` |
| `Debug/` | Debug globals |
| `Editor/` | Details customizations (ammo/armor/weapon grids) |
| `Faction/` | Attitude matrix |
| `GameData/Items/` | Item C++ hierarchy |
| `Health/` | Body-part HP, knockdown |
| `Inventory/` | Grid inventory, pickups, loot search, UI |
| `Menu/` | Menu GM / PC / UI subsystem |
| `Narrative/` | Quests, dialogue, facts, journal net |
| `Rendering/` | Outdoor atmosphere, day/night |
| `Settings/` | Graphics / controls / audio |
| `Time/` | World clock |
| `Trade/` | Shop definition, subsystem, UI |
| `UI/` | HUD, prompts, menus |

Корень: `BackToZarayskGameModeBase`, `BackToZaraysk.{h,cpp,Build.cs}`.

### Plugins

- Корень: `GaeaUnrealTools`, `TonemapOverride`, `Runtime/DLSS/*` (DLSS, Streamline, NIS, …)
- В `.uproject` enabled: ModelingToolsEditorMode, PythonScriptPlugin, EditorScriptingUtilities, Water, TonemapOverride

---

## 3. Runtime — основные системы

### 3.1 Персонажи

```
ABTZBaseCharacter          ← Faction, Health, LifeState, corpse loot
  └── APlayerCharacter     ← Inventory, Equipment, Camera, Climb, Strafe
        └── ABTZBotCharacter ← AI + Continuum + Squad + Narrative + Trade
```

| Класс | Роль |
|-------|------|
| `ABTZPlayerController` | Input, inventory/shop/dialogue/loot RPC, pause |
| `ABTZAIController` | Perception, Idle/Follow/Search/Loot, combat |
| `ABTZGameState` | Vote snapshot, narrative snapshot, world clock |

Подробнее: `Docs/Characters_Setup_Guide.md`.

### 3.2 Continuum

`AI/Continuum/` — online pawn рядом с игроком, offline record вдали.  
`Travel/` — inter-map слой между отдельными `.umap`.

**Двухслойная модель:**
- `UBTZContinuumSubsystem` (World) — **владеет** всеми agent records, пока мир загружен (presence, offline step, inter-map timers, off-map migration start)
- `UBTZGlobalContinuumSubsystem` (GameInstance) — канонический snapshot; off-map tick **только когда local Continuum отсутствует** (анти-двойной тик); bootstrap population; travel cost/destination resolve

Ключевые классы (локация): `UBTZContinuumSubsystem`, `ABTZContinuumZoneNode`, `ABTZContinuumAnchor`, `ABTZContinuumZonePortal`, `UBTZContinuumSettings`, offline step/combat/trade/economy/persistence, Zone Graph V2.

Hybrid inter-map слой:
- `ABTZMapDescriptor` — стабильный `MapId` / map asset binding
- `ABTZLevelChanger` — trigger перехода между отдельными `.umap`
- `ABTZTravelSpawnZone` — точка прибытия после travel
- `UBTZGlobalWorldGraphAsset` — граф карт: рёбра, affinity scores, `BotCapacity`, population seeds
- `UBTZTravelArrivalSubsystem` — player spawn после travel

Текущее состояние hybrid travel:
- player travel через seamless/server travel привязан к `TravelSpawnZone`
- bots/squads уходят с `InterMapTravel*`; timer тикает в **local** при живом мире (Global early-return), в Global — между картами
- `BotCapacity` на узле графа ограничивает число сквадов (inbound+on-map); story-critical обходят лимит; anchor respawn уже работает для active/off-map/unvisited карт
- прибытие: `AuthorityMaterializePendingTravelArrivals` без ожидания `OnlineRadius`; `PendingTravelSpawnZoneId`: `>0` / `-1` / `0`
- runtime snapshot переживает map travel; `SaveCampaign` пишет continuum из global subsystem
- NewGame (пустой snapshot) → `AuthorityBootstrapPopulationFromGraph` из World Graph `Population`
- multi-map world state (drops/containers) кэшируется в `UBTZSaveSubsystem::RuntimeWorldStateByMap`
- `Continue` грузит continuum с диска один раз (`bPendingCampaignRestore`); последующие travel — только runtime snapshot

Подробный гайд и чеклисты: `Docs/Continuum_Setup_Guide.md`. Smoke checklist: §6.1 ниже.

### 3.3 AI / Squad / Loadout / Economy

| Область | Классы |
|---------|--------|
| Behavior | Archetype, Registry, Applicator |
| Mind/Jobs | Mind, Job, Motivation, Combat, Loot components |
| Squad | `ABTZBotSquad`, Spawner, Member, Template, MergeSubsystem |
| Loadout | Registry, Profile, Builder |
| Bot trade/quests | `UBTZBotTradeComponent`, Planner, `UBTZBotQuestSubsystem` |

### 3.4 Narrative (квесты + диалоги + факты)

```
Interact → Participant → DialogueAsset → Session
       → Effects → NarrativeSubsystem (quests/facts)
       → Journal → NarrativeNetState / GameState → HUD
```

Ключевые: `UBTZNarrativeSubsystem`, `UBTZQuestDefinition`, `UBTZDialogueAsset`, `UBTZDialogueSession`, `ABTZNarrativeNetState`, Participant / PlayerNarrative components.

Гайды: `Docs/Quest_Setup_Guide.md`, `Docs/Dialogue_Setup_Guide.md`.

### 3.5 Торговля

`UBTZShopDefinition` → `UBTZShopSubsystem` → `UBTZShopWidget`.  
Открытие: dialogue effect **OpenShop**.  
Валюта: `UBTZCurrencyLibrary` + Money items.

Гайд: `Docs/Trade_Setup_Guide.md`.

### 3.6 Инвентарь / экипировка / лут

| Класс | Роль |
|-------|------|
| `UInventoryComponent` | Server-auth grids |
| `UEquipmentComponent` | Визуал на меше |
| `UInventoryWidget` | UI + corpse loot |
| `APickupItem` + Iris subobjects | World pickups |
| `UBTZLootSearchSubsystem` | Прогрессивный лут трупа |
| `AContainerBase` + loot presets | Контейнеры |

Item tree: `GameData/Items/` — Weapon/Firearm, Ammo, Armor/Vest/Helmet, Backpack, Medical, Money, Mods, Throwable, Bladed…

### 3.7 Health / Ballistics / Faction

- Health: `UBTZHealthComponent`, knockdown/damage settings, `EBTZLifeState`
- Ballistics: drag models, atmosphere, surface ricochet, debug flight
- Faction: `EBTZFactionId` / Species / Attitude + `UBTZFactionSettings` / Library

### 3.8 Time & outdoor

| Класс | Роль |
|-------|------|
| `UBTZTimeSubsystem` | Канонические мировые часы |
| `ABTZOutdoorAtmosphere` | Актор атмосферы на уровне |
| `UBTZOutdoorDayNightSubsystem` | Day/night drive |
| `UBTZOutdoorVisualSettings` | Fog/sun/exposure presets |

### 3.9 Audio / Settings / UI

- `UBTZAudioSubsystem` (GI), `UBTZWorldAudioSubsystem`
- `UBTZSettingsSubsystem` — graphics / controls / audio
- `ABTZHUD`, `UInteractionPromptWidget`, C++ menus (`UI/Menu/`)

### 3.10 Subsystems (индекс)

| Subsystem | Scope |
|-----------|--------|
| Continuum, Narrative, Time, OutdoorDayNight, BotSquadMerge | Tickable World |
| Shop, LootSearch, ItemIconCapture, MenuUI, WorldAudio | World |
| Audio, Settings | GameInstance |

---

## 4. Editor module `BackToZarayskEditor`

Только Dialogue + Quest tooling.

**Dialogue:** graph Start/Line/Choice → Compiler → flat `UBTZDialogueAsset`; Asset Editor (Validation, Preview, Localization, Compile Diff); save gate до успешной валидации.

**Quest:** Quest Asset Editor (Validation, References); `BTZQuestValidator`; factory / asset definition.

Дополнительно в runtime-модуле (`Editor/`): details customization для ammo/armor/weapon/equipmod (только editor builds).

---

## 5. Game flow

```
L_MainMenu (ABTZMenuGameMode)
  SpectatorPawn + ABTZMenuPlayerController
  UBTZMenuUISubsystem → UBTZMainMenuWidget
       ├─ Новая игра → Test (Gym) / Demo
       ├─ Мультиплеер → Join (IP:Port)
       ├─ Настройки
       └─ Выход

Travel → Gym_Default / L_Demo → GM_PlayerGameMode
  ABackToZarayskGameModeBase: ABTZPlayerController, APlayerCharacter, ABTZHUD, ABTZGameState

Pause (в игре):
  Открыть для сети / скопировать адрес / меню / выход
```

| Класс | Роль |
|-------|------|
| `UBTZGameInstance` | Maps, listen host/join, NewGame wipe saves |
| `ABTZMenuGameMode` / `ABTZMenuPlayerController` | Меню → travel RPC |
| `ABackToZarayskGameModeBase` | Gameplay GM base, seamless travel |

### Карты

| Роль | Путь |
|------|------|
| Main menu | `/Game/BackToZaraysk/Maps/Menu/L_MainMenu` |
| Test / Gym | `/Game/BackToZaraysk/Maps/Gym/Gym_Default` |
| Demo | `/Game/BackToZaraysk/Maps/Demo/L_Demo` |
| Editor startup | `L_Demo` |
| Server default | `Gym_Default` |

**BP GameMode:** `/Game/BackToZaraysk/Core/GameModes/GM_PlayerGameMode`  
**Player BP:** `/Game/BackToZaraysk/Core/Characters/Player/BP_Player`

NewGame: `EBTZCampaignSessionType::NewGame` + wipe narrative/continuum save slots.

---

## 6. Сеть / мультиплеер (текущее состояние)

| Aspect | State |
|--------|--------|
| Модель | Listen server |
| Прогресс кампании | **Как Dying Light 2:** мир хоста = канон; локальный сейв гостя не трогается |
| Driver | `IpNetDriver` |
| Port / slots | 7777 / MaxPlayers 4 |
| Host (packaged) | Новая игра сразу с `?listen` — без reload при join |
| Host mid-game (editor / standalone) | Pause → reload карты как listen (**сброс уровня**) |
| Join | Main menu → Multiplayer → IP:Port (+ предупреждение про мир хоста) |
| Seamless | Menu + gameplay GM; `net.AllowPIESeamlessTravel=1` |
| Iris | Subobject list для ItemInstance на пикапах |
| Journal | `ABTZNarrativeNetState` (даже без BTZ GameState) |
| Dialogue coop | Vote на GameState; majority + host tie-break |
| Inventory / shop / loot | Server RPC на PlayerController |
| Continuum / quests / shops | Authority на сервере; save только у host/standalone |

Подробно: `Docs/Multiplayer_Coop_Progress.md`

---

## 6.1 Hybrid Travel Smoke Checklist

Минимальный сценарный прогон перед финальным завершением внедрения:

1. `A -> B -> A` для одного игрока:
   - переход с `LevelChanger`
   - spawn в нужной `TravelSpawnZone`
   - возврат на исходную карту
   - проверка, что runtime drops / pickups / containers не откатились

2. Bot / squad inter-map travel:
   - solo bot входит в `LevelChanger`
   - squad leader + followers переходят вместе
   - travel timer отрабатывает без двойного ускорения (local владеет тиком при загруженном мире; Global early-return)
   - бот материализуется только после `InterMapTravelRemainingSec == 0`, сразу в `TravelSpawnZone` (без OnlineRadius)

3. Continue + inter-map runtime:
   - сделать несколько переходов между картами
   - сохранить кампанию
   - загрузить `Continue`
   - проверить, что восстанавливаются не только текущая карта, но и world state уже посещенных карт

4. Save/load во время travel:
   - сохранить, пока bot record находится в `InterMapTravelRemainingSec > 0`
   - загрузить кампанию
   - убедиться, что travel продолжается, а не сбрасывается / не ускоряется

5. Multiplayer:
   - два игрока одновременно входят в `LevelChanger`
   - один игрок выходит до триггера
   - travel не должен срабатывать преждевременно
   - при успешном travel оба игрока попадают в целевую `TravelSpawnZone`

6. Guest / reward / host progress:
   - гость выходит из сессии после лута
   - host-прогресс не затирается
   - guest reward merge не удаляет host inventory

Если эти 6 сценариев проходят стабильно, внедрение hybrid travel/continuum можно считать feature-complete, а оставшаяся работа будет уже в основном tuning/polish.

---

## 7. Конфиг

### `DefaultEngine.ini`

- Maps / GameInstance / Menu GM / map prefixes → `GM_PlayerGameMode`
- DX12 SM6; без Lumen/VSM; RT on
- IpNetDriver, Port 7777, MaxPlayers 4, Iris subobject replication

### `DefaultGame.ini` (Project Settings)

| Секция | Что там |
|--------|---------|
| Continuum | Online radius (часто debug 1500), offline, migration, debug draw |
| Narrative | Talk distances, party radii, demo quest, save flags |
| Faction | Полные матрицы attitude / species |
| Time / Outdoor | Длина суток, фазы, atmosphere |
| Bot Loadout / Behavior | TestBot DA |
| Knockdown / Inventory UI / Shop UI / Audio | Тюнинг |
| Packaging | Cook Gym, MainMenu, Demo |

---

## 8. Content

```
Content/BackToZaraysk/
├── Core/
│   ├── Characters/     Player/, TestBot/, …
│   ├── Data/           Dialogs/, Quests/, Trade/, Items/, Loot/, Sound/, …
│   ├── GameModes/      GM_PlayerGameMode, …
│   ├── Input/          IMC + Actions
│   └── Items/          Ammo, Weapons, Equipment, Medicine, Money, Mods…
├── Maps/               Menu/, Gym/, Demo/
└── Materials/Debug/
```

| Asset | Путь (пример) |
|-------|----------------|
| Player | `/Game/BackToZaraysk/Core/Characters/Player/BP_Player` |
| Test bot | `/Game/BackToZaraysk/Core/Characters/TestBot/TestBot` |
| Demo quest | `…/Data/Quests/Demo/DA_Demo_Quest_Test` |
| Demo dialogue | `…/Data/Dialogs/Demo/…` |
| Trade test | `…/Data/Trade/DA_Trade_Test` |

Другие корни Content: Fab, Military, ThirdPerson, LevelPrototyping, UI kits и т.д.

---

## 9. Карта систем

```
Menu (listen / join)
        │ travel
        ▼
GameMode + PlayerCharacter + Continuum world
        │
        ├── Narrative (dialogue / quests / facts) ──► NetState / HUD
        ├── Inventory / Equipment / Health
        ├── ShopSubsystem (OpenShop)
        └── Continuum online pawns ↔ offline records
              (trade / combat / bot quests / migration)
```

---

## 10. С чего начать

### Дизайнерам

1. Карты: Gym (системы), Demo (сценарий), Menu — осторожно.
2. Continuum: Zone → Anchor → edges → Squad Spawner → Continuum guide.
3. NPC: TestBot + Participant → Dialogue + optional Shop → Characters / Dialogue / Trade guides.
4. Диалоги: graph → **Compile** → повесить на NPC.
5. Квесты: DA → objectives (ReachLocation = ZoneId) → **Quest Definition Assets** в settings → effects в диалоге.
6. Торговля: Shop DA + OpenShop; для ботов — Trade-якорь + VendorActor.
7. Тюнинг без кода: Project Settings → BTZ Continuum / Narrative / Faction / Time / Outdoor / Audio.

### Программистам

1. Системы по папкам §2; editor tooling в `BackToZarayskEditor/`.
2. Flow/net: `UBTZGameInstance`, Menu*, GameModeBase, PlayerController RPCs.
3. Authority hubs: Narrative, Continuum, Shop, Time subsystems.
4. Replication: NarrativeNetState, GameState, inventory net, Iris.
5. Config: `DefaultEngine.ini` + `DefaultGame.ini` — источник правды для defaults.

---

## Быстрый индекс гайдов

| Нужно… | Открыть |
|--------|---------|
| Понять весь проект | **этот файл** |
| Концепт игры и статус фич | `Концепт_Актуализация.md` |
| Расставить зоны/ботов на карте | `Continuum_Setup_Guide.md` + `Characters_Setup_Guide.md` |
| Сделать диалог / квест | `Dialogue_Setup_Guide.md` + `Quest_Setup_Guide.md` |
| Сделать магазин | `Trade_Setup_Guide.md` |
| Подключить кооп по IP | §5–6 здесь + pause «Открыть для сети» |
| Прогресс сюжета в коопе (DL2) | `Multiplayer_Coop_Progress.md` |
| Save / Load | `Save_Load_Guide.md` |
