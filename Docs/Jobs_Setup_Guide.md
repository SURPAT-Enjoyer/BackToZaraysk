# Continuum Job Points — Setup Guide

Гибридная система работ для NPC у якорей Continuum. Если у якоря есть хотя бы один валидный Job Point, назначение работы идёт **только** через Job Points. Иначе остаётся старый путь: `JobHint` якоря + патруль.

Long-term goals (`SuggestedLongTermGoal` / `GoalValue`) якоря **не меняются** Job Points.

---

## Акторы

Каталог: `Source/BackToZaraysk/AI/Continuum/Jobs/`

| Класс | Назначение |
|-------|------------|
| `ABTZContinuumJobPoint` | Корень работы: JobId, AnchorId, schedule, filters, default или path mode |
| `ABTZContinuumJobPathNode` | Узел пути: позиция, montage, `NextNodes[]`, dwell |
| `ABTZContinuumJobLookArrow` | Look-стрелка узла: `LookId`, длительность |

Визуал в редакторе (сфера / стрелка) скрыт в игре (`SetHiddenInGame(true)`), как у `ABTZContinuumAnchor`.

---

## Default mode (`bPathMode = false`)

1. Поставить `ABTZContinuumJobPoint` у нужного якоря.
2. Задать уникальный `JobId` (`FName`) и `AnchorId` = id якоря.
3. `WorkType`, `Priority` (1 лучший … 5), `MaxWorkers`, `MinJobTimeGameMinutes` (default 60).
4. Опционально: `bUseSchedule` + слоты StartHour/EndHour (своё окно, не schedule якоря).
5. Filters: faction / species / rank / role.
6. Facing arrow + `WorkMontage` (soft) — анимация на месте **после** подхода к центру (`EntryArrivalRadiusCm`).
7. `EntryArrivalRadiusCm` (default 45) — насколько близко к центру нужно подойти, чтобы начать работу.

---

## Path mode (`bPathMode = true`)

1. Расставить `ABTZContinuumJobPathNode` по маршруту; связать `NextNodes`.
2. На Job Point: **обязательно** заполнить `PathRoots` = стартовые узлы; `PathTraversal` = Loop / PingPong / Once.
   - Без `PathRoots` job **не assign’ится** (и не блокирует hybrid fallback, если других assignable jobs нет).
3. На узле: `NodeMontage`, `DwellSec`, `ArrivalRadiusCm`, child/ссылки `LookArrows`.
4. Look: сортировка по возрастанию `LookId`; если на Job Point `bRandomizeLookOrder` — shuffle.
5. `PathWalkSpeedCmPerSec` влияет на offline step.

**Порядок online/offline:** сначала бот идёт к **центру Job Point** (`EntryArrivalRadiusCm`, default ~45 см), и только после этого стартует path / montage.

---

## Runtime (кратко)

- Continuum claim/assign на authority: score = Priority ASC → free capacity → filters → schedule → nearest к **центру** Job Point.
- `AssignedJobId` живёт в record/save; **не** сбрасывается при suspend→offline / wake.
- Release: death, inter-map travel, distant anchor travel, zone travel.
- Combat / Assist прерывают работу (`bJobInterrupted`), слот держится; после выхода — resume или reassign.
- Online: JobComponent enrich → движение Search к destination с tight acceptance → вход в работу → montage / path.
- Offline: если job уже назначен, record идёт и стоит на актуальной точке работы (`JobPoint` / path node), а не патрулирует центр якоря.
- Wake: при materialize бот появляется прямо на текущей точке работы assigned job, без squad spread/jitter.
- Offline без assigned job: остаётся старый fallback через `JobHint` якоря.

---

## Checklist

- [ ] У якоря с Job Points боты не ходят по старому JobHint patrol.
- [ ] У якоря без Job Points поведение как раньше (JobHint).
- [ ] MaxWorkers соблюдается; после MinJobTime возможен switch.
- [ ] Schedule: вне окна — доигрывают MinJobTime, затем release/reassign.
- [ ] Offline claim сохраняется; после wake бот продолжает ту же JobId.
- [ ] Offline worker не уходит в круги вокруг anchor center, если у него есть assigned job.
- [ ] Path Loop/PingPong/Once и look-стрелки работают online и offline.
- [ ] Combat interrupt → resume same job при валидной capacity/schedule.

Подробности hybrid-слоя: `Docs/Continuum_Setup_Guide.md` § Job Points.
