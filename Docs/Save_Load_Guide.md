# Save / Load (этап 1)

Координатор кампании: `UBTZSaveSubsystem` (GameInstance subsystem).

Обзор: `Docs/Project_Overview.md`  
Кооп / DL2: `Docs/Multiplayer_Coop_Progress.md`

---

## Слоты

| Слот | Содержимое |
|------|------------|
| `BTZ_Campaign_Narrative` | Факты, квесты, репутация, магазины |
| `BTZ_Campaign_Continuum` | Offline/online Continuum (приоритетно из `UBTZGlobalContinuumSubsystem`; local Capture → Global перед save) |
| `BTZ_Campaign_Meta` | Карта, timestamp, summary |
| `BTZ_Campaign_Player` | Позиция игрока + инвентарь/экипировка (этап 2) |
| `BTZ_Campaign_World` | Контейнеры, поднятые предметы уровня, runtime drops (этап 3–4) |
| `BTZ_GuestPendingReward` | Временный инвентарь гостя после выхода из co-op (этап 4) |

---

## Поток

**Новая игра:** `PrepareNewGameSession()` → wipe всех слотов → travel.

**Сохранить (пауза / выход в меню):** `SaveCampaign()` — только host/standalone (`CanPersistCampaignProgress`).

**Продолжить:** меню → `ContinueCampaign()` → travel на карту из meta → `StartPlay` грузит narrative/continuum → применяется transform игрока.

Continuum: диск → Global snapshot один раз (`bPendingCampaignRestore`); дальше local ↔ Global через Capture/Restore при map travel. Пустой NewGame может bootstrap-нуть популяцию из `UBTZGlobalWorldGraphAsset::Population` и seed-нуть `AnchorRespawns` из World Graph.

---

## Этап 1 — что есть

- Orchestrator `UBTZSaveSubsystem`
- Continue в главном меню
- Save в паузе
- Autosave при «В главное меню» (host)
- Player: позиция/поворот

## Этап 2 — инвентарь (реализовано)

- Snapshot экипировки, рюкзака, пояса, карманов, внутренних хранилищ жилета/рюкзака
- Моды брони/оружия, состояние огнестрела (патронник, износ, нагрев)
- Стеки патронов и деньги
- Autosave narrative/continuum пишет в те же `BTZ_Campaign_*` слоты (unified)

## Этап 3 — состояние мира (реализовано)

- Контейнеры: сгенерированный лут, содержимое ячеек, флаг `bLootGenerated`
- Предметы уровня: после подбора не появляются снова при Continue
- Ключ актора: стабильный `GetPathName()` (без PIE-префикса)

## Этап 4 — runtime drops и guest reward (реализовано)

- **Runtime drops:** предметы, выброшенные из инвентаря во время игры, сохраняются в `BTZ_Campaign_World` (`RuntimeDrops`) и восстанавливаются при Continue
- **Multi-map world state:** при map travel runtime state кэшируется per-map (`WorldStates[]`); при возврате на карту восстанавливается из кэша или сейва
- Идентификатор: `FGuid` на `APickupBase` (назначается при выбросе)
- Подбор runtime drop удаляет запись из следующего сейва
- **Guest reward (DL2):** при выходе гостя из сессии (`ReturnToMainMenu` / `NetworkFailure`) локальный инвентарь пишется в `BTZ_GuestPendingReward`
- При solo **Продолжить** pending reward подменяет инвентарь из `BTZ_Campaign_Player`, слот очищается
- Кампанийные слоты гостя по-прежнему не перезаписываются в co-op (`CanPersistCampaignProgress`)

## Что входит в Continuum save

- Agent records: presence, позиция, squad/job, goal, inter-map travel, offline state.
- Anchor respawn runtime: cooldowns, `ControllingFaction`, `ControllingSpecies`, `bContested`, `bControlLocked`.
- Постоянные базы (`PermanentControlling*`) не хранятся отдельным слоем в save: они сидят respawn-runtime при создании и дальше сохраняется уже runtime-состояние.

## Совместимость

- Continue требует все 5 кампанийных слотов, включая `BTZ_Campaign_World`
- Старые сейвы без world-слота не восстановят состояние мира
