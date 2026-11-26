# Мультиплеер: прогресс кампании (модель Dying Light 2)

Правило коопа BackToZaraysk: **мир и сюжет принадлежат хосту**. Гость играет в чужой кампании; локальный сейв гостя в сессии не используется и не перезаписывается.

Обзор проекта: `Docs/Project_Overview.md`  
Квесты / факты: `Docs/Quest_Setup_Guide.md`  
Сеть (host / join): `UBTZGameInstance`, меню паузы / мультиплеера

---

## Правило одной фразой

**Источник правды = мир хоста.** Сюжет, квесты, факты, Continuum, магазины — только у authority. Клиент видит реплицированный журнал, но не пишет кампанию на диск.

---

## Что общее, что личное

| Данные | При join | После disconnect гостя |
|--------|----------|-------------------------|
| Факты, квесты, репутация, магазины | Состояние **хоста** | У гостя локальный сейв **как был** |
| Continuum (боты / offline) | Состояние **хоста** | То же |
| Журнал UI | Snapshot с сервера (`ABTZNarrativeNetState`) | Локальный журнал не трогался |
| Инвентарь / экипировка в сессии | У каждого свой pawn | **Переносится** в `BTZ_GuestPendingReward` → solo Continue |
| Локальные слоты `BTZ_Campaign_*` у клиента | Не грузятся в мир хоста | Не перезаписываются хост-сессией |

Сохранение кампании (`AuthoritySaveNarrative` / `AuthoritySaveContinuum`) разрешено только если `CanPersistCampaignProgress()`:

- standalone, listen host, dedicated — **да**
- `NM_Client` — **нет** (явный guard + лог)

---

## UX

| Место | Текст / поведение |
|-------|-------------------|
| Главное меню → Мультиплеер | Предупреждение: вход в мир хоста; локальный прогресс не используется |
| Пауза у хоста | Адреса подключения + «кампания сохраняется у вас» |
| Пауза у гостя | «Гость в мире хоста… локальный сейв не меняется» / «Отключиться» |

Packaged: новая игра сразу listen server — гость подключается без reload мира у хоста.

---

## Диалоги

Co-op voting уже на сервере (majority + tie-break). Финальная authority — сервер/хост. Это совместимо с DL2 («решает хост», гости могут выражать мнение).

---

## Что не делаем

- Merge двух сюжетных сейвов при connect
- Перенос фактов/квестов гостя в мир хоста
- Автозатирание локального сейва гостя при join/leave

---

## Guest reward (DL2 «гость забирает лут»)

При disconnect гостя (`ReturnToMainMenu`, `NetworkFailure` на клиенте):

1. `UBTZSaveSubsystem::SavePendingGuestRewardFromLocalPlayer` — снапшот локально управляемого pawn
2. Слот `BTZ_GuestPendingReward` (не трогает `BTZ_Campaign_*`)

При solo **Продолжить**:

1. `AuthorityPreparePlayerTransformFromSlot` загружает `BTZ_Campaign_Player`
2. Если есть `BTZ_GuestPendingReward` — **подменяет** pending inventory и удаляет guest-слот
3. `AuthorityApplyPendingPlayerTransform` применяет инвентарь

Сюжет/квесты гостя остаются в старых локальных `BTZ_Campaign_Narrative` / `Continuum` (не менялись в co-op).

---

## Связанный код

| Файл | Роль |
|------|------|
| `UBTZGameInstance::CanPersistCampaignProgress` | Policy API |
| `BTZNarrativePersistence` / `BTZContinuumPersistence` | Save только authority, не client |
| `UBTZJoinGameMenuWidget` | Warning перед join |
| `UBTZPauseMenuWidget::RefreshNetworkSection` | Статус хост / гость |
| `UBTZSaveSubsystem::SavePendingGuestRewardFromLocalPlayer` | Guest loot на disconnect |
| `UBTZSaveSubsystem::TryMergeGuestPendingReward` | Merge при Continue |
| `UBTZWorldStateSubsystem` / `BTZWorldPersistence` | Runtime drops save/restore |
