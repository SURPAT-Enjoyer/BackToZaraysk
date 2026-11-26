# Персонажи: игроки и боты

Архитектурная памятка BackToZaraysk: иерархия персонажей, компоненты игрока, AI/сквады ботов, фракции, Continuum-регистрация и чеклист настройки.

Исходники: `Source/BackToZaraysk/Characters/`, `AI/`, `Faction/`, `Components/`, `Health/`, `Inventory/`  
Настройки: Project Settings → **BTZ Faction**, **BTZ Bot Loadout**, **BTZ Continuum**  
Связанные гайды: `Docs/Continuum_Setup_Guide.md`, `Docs/Trade_Setup_Guide.md`, `Docs/Dialogue_Setup_Guide.md`

---

## Главная идея

Игрок и бот делят одну pawn-иерархию. Бот — это `APlayerCharacter` с AI-контроллером и Continuum-жизненным циклом. Рядом с игроком — полный pawn; далеко — offline-record.

```
ABTZBaseCharacter          ← Faction, Health, LifeState, corpse loot
  └── APlayerCharacter     ← Inventory, Equipment, Camera, Climb, Strafe
        └── ABTZBotCharacter ← AIController, Loot/Squad/Narrative/Trade, ContinuumId
```

```
Player Start / GM          →  APlayerCharacter + ABTZPlayerController
Squad Spawner              →  ABTZBotSquad + N× ABTZBotCharacter → Continuum register
```

---

## Основные сущности

| Сущность | Класс | Роль |
|----------|-------|------|
| **Base** | `ABTZBaseCharacter` | Faction/Species, Health, stamina, corpse loot |
| **Player pawn** | `APlayerCharacter` | Камера, Inventory/Equipment/Climb/Strafe |
| **Bot pawn** | `ABTZBotCharacter` | AI + Continuum + squad + loadout |
| **Player PC** | `ABTZPlayerController` | Input, inventory/shop/dialogue RPC |
| **AI PC** | `ABTZAIController` | Perception, Idle/Follow/Search/Loot, combat |
| **Squad / Spawner** | `ABTZBotSquad` / `ABTZBotSquadSpawner` | Отряд и спавн на уровне |
| **Faction** | `UBTZFactionSettings` / `UBTZFactionLibrary` | Attitude matrix |
| **Loadout** | `UBTZBotLoadoutRegistry` / Profile | Экипировка по (Faction, Rank) |

---

## GameMode и BP

C++ `ABackToZarayskGameModeBase`:
- `PlayerControllerClass = ABTZPlayerController`
- `DefaultPawnClass = APlayerCharacter`

Карты `Gym_Default` / `L_Demo`: Blueprint  
`/Game/BackToZaraysk/Core/GameModes/GM_PlayerGameMode`  
(`DefaultEngine.ini` → `GameModeMapPrefixes`).

Типичный player BP: **BP_Player** (наследник `APlayerCharacter`). AnimBP: **ABP_Player**.

---

## Компоненты игрока

| Компонент | Где | Назначение |
|-----------|-----|------------|
| `UBTZHealthComponent` | Base | HP по частям тела |
| `UInventoryComponent` | Player | Слоты, карманы, рюкзак; server-auth |
| `UEquipmentComponent` | Player | Визуал экипировки |
| `UObstacleClimbingComponent` | Player | Vault / Mantle / Climb |
| `UStrafeComponent` | Player | Боковой стрейф |
| `UCameraComponent` | Player | Head socket (у бота удаляется) |
| `UBTZBaseCharMovementComponent` | Base | Sprint, prone, swim |
| `UBTZPlayerNarrativeComponent` | PlayerController | Talk / dialogue |

Ключевые поля base:
- `Faction` (player default: `Player`), `Species` (default `Human`) — replicated
- `LifeState` (`Alive` / `Knockdown` / `Dead`), `bIsDead`
- `CorpseLootStorage` — лут с трупа

Ключевые поля player:
- карманы (`PocketMiniGridCount` и размеры)
- lean / holster / climb (server RPCs)

---

## Боты (`ABTZBotCharacter`)

Defaults: `Faction = Bandits`, `bReplicates = true`, камера снята, `AIControllerClass = ABTZAIController`.

| Компонент | Роль |
|-----------|------|
| `UBTZBotLootComponent` | Скан pickup / corpse / container |
| `UBTZBotSquadMemberComponent` | Role, orders |
| `UBTZNarrativeParticipantComponent` | Dialogue, shop, bot quests |
| `UBTZBotTradeComponent` | Online trade у vendor |

На possess AIController добавляет: Combat, Job, Motivation, Mind.

| Поле | Смысл |
|------|--------|
| `BotRank` | Recruit / Regular / Veteran / Elite |
| `LoadoutProfileOverride` | иначе registry `(Faction, Rank)` |
| `bApplyLoadoutOnSpawn` | применить loadout в инвентарь |
| `SquadRole` | Leader / Assault / Sniper / … |
| `ContinuumAgentId` | id в Continuum |
| `bContinuumSuspended` | offline suspend |

AI состояния: Idle, Follow, Search, Loot.  
Mind: Combat, Rest, Panic, Patrol, Work, Migration…  
Long-term goals: Money, RevealZone, Migration, Trade, KillTarget, Survive…

---

## Сквад и спавнер

### `ABTZBotSquadSpawner`

| Поле | Назначение |
|------|------------|
| `SpawnMode` | RandomSize1To5 / Template / Manual |
| `BotClass` | subclass `ABTZBotCharacter` |
| `FactionOverride` | фракция отряда |
| `BotRank` | ранг членов |
| `SquadTemplate` | DA для Template mode |
| `ManualEntries` | ручной состав |
| `MemberSpacingCm` | расстояние между членами |
| `ContinuumHomeAnchor` | домашняя привязка Continuum |

После спавна: register squad в Continuum → optional assign home anchor.

### Loadout

`UBTZBotLoadoutProfile`: Equipment / ArmorMods / WeaponMods / loot rolls + optional BehaviorArchetype.  
Registry: Project Settings → **BTZ Bot Loadout**.

---

## Фракции

**`EBTZFactionId`**: None, Player, Neutral, Bandits, Military, Duty, Civilians, Wildlife, Mutants  
**`EBTZSpeciesId`**: Human, Wolf, Boar, Dog, Bloodsucker, …  
**`EBTZAttitude`**: Friendly, Neutral, Hostile

Резолв (`UBTZFactionLibrary::QueryAttitude`):  
outgoing override → species → faction matrix → defaults.

Combat target: `ShouldTreatAsCombatTarget`.

---

## Игрок vs бот

| | Игрок | Бот |
|--|-------|-----|
| Класс | `APlayerCharacter` / BP_Player | `ABTZBotCharacter` |
| Controller | `ABTZPlayerController` | `ABTZAIController` |
| Faction default | Player | Bandits |
| Continuum | нет | register / online / offline |
| Narrative | PC component + UI | Participant на pawn |
| Loadout | pickup / вручную | profile на spawn |
| Death | knockdown → death | Continuum death + squad detach |

Поток бота: Spawn → Continuum register → bind anchor → online рядом / offline далеко → wake.

---

## Чеклист: игрок + сквад на карте

1. Карта с `GM_PlayerGameMode` (или C++ GameMode).
2. **Player Start** на уровне.
3. Default Pawn = BP_Player, PC = `ABTZPlayerController`.
4. Player BP: Faction `Player`, mesh/ABP, камера, карманы.
5. Поставить `ABTZBotSquadSpawner`: BotClass, Faction, Rank, Template/Manual, **ContinuumHomeAnchor**.
6. Continuum Zone + Anchor на локации (`Docs/Continuum_Setup_Guide.md`).
7. Loadout в registry `(Faction, Rank)` или override.
8. Attitude в **BTZ Faction** (Bandits vs Player и т.д.).
9. PIE: игрок спавнится; сквад online рядом; далеко — offline.

---

## Практические правила

- Бот без Continuum Zone/Anchor на карте плохо мигрирует и не «живёт» offline осмысленно.
- `ContinuumHomeAnchor` на спавнере даёт стабильный дом отряду.
- Меняйте Faction на спавнере, не только на BP класса — иначе легко оставить Bandits по умолчанию.
- Story NPC (`bStoryCritical`) обычно не ходят в bot-quests / bot trade (см. narrative/trade).

---

## Связанные файлы

| Путь | Содержание |
|------|------------|
| `Characters/BTZBaseCharacter.*` | Base |
| `Characters/PlayerCharacter.*` | Player pawn |
| `Characters/Controllers/BTZPlayerController.*` | Input / RPC |
| `AI/BTZBotCharacter.*` | Bot |
| `AI/BTZAIController.*` | AI |
| `AI/Squad/BTZBotSquad*.*` | Squad / spawner |
| `AI/Loadout/BTZBotLoadout*.*` | Loadouts |
| `AI/Continuum/BTZContinuumSubsystem.*` | Registration |
| `Faction/BTZFaction*.*` | Attitudes |
| `Health/BTZHealthComponent.*` | HP |
| `Inventory/InventoryComponent.*` | Inventory |
| `BackToZarayskGameModeBase.*` | Defaults |
| `Docs/Trade_Setup_Guide.md` | Магазины / bot trade |
| `Docs/Continuum_Setup_Guide.md` | Зоны / якоря |
