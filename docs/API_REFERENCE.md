# Справочник API и форматов MyGameNovella (v0.9.4)

Технический справочник для программистов и авторов скриптов: нативный API `EngineCore.dll`, системные команды, Lua API, формат файла `.novel` и синтаксис карт `PuzzleConfig`.

---

## 1. Нативный API `EngineCore.dll` (C++17 → C# P/Invoke)

Все строки передаются в кодировке **UTF-8** (`const char*` / `UnmanagedType.LPUTF8Str`). Соглашение о вызовах — `Cdecl`.

### Жизненный цикл и рендер
| Функция | Сигнатура (C#) | Описание |
|---|---|---|
| `InitEngine` | `InitEngine(int width, int height, string title, string basePath)` | Создаёт окно SFML (MSAA 4x), загружает шрифт и сбрасывает состояние сессии. |
| `TickEngine` | `bool TickEngine(float deltaTime)` | Один шаг цикла (опрос событий, анимации, погода, рендер). Возвращает `false` при закрытии окна. |
| `ShutdownEngine` | `CloseEngine()` (`EntryPoint="ShutdownEngine"`) | Останавливает звук, закрывает окно SFML и освобождает нативные ресурсы. |
| `GetLastErrorMessage` | `int GetLastErrorMessage(byte[] buffer, int capacity)` | Считывает накопленные нативные ошибки (отсутствующие файлы и т. п.). |

### Сцена, персонажи, погода и эффекты
| Функция | Сигнатура (C#) | Описание |
|---|---|---|
| `UpdateScene` | `UpdateScene(string bgName, string text, string charName, string charSpriteName, float charX, float charY)` | Обновляет фон (с плавным кроссфейдом `0.35` с при смене пути), текст, говорящего и основной спрайт. |
| `SetSecondaryCharacter` | `SetSecondaryCharacter(string? spritePath, float x, float y, bool primaryDimmed, bool secondaryDimmed)` | **(v0.9.4)** Отображает второго персонажа в кадре и управляет лёгким затемнением неактивного собеседника. |
| `SetWeather` | `SetWeather(string? weatherName)` | **(v0.9.4)** Включает погоду: `"None"`, `"Rain"`, `"Fog"`, `"Fireflies"`, `"Shards"`. |
| `ShowToast` | `ShowToast(string title, string subtitle, bool isGold)` | **(v0.9.4)** Показывает всплывающее уведомление-тост в правом верхнем углу экрана. |
| `ShakeScreen` | `ShakeScreen(float duration, float intensity = 10f)` | Запускает затухающую тряску игровой камеры (UI остаётся неподвижным). |
| `FlashScreen` | `FlashScreen(string hexColor, float duration = 0.5f)` | Выводит цветовую вспышку формата `#RRGGBB`. |
| `SetCharacterAnimation` | `SetCharacterAnimation(string animType)` | Анимация появления: `None`, `FadeIn`, `SlideLeft`, `SlideRight`, `Bounce`. |
| `SetWindowColors` | `SetWindowColors(string? bgHex, string? accentHex)` | Индивидуальные цвета диалогового окна и акцента сцены. |

### 2D-головоломки (`Puzzle2D`)
| Функция | Сигнатура (C#) | Описание |
|---|---|---|
| `StartPuzzle2D` | `StartPuzzle2D(string presetOrConfig, string title, string? accentHex)` | **(v0.9.4)** Запускает 2D пиксельную комнату по имени пресета (`yuna_room`, `misty_shrine`, `glass_labyrinth`) или тексту `PuzzleConfig` и переводит окно в `ScreenMode::Puzzle2D (3)`. |
| `StopPuzzle2D` | `StopPuzzle2D()` | **(v0.9.4)** Принудительно закрывает 2D-режим и возвращает режим диалогов. |
| `RegisterPuzzleCompletedCallback` | `RegisterPuzzleCompletedCallback(PuzzleCompletedCallback cb)` | **(v0.9.4)** Коллбэк `void(int optionalFound, int mistakes)` при проходе игрока через открытую выходную дверь. |

### Блокнот, достижения, меню и аудио
| Функция | Описание |
|---|---|
| `AddNotebookNote`, `CrossNotebookNote`, `ClearNotebook`, `RestoreNotebookNote` | Управление Блокнотом расследования (`NOTES` / `N`) и восстановление записей из сохранения. |
| `UnlockAchievement`, `LoadAchievementSilent` | Разблокировка достижений с золотым баннером и тихая загрузка профиля. |
| `SetMainMenuVisible`, `SetSettingsVisible`, `SetMainMenuStyle`, `SetDisplayMode`, `SetFontSize`, `SetTextRevealSpeed` | Главное меню, настройки и отображение. |
| `PlayMusic`, `StopMusic`, `SetMusicVolume`, `StartMusicFadeOut`, `PlaySound`, `StopSounds`, `SetSfxVolume` | Аудиосистема (BGM + до 16 одновременных SFX). |
| `RegisterChoiceCallback`, `RegisterClickCallback`, `RegisterHotkeyCallback`, `RegisterUiActionCallback` | Регистрация C# обработчиков ввода и UI. |

---

## 2. Системные команды узла `Action`

Формат: `Команда: аргументы` (регистр имени команды не важен, разделитель составных аргументов — `|`).

| Команда | Пример | Действие |
|---|---|---|
| `SetVar: <имя> = / + / - <число>` | `SetVar: Shards + 1` | Изменяет числовую переменную сюжета. |
| `NoteAdd: <Персонаж> \| <Факт>` | `NoteAdd: Юна \| Оставила ключ у окна` | Добавляет запись в Блокнот расследования. |
| `NoteCross: <Персонаж> \| <Факт>` | `NoteCross: Юна \| Просто ушла гулять` | Зачёркивает запись в Блокноте красной линией. |
| `Achievement: <id> \| <Название> \| <Описание>` | `Achievement: first_clue \| Первый осколок \| Найдена первая улика` | Выдаёт достижение и сохраняет его на диск. |
| `Weather: <тип>` | `Weather: Fireflies` | **(v0.9.4)** Меняет погоду (`None`, `Rain`, `Fog`, `Fireflies`, `Shards`). |
| `AutoSave` | `AutoSave` | **(v0.9.4)** Сохраняет прогресс в слот 6 (чтобы не перезаписывать быстрый слот F5) и показывает уведомление «Автосохранение». |
| `Toast: <Заголовок> [\| <Подзаголовок>]` | `Toast: Глава 2 \| Туманная чаща` | **(v0.9.4)** Показывает всплывающий тост в правом верхнем углу. |
| `PlayMusic: <путь>` / `StopMusic` | `PlayMusic: Assets/Audio/bgm_mystery.wav` | Запуск/остановка зацикленной музыки. |
| `PlaySound: <путь>` / `StopSound` | `PlaySound: Assets/Audio/sfx_glass.wav` | Проигрывание/остановка звуковых эффектов. |
| `Volume: <0..100>` / `FadeOut: <сек>` | `FadeOut: 1.5` | Громкость музыки и плавное затухание. |
| `Shake: <сек>` / `Flash: <#RRGGBB>` | `Shake: 0.4` / `Flash: #FFFFFF` | Тряска камеры и цветовая вспышка. |
| `FontSize: <12..32>` | `FontSize: 22` | Изменение размера шрифта диалогов. |

---

## 3. Lua API (`LuaScriptRunner`)

Скрипты в поле `LuaScript` узла `Action` выполняются в песочнице **MoonSharp** без доступа к `io`/`os`/.NET и с защитой от бесконечных циклов (`MaxInstructions = 10000`).

```lua
-- Переменные сюжета
local shards = get_var("Shards")
set_var("Shards", shards + 1)

-- Аудио и визуальные эффекты
play_music("Assets/Audio/bgm_mystery.wav")
play_sound("Assets/Audio/sfx_glass.wav")
stop_music()
stop_sound()
set_volume(75)
fade_music(1.5)
set_font_size(22)
shake(0.35)
flash("#FFFFFF")

-- Новые функции v0.9.4: Блокнот, достижения и погода
add_note("Рэн", "Часы в коридоре остановились ровно в 18:15")
cross_note("Рэн", "Часы просто сломались")
unlock_achievement("lua_detective", "Холодный расчёт", "Улика вычислена скриптом")
set_weather("Shards")
```

---

## 4. JSON-схема файла `.novel` (`formatVersion: 1`)

```json
{
  "formatVersion": 1,
  "mainMenu": {
    "title": "ОСКОЛКИ ПРОШЛОГО",
    "subtitle": "Каждое воспоминание имеет цену",
    "footerText": "Осколки Прошлого — v0.9.4",
    "backgroundColor": "#14161D",
    "accentColor": "#CC2A3E",
    "titleColor": "#F6F7FA"
  },
  "scenes": [
    {
      "id": "unique-stable-guid",
      "name": "Сцена 1",
      "nodeType": "Dialogue",
      "characterName": "Рэн",
      "text": "Собрано осколков: {Shards}",
      "background": "Assets/bg_school.png",
      "characterSprite": "Assets/char_ren.png",
      "characterX": 50,
      "characterY": 100,
      "secondaryCharacterSprite": "Assets/char_yuna.png",
      "secondaryCharacterX": 820,
      "secondaryCharacterY": 90,
      "weather": "Fireflies",
      "puzzlePreset": "yuna_room",
      "puzzleTitle": "Комната Юны",
      "puzzleConfig": "",
      "puzzleSecretVar": "HasMioDrawing",
      "targetSceneId": "next-scene-guid",
      "choices": []
    }
  ]
}
```

Допустимые значения `nodeType`: `"Dialogue"`, `"Choice"`, `"Condition"`, `"Action"`, `"Exploration"`.

---

## 5. Синтаксис карт `PuzzleConfig` (для пресета `custom`)

Когда `puzzlePreset` равен `"custom"`, поле `puzzleConfig` описывает комнату `15 × 10` тайлов с помощью директив `ключ=значение`:

```text
title=Забытый класс
intro=Найди дневник и ключ, чтобы открыть дверь. WASD — идти, E — осмотреть.
theme=room
ambient=rain
start=7,8
row=####WWW#WWW####
row=#D...........B#
row=#.............#
row=#...rrrrrrr...#
row=#...rrrrrrr...#
row=#...rrrrrrr...#
row=#.............#
row=#.............#
row=#.............#
row=#######X#######
# Формат объекта: obj=x,y,icon,required(0/1),order(0..N),Заголовок,Описание
# Иконки (icon): key, shard, mirror, photo, note, switch, exit, paper
obj=2,2,note,1,0,Дневник на парте,На обложке выцарапана дата исчезновения.
obj=12,2,photo,0,0,Старый эскиз,Секретный рисунок — засчитает переменную PuzzleSecretVar!
obj=7,9,exit,0,0,Дверь в коридор,Дверь открыта. Можно идти дальше.
```

Символы тайлов в строках `row=`:
- `#` — стена комнаты (`WallRoom`), `W` — окно с дождём (`WindowRain`), `r` — ковёр (`Rug`), `D` — стол (`Desk`), `B` — кровать (`Bed`), `X` — выходная дверь/портал (`ExitDoor`).
- `f` — лесная земля (`ForestGround`), `T` — сосна (`PineTree`), `S` — камень святилища (`ShrineStone`).
- `a` — стеклянный пол Архива (`ArchiveFloor`), `v` — пустота (`VoidWall`), `.` — базовый пол выбранной темы (`room` / `forest` / `archive`).
- `ambient`: `none`, `rain`, `fireflies`, `shards`.
