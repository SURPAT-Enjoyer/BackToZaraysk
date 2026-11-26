# Контракт репликации инвентаря (BackToZaraysk)

Этот документ фиксирует **фактический** контракт репликации инвентаря в текущей реализации (UE5 + Iris), чтобы:

- изменения UI/сетевого слоя не ломали порядок и инварианты;
- было понятно, **какие данные считаются истиной** и где именно;
- было ясно, почему существуют “зеркала” без `UObject*` и почему они не дублирование.

## Термины

- **Owner / owning client**: клиент, которому принадлежит актор-владелец инвентаря (обычно `APlayerCharacter`).
- **Авторитет (server authoritative)**: вся логика размещения/экипировки/модов выполняется на сервере; клиент присылает только запросы.
- **Runtime Item Instance**: объект `UInventoryItemData` (и наследники), созданный во время игры и реплицируемый как сабобъект.
- **Client visual stub**: клиентский `UEquippableItemData`, созданный из `RepEquipmentMirror` (флаг `bIsClientVisualStub`) только для UI/визуала, не является источником истины.
- **Mirrors**: реплицируемые структуры без (или с минимальной зависимостью от) `UObject*`, используемые для надежной синхронизации UI/мешей при нестабильном порядке резолва ссылок.

## Общее правило авторитета

- **Сервер** — единственный источник истины по:
  - содержимому инвентаря/карманов/пояса/внутренних хранилищ экипировки;
  - размещению предметов по клеткам (placement maps);
  - составу экипировки и установленным модам;
  - созданию/уничтожению runtime item instances и их “перемещению” между outer’ами (игрок ↔ пикап/контейнер).

Клиент:

- не имеет права “сам” менять размещение; он может только отправлять RPC с параметрами “куда хочу”;
- не должен полагаться на то, что `UObject*` ссылки в реплицируемых массивах будут валидны уже в первый `OnRep`.

## Что реплицируется

### 1) Owner-only массивы предметов (сами объекты)

В `UInventoryComponent::GetLifetimeReplicatedProps` (см. `InventoryComponent.cpp`) следующие массивы реплицируются **только владельцу** (`COND_OwnerOnly`):

- `BackpackItems`
- `BeltStorageItems`
- `Pocket1Items`, `Pocket2Items`, `Pocket3Items`, `Pocket4Items`

Это “списки предметов”, т.е. ссылки на runtime `UInventoryItemData` сабобъекты, которые сервер зарегистрировал для репликации (см. ниже).

### 2) Equipment: 2 параллельных канала

Экипировка имеет два реплицируемых представления:

- `RepEquipmentSlots` (`TArray<FFlatEquipmentSlot>`, `ReplicatedUsing=OnRep_RepEquipmentSlots`)
  - содержит `Slot + UObject* Item`
  - **у owning client ссылки могут приходить кадром позже** (возможны строки с `Slot` и `Item == nullptr` на первом `OnRep`)

- `RepEquipmentMirror` (`TArray<FRepEquipmentMirrorSlot>`, `ReplicatedUsing=OnRep_RepEquipmentMirror`)
  - **не зависит от резолва `UObject*`**
  - несет достаточно данных, чтобы клиент построил `client visual stub` и показал UI/меши:
    - `ItemDataClassPath`, иконки/меши soft-path’ами
    - размеры, веса, rotatable
    - данные о модах и внутреннем хранилище (см. `AdditionalStorageItemsMirror`)

**Правило**: для owning client основным источником для UI/визуала считается `RepEquipmentMirror` (если он не пустой).

### 3) Placement карты (вместо TMap)

UE не реплицирует `TMap`, поэтому карты размещения передаются как плоские “строки”:

- `RepItemPositions` (`TArray<FFlatItemPosRow>`, `COND_OwnerOnly`, `OnRep_RepInventoryMaps`)
  - зеркало `ItemPositions` (например, “позиция” в бекпаке/общем гриде и т.п.)

- `RepPocketRows` (`TArray<FFlatPocketRow>`, `COND_OwnerOnly`, `OnRep_RepInventoryMaps`)
  - зеркало:
    - `PocketIndexByItem`
    - `PocketCellByItem`
    - `PocketRotByItem`

**Правило**: клиент никогда не читает `TMap` напрямую как “истину”; он принимает их как derived state, восстанавливаемый из `Rep*` в `OnRep_RepInventoryMaps`.

### 4) Внутренние хранилища предметов (equip mods / экипировка)

Для предметов с внутренним хранилищем используются собственные “placement rows”:

- `UEquipModBaseItemData::RepPersistentStorageRows` (`OnRep_PersistentStorageRows`)
  - по приходу пересобираются `PersistentCellByItem/PersistentRotByItem/PersistentGridByItem`
  - затем дергается `ABTZPlayerController::RefreshOpenedEquipModStorageUI()` (только локальные контроллеры)

Дополнительно, чтобы owning client мог **всегда** восстановить “что лежит внутри экипировки” даже при проблемах резолва ссылок, сервер добавляет это в `RepEquipmentMirror` как:

- `FRepEquipmentMirrorSlot::AdditionalStorageItemsMirror` (items + grid/cell/rot)

Клиент в `ApplyClientEquipmentFromMirror()` восстанавливает:

- `EquipmentStorage[Stub] = MirroredItems`
- `Stub->Persistent*` и `Stub->Stored*` карты размещения
- `Stub->PersistentStorage.AddUnique(item)`

## Сабобъекты: регистрация, outer и жизненный цикл

### Инвариант: все runtime предметы должны быть реплицируемыми сабобъектами

Сервер обязан регистрировать runtime item instances через:

- `UInventoryComponent::RegisterInventoryItemForReplication(Item)`
  - outer предмета принудительно делается `OwnerActor` (а не компонент), затем `Owner->AddReplicatedSubObject(Item)`
  - имя делается уникальным через `MakeUniqueObjectName(...)`

При удалении/переносе из инвентаря сервер обязан:

- снять регистрацию `RemoveReplicatedSubObject`
- убрать из `RegisteredInvItemsForReplication`

### Перенос предмета “в мир” (drop/pickup)

При выбросе/передаче предмета актору в мире сервер делает:

- `DetachInventoryItemForWorldActor(Item, WorldActor)`
  - `UnregisterInventoryItemFromReplication(Item)` на владельце
  - `Item->Rename(..., WorldActor)`
  - `WorldActor->AddReplicatedSubObject(Item)` (например, `APickupBase`), `ForceNetUpdate()`

Это часть контракта: **визуал и свойства ItemInstance на пикапе считаются валидными только если ItemInstance зарегистрирован как сабобъект на акторе пикапа**.

## Порядок/тайминг применения на клиенте (OnRep)

### Equipment

- `OnRep_RepEquipmentMirror()` → `ApplyClientEquipmentFromMirror()`
  - строит `client visual stubs` в `EquipmentSlots`
  - синхронизирует `UEquipmentComponent` (`SyncFromInventoryEquipmentSlots`)
  - вызывает `RefreshOwningClientInventoryUI(this)`

- `OnRep_RepEquipmentSlots()` → `ApplyRepEquipmentSlotsToLocalState()`
  - если `RepEquipmentMirror.Num() > 0` и мы на клиенте → **немедленно предпочитает mirror** и возвращает
  - если пришли слоты, но `Item == nullptr` для всех → не синкает, только refresh UI
  - на локально-контролируемом pawn делает **повтор** применения:
    - `NextTick`
    - и через `0.2s` (страховка от позднего резолва `UObject*`)

**Инвариант**: owning client не должен считать “первый OnRep RepEquipmentSlots” достаточным; корректное состояние может быть достигнуто только после повторного применения или через mirror.

### Placement maps

- `OnRep_RepInventoryMaps()` полностью пересобирает локальные `ItemPositions` и pocket-карты из `RepItemPositions/RepPocketRows`, затем `RefreshOwningClientInventoryUI(this)`.

## RPC/валидация: адресация предметов

Клиентские RPC для DnD/модов/сплита и т.п. **не должны доверять `UObject*`**, потому что:

- клиент может иметь stub’ы;
- ссылки могут быть `nullptr` или устаревшими;
- предмет может лежать во внешнем хранилище (контейнер/пикап/внутренний мод).

Для этого используется `FInventoryNetDropLocation` (`InventoryNetTypes.h`):

- клиент формирует “где лежит предмет” (`TryBuildNetDropLocationFromItem`)
- сервер резолвит реальный `UInventoryItemData*` (`ResolveItemFromNetDropLocation`)

**Инвариант**: серверные операции должны работать корректно даже если `UObject*` аргумент в RPC — `nullptr`, при наличии корректного `FInventoryNetDropLocation`.

## Триггеры отправки зеркал с сервера

- `UInventoryComponent` тикает **только на сервере** с интервалом \(1/30\) сек (см. `InventoryComponent.cpp`: `InventoryMirrorFlushHz = 30.f`, `PrimaryComponentTick.TickInterval = 1.f / InventoryMirrorFlushHz`). На каждом тике вызывается `FlushInventoryReplication()`.
  - Это даёт **eventual consistency**: если где-то забыли дернуть “push”, зеркала всё равно будут пересобраны до ближайшего net update.
  - Но это **не заменяет** немедленный `ForceNetUpdate()` в ситуациях, когда UI должен обновиться “прямо сейчас” (DnD, экипировка, выброс).

- `FlushInventoryReplication()` собирает:
  - `RepEquipmentSlots` из `EquipmentSlots`
  - `RepEquipmentMirror` из `EquipmentSlots` (включая моды + additional storage mirror)
  - `RepItemPositions` из `ItemPositions`
  - `RepPocketRows` из pocket-карт

- `PushInventoryReplicationNow()`:
  - вызывает `FlushInventoryReplication()`
  - затем `Owner->ForceNetUpdate()`

**Правило**: после любой операции, меняющей “публично наблюдаемое” состояние инвентаря/экипировки/размещения, сервер должен вызвать `PushInventoryReplicationNow()` (или гарантировать, что `FlushInventoryReplication` будет выполнен до следующего net update).

## UI синхронизация (контракт “что вызывает refresh”)

- Любой `OnRep_*` внутри `UInventoryComponent`, который меняет derived state, обязан завершаться `RefreshOwningClientInventoryUI(this)` (или эквивалентным отложенным refresh через контроллер), чтобы UI не жил в “полусостоянии”.
- `UEquipModBaseItemData::OnRep_PersistentStorageRows()` обновляет placement карты и вызывает `ABTZPlayerController::RefreshOpenedEquipModStorageUI()` для локальных контроллеров.

## Запрещенные допущения (то, на что нельзя рассчитывать)

- Нельзя рассчитывать, что `RepEquipmentSlots` придет с валидными `UObject*` уже в первый `OnRep`.
- Нельзя использовать `TMap` как “истинный источник” на клиенте — только как восстановленный кэш.
- Нельзя отправлять с клиента в RPC только `UObject*` без `FInventoryNetDropLocation` (или без возможности серверного резолва).

