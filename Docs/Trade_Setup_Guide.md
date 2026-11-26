# Торговля и магазины

Архитектурная памятка BackToZaraysk: shop definition, UI игрока, buy/sell/barter, валюта, bot/offline trade Continuum и чеклист настройки.

Исходники: `Source/BackToZaraysk/Trade/`  
Bot trade: `AI/Economy/BTZBotTrade*.*`, `AI/Continuum/BTZContinuumOfflineTrade.*`  
Настройки: Project Settings → **BTZ Shop UI**, **BTZ Continuum** → `Continuum|BotTrade`  
Связанные гайды: `Docs/Dialogue_Setup_Guide.md`, `Docs/Characters_Setup_Guide.md`, `Docs/Continuum_Setup_Guide.md`

---

## Главная идея

Магазин — Data Asset `UBTZShopDefinition` на NPC (`ShopDefinition`). Игрок открывает UI через dialogue effect **OpenShop**. Покупки/продажи — authority-only в `UBTZShopSubsystem`. Боты торгуют тем же stock/pricing без UI; offline — abstract state в Continuum record.

```
Dialogue OpenShop  →  ShopSubsystem session  →  Client_OpenShop → BTZShopWidget
Bot у Trade-якоря  →  BotTradeComponent / OfflineTrade → TraderBuy / Sell
```

---

## Основные сущности

| Сущность | Класс | Роль |
|----------|-------|------|
| **Shop def** | `UBTZShopDefinition` | Ассортимент, валюта, репутация, barter |
| **Subsystem** | `UBTZShopSubsystem` | Сессии, stock, buy/sell/barter, save |
| **UI** | `UBTZShopWidget` | Trade / Buyback, категории |
| **Currency** | `UBTZCurrencyLibrary` + Money items | Sum / spend / add |
| **NPC** | `UBTZNarrativeParticipantComponent` | `ShopDefinition` |
| **Bot trade** | `UBTZBotTradeComponent` | Online у vendor |
| **Offline trade** | `UBTZContinuumOfflineTrade` | Trade без pawn |
| **Anchor** | `ABTZContinuumAnchor` | `VendorActor`, optional shop override |

---

## Поля `UBTZShopDefinition`

| Поле | Назначение |
|------|------------|
| `ShopId` | Стабильный id (stock save, lifetime purchases) |
| `DisplayName` | UI |
| `CurrencyItemClass` | **Обязателен** для открытия магазина (`UMoneyItemData`) |
| `BuyPriceMultiplier` | Множитель цены покупки у NPC (default 1.0) |
| `MaxTradeDistanceCm` | Дистанция сессии (default ~350) |
| `AssortmentRefreshIntervalSeconds` | Период реролла ассортимента |
| `ReputationFaction` | None = без реп-модификатора |
| `BuyDiscountPer100Reputation` / `SellBonusPer100Reputation` | Скидки/бонусы |
| `SaleStock[]` | Что NPC продаёт |
| `PurchaseStock[]` | Что NPC покупает |
| `BarterOffers[]` | Обмен без валюты |

### Sale (`FBTZShopSaleEntry`)

| Поле | Смысл |
|------|--------|
| `RowId` | Ключ строки |
| `PickupBlueprintClass` | `APickupBase` — свойства/иконка |
| `BaseBuyPrice` | База цены |
| `SpawnChance` | 0…1 при refresh |
| `MinQuantity` / `MaxQuantity` | Stock после ролла |
| `Category` | Фильтр UI / bot planner (`Ammo`, `Food`, `Medical`…) |
| `bNeverRestock` | Не восстанавливать после 0 |
| `MaxLifetimePurchasesPerPlayer` | −1 unlimited; 1 = уникальный |
| `AvailabilityConditions` / `OnPurchaseEffects` | Narrative |

### Purchase (`FBTZShopPurchaseEntry`)

`BaseBuyPrice` × `BuyCoefficient` (часто **0.4**) × sell-rep → выплата игроку.

### Barter (`FBTZShopBarterEntry`)

Required pickup + count ↔ Reward pickup + count; лимит exchanges; conditions/effects.

---

## Как открывается магазин (игрок)

1. На NPC: `NarrativeParticipant.ShopDefinition` = DA.
2. В диалоге: effect `OpenShop`.
3. Effect берёт shop с **DialogueTarget** → `AuthorityOpenShop`.
4. Требования: authority, vendor, **`CurrencyItemClass` задан**, дистанция ≤ `MaxTradeDistanceCm`.
5. Client: `Client_OpenShop` → `UBTZShopWidget`.

RPC: `Server_RequestBuyShopItem`, `Server_RequestSellShopItems`, `Server_RequestBarterExchange`, `Server_RequestCloseShop`.

---

## Buy / Sell / Barter

| Действие | Логика |
|----------|--------|
| **Buy** | `ceil(BaseBuyPrice × BuyPriceMultiplier × BuyRepMult)` → spend currency → deduct stock → grant item |
| **Sell** | Match `PurchaseStock` по классу пикапа; валюту не скупают; payout с `BuyCoefficient` |
| **Barter** | Снять required → выдать reward; лимит exchanges |

Assortment роллится по `SpawnChance` / Min–Max; refresh по таймеру; stock персистится.

UI tabs: **Trade**, **Buyback** (продажа со staging).

---

## Валюта

| Класс | Роль |
|-------|------|
| `AMoneyBase` | World pickup (`CurrencyId` часто `"Rubles"`) |
| `UMoneyItemData` | Inventory instance; 1 unit ≈ 1 рубль |
| `UBTZCurrencyLibrary` | `GetTotalCurrencyAmount`, `AuthorityTrySpendCurrency`, `AuthorityAddCurrency` |

Без `CurrencyItemClass` на shop def открытие **молча падает**.

---

## Bot trade

### Online (`UBTZBotTradeComponent`)

- Gate: Continuum `bEnableBotTrade`
- Cooldown / interval / arrival radius — в Continuum settings (`BotTrade*`)
- Skip: dead, Continuum suspended, `bStoryCritical`
- Vendor: Anchor `VendorActor` + shop (`ShopDefinitionOverride` или Participant на NPC)
- Plan: `UBTZBotTradePlanner` (продать junk / купить ammo/food/medical по Category)
- После trade: hooks bot quests

### Offline (`UBTZContinuumOfflineTrade`)

Тот же vendor/shop на **record**; abstract grants → применяются при wake pawn.

### Anchor

| Поле | Смысл |
|------|--------|
| `VendorActor` | Soft ref на NPC-торговца |
| `ShopDefinitionOverride` | Если на NPC нет ShopDefinition |
| `JobHint` = Trade | Расписание / мотивация к торговцу |

---

## Inventory / сеть

- Выдача и снятие предметов — **только authority** (`UInventoryComponent`).
- Shop grant создаёт item из CDO пикапа (`AuthorityGrantShopItemFromPickup`).
- Подробности репликации: `Inventory/INVENTORY_REPLICATION_CONTRACT.md` (если есть в репо).

---

## Чеклист нового магазина

1. Создать `UBTZShopDefinition`: уникальный `ShopId`, `DisplayName`.
2. Задать `CurrencyItemClass` (Money item data).
3. Заполнить `SaleStock` (RowId, Pickup BP, price, chance, qty, Category).
4. Заполнить `PurchaseStock` + при необходимости `BarterOffers`.
5. Опционально: `ReputationFaction` + discount/bonus.
6. На vendor NPC: `ShopDefinition` = этот DA.
7. В диалоге: effect **OpenShop** (часто на choice «Торговать»).
8. Для ботов: Anchor `VendorActor` → NPC; `JobHint=Trade`; Continuum `bEnableBotTrade`.
9. Выдать игроку валюту для PIE.
10. PIE: диалог → UI → buy/sell/barter; отойти дальше `MaxTradeDistanceCm` → сессия закрывается.

---

## Практические правила

- OpenShop читает shop **только** с Participant диалог-таргета (не из ParamA).
- Категории для bot planner: имена вроде `Food`, `Medical`, `Ammo` на `SaleEntry.Category`.
- `bNeverRestock` + `MaxLifetimePurchasesPerPlayer=1` — квестовый уникальный товар.
- Стабильный offline trade: Anchor физически рядом с `VendorActor`.

---

## Связанные файлы

| Путь | Содержание |
|------|------------|
| `Trade/BTZShopDefinition.*` | DA магазина |
| `Trade/BTZShopTypes.h` | Client view, requests |
| `Trade/BTZShopSubsystem.*` | Runtime |
| `Trade/UI/BTZShopWidget.*` | UI |
| `Trade/BTZCurrencyLibrary.*` | Валюта |
| `GameData/Items/MoneyBase.*` | Money pickup |
| `Narrative/BTZNarrativeEffects.*` | OpenShop |
| `Narrative/Components/BTZNarrativeParticipantComponent.*` | ShopDefinition |
| `Characters/Controllers/BTZPlayerController.*` | Shop RPC |
| `AI/Economy/BTZBotTradeComponent.*` / `BTZBotTradePlanner.*` | Online bots |
| `AI/Continuum/BTZContinuumOfflineTrade.*` | Offline |
| `AI/Continuum/BTZContinuumAnchor.*` | VendorActor |
| `Docs/Dialogue_Setup_Guide.md` | OpenShop в диалоге |
| `Docs/Characters_Setup_Guide.md` | NPC / боты |
| `Docs/Continuum_Setup_Guide.md` | Якоря Trade |
