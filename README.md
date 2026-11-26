# BackToZaraysk

Игровой проект на **Unreal Engine 5.7 (C++)**: survival / tactical TPS — фракции, Continuum-мир NPC, квесты и диалоги, торговля, баллистика, сеточный инвентарь, coop (listen server, до 4 игроков).

Репозиторий: https://github.com/SURPAT-Enjoyer/BackToZaraysk

## Требования

- Unreal Engine **5.7** (Epic Games Launcher)
- Visual Studio **2022** (workload C++ game development)
- [Git LFS](https://git-lfs.com) — крупные бинарники (`Content/Fab/...` и др.)
- Win64

## Быстрый старт

```bat
git lfs install
git clone https://github.com/SURPAT-Enjoyer/BackToZaraysk.git
cd BackToZaraysk
```

Дальше:

1. ПКМ по `BackToZaraysk.uproject` → Generate Visual Studio project files  
2. Собрать и открыть через `BuildAndRunEditor.bat`  
   или собрать `BackToZarayskEditor` и открыть `.uproject`

Путь движка по умолчанию в батнике: `C:\Program Files\Epic Games\UE_5.7` (при другой установке поправьте `UE_FOLDER` в `BuildAndRunEditor.bat`).

## Структура

| Путь | Назначение |
|------|------------|
| `Source/BackToZaraysk/` | Runtime C++ (Characters, Inventory, AI/Continuum, Narrative, Trade, Ballistics, …) |
| `Source/BackToZarayskEditor/` | Редакторные инструменты (диалоги, квесты, details) |
| `Content/` | Карты, Blueprint, оружие, персонажи, Fab-ассеты |
| `Config/` | DefaultEngine / Game / Input / Editor |
| `Docs/` | Обзор и гайды по системам |
| `Plugins/` | TonemapOverride, Water (engine), DLSS (локальные бинарники не в git) |

## Документация (`Docs/`)

| Файл | Тема |
|------|------|
| `Project_Overview.md` | Полный архитектурный обзор |
| `Концепт_Актуализация.md` | Концепт + статус реализации |
| `Continuum_Setup_Guide.md` | Зоны, якоря, online/offline AI |
| `Characters_Setup_Guide.md` | Игрок, боты, сквады, фракции |
| `Dialogue_Setup_Guide.md` / `Quest_Setup_Guide.md` | Диалоги и квесты |
| `Квесты.md` | Концепты квестов |
| `Trade_Setup_Guide.md` | Магазины, валюта |
| `Save_Load_Guide.md` / `Multiplayer_Coop_Progress.md` | Сейвы и coop |
| `Концепт.pdf` | Исходный концепт-документ |

## Крупные подсистемы

1. **Персонаж и движение** — TPS, Foot IK, плавание (плагин Water), stamina  
2. **Инвентарь и экипировка** — сетка, DnD, слоты, визуальное крепление мешей  
3. **Moddable снаряжение** — сетки модов, editor viewport (`Edit Mod Grids...`)  
4. **Баллистика** — физика пуль, поверхности  
5. **AI / Continuum** — зоны мира, боты online/offline, сквады, фракции  
6. **Narrative** — диалоги, квесты, журнал  
7. **Trade** — магазины и валюта  
8. **Сеть** — listen server, порт **7777**, `MaxPlayers=4`

## Git / LFS

- Не коммитить: `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`, `*.zip`  
- Очень крупные текстуры Fab (`Content/Fab/High_facade_of_the_factory_with_exit_gates/`) — **Git LFS**  
- После клона: `git lfs pull`  
- Бинарники NVIDIA DLSS в репозитории не хранятся — при необходимости соберите/подложите плагин локально  

## Лицензии контента

Ассеты из Fab / Megascans / сторонних паков — по их лицензиям Epic/издателей. Не выкладывайте репозиторий в public, если лицензии ассетов этого не позволяют.
