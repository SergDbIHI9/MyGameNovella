# MyGameNovella & «Осколки Прошлого»

![Platforms](https://img.shields.io/badge/Platforms-Windows%20%7C%20Linux%20%7C%20Android%20%7C%20iOS%20PWA-0078D6?style=flat-square)
![Editor](https://img.shields.io/badge/Editor-C%23%20%2F%20.NET%209%20%2F%20Avalonia-512BD4?style=flat-square)
![Runtime](https://img.shields.io/badge/Runtime-C%2B%2B17%20%2F%20SFML%203.1-8CC445?style=flat-square)
![Tests](https://img.shields.io/badge/Unit%20Tests-35%20%2F%2035%20passing-2EA043?style=flat-square)
![Version](https://img.shields.io/badge/Version-0.9.4.1--multiplatform-CC2A3E?style=flat-square)

**MyGameNovella** — собственный движок и визуальный редактор новелл на **C# / Avalonia** с нативным графическим runtime-ядром на **C++17 / SFML 3.1**, а также разрабатываемая на нём детективно-мистическая визуальная новелла с элементами 2D-исследования **«Осколки Прошлого»** (`ShardsOfThePast.novel`).

> **Новое в версии `0.9.4`:**
> - **2D пиксельные головоломки (в стиле Omori)** прямо внутри движка (`Puzzle2D.hpp`, узел `Exploration`): свободное перемещение (`WASD`/стрелки), взаимодействие (`E`/`Space`), поиск улик, секретные предметы и головоломка на хронологический порядок. В «Осколки Прошлого» встроены **3 интерактивные комнаты** (`yuna_room`, `misty_shrine`, `glass_labyrinth`).
> - **Два персонажа в кадре одновременно** с мягким затемнением неактивного собеседника.
> - **Погодные эффекты** (`Rain`, `Fog`, `Fireflies`, `Shards`), **плавный кроссфейд фонов** (`0.35` с), **Автосохранение (`AutoSave`)** и **универсальные тост-уведомления (`Toast`)**.
> - **Обновлённый редактор:** узел `＋ 2D Головоломка`, Конструктор системных команд в узле `Action`, вкладка отладки **«Variables (Live)»**, расширенные Lua API и валидатор графа (`35 / 35` тестов).
> - **Полная документация в [`docs/INDEX.md`](docs/INDEX.md)** и **промо-сайт игры в [`website/index.html`](website/index.html)** с интерактивным Блокнотом, браузерной 2D-головоломкой и пакетами для скачивания.

---

## Документация и сайт

| Ресурс | Описание |
|---|---|
| [**docs/INDEX.md**](docs/INDEX.md) | Единый центр документации проекта |
| [**docs/ARCHITECTURE.md**](docs/ARCHITECTURE.md) | Архитектура C++17/SFML 3.1 ↔ C#/Avalonia, `Puzzle2D`, потоки |
| [**docs/EDITOR_GUIDE.md**](docs/EDITOR_GUIDE.md) | Руководство по редактору: 5 типов узлов, 2D-головоломки, Live Variables |
| [**docs/API_REFERENCE.md**](docs/API_REFERENCE.md) | Справочник `EngineCore.dll`, системных команд, Lua API и `PuzzleConfig` |
| [**docs/QA_CHECKLIST.md**](docs/QA_CHECKLIST.md) | Чеклист тестирования для QA перед релизом |
| [**website/index.html**](website/index.html) | Промо-сайт игры (живая версия: **[sergdbihi9.github.io/MyGameNovella](https://sergdbihi9.github.io/MyGameNovella/)** • релиз **[v0.9.4-test](https://github.com/SergDbIHI9/MyGameNovella/releases/tag/v0.9.4-test)**) |
| [**website/play/index.html**](website/play/index.html) | Полная мобильная офлайн-версия (iPhone / iPad Safari PWA и браузер): **[sergdbihi9.github.io/MyGameNovella/play/](https://sergdbihi9.github.io/MyGameNovella/play/)** |
| [**EngineAndroid/**](EngineAndroid/) | Нативный Android-проект (Kotlin + WebViewAssetLoader), собирающий офлайн-пакет `ShardsOfThePast_v0.9.4_Android.apk` |

---

## Визуальный обзор движка

| Визуальный редактор графа (Avalonia UI) | Кастомное Главное меню (C++ / SFML 3) |
| :---: | :---: |
| ![Редактор MyGameNovella](Assets/Docs/editor.png) | ![Главное меню](Assets/Docs/main_menu.png) |

| Экран настроек в реальном времени | Игровое окно (HD + сглаживание + тени) |
| :---: | :---: |
| ![Экран настроек](Assets/Docs/settings.png) | ![Диалоговое окно в HD](Assets/Docs/gameplay_hd.png) |

---

## Игра «Осколки Прошлого»

Актуальная версия: **`ShardsOfThePast.novel`** *(102 узла, 3 2D-головоломки, 4 концовки; резервные копии сохранены в `ShardsOfThePast_v1_backup.novel` и `ShardsOfThePast_v2_backup.novel`)*.

### Сюжет и атмосфера
- **Жанр:** мрачный психологический детектив, параноидальная мистика, 2D пиксельное исследование комнат.
- **Сеттинг:** тихая пригородная префектура Японии у сосновых холмов («Туманная чаща»).
- **Завязка:** в городке бесследно исчезают люди. После ночи сонного паралича исчезает младшая сестра **Юна**, а восемнадцатилетнего **Рена Асаи** находят без сознания у границы северного леса — подозрение ложится на него самого. Прикоснувшись к отцовскому ключу-кулону, Рен попадает в **Стеклянный Архив** — пространство парящих осколков памяти, где **Хранитель Архива** предлагает сделку: правда в обмен на собственные воспоминания.

### Персонажи

| Рен Асаи (18 лет) | Юна Асаи (15 лет) | Хранитель Архива |
| :---: | :---: | :---: |
| <img src="Assets/char_ren.png" width="200" alt="Рен Асаи"> | <img src="Assets/char_yuna.png" width="200" alt="Юна Асаи"> | <img src="Assets/char_keeper.png" width="200" alt="Хранитель Архива"> |
| Старший брат, мучимый бессонницей и чувством вины. Попадает под подозрение после ночи у леса. | Младшая сестра с латунным ключом-кулоном отца. Рисует осколки стекла и скрывает память от боли. | Безликое отражение Рена с чёрными белками глаз. Меняет правду на чужие воспоминания. |

| Мио *(пропускаемый персонаж)* | Хиро | Мика |
| :---: | :---: | :---: |
| <img src="Assets/char_mio.png" width="200" alt="Мио"> | <img src="Assets/char_hiro.png" width="200" alt="Хиро"> | <img src="Assets/char_mika.png" width="200" alt="Мика"> |
| Пропавшая 2 года назад школьница. Появляется, только если Рен нашёл её секретный портрет в 2D-комнате Юны (`HasMioDrawing = 1`). | Лучший друг Рена с начальной школы. Если пожертвовать памятью о нём — перестаёт узнавать друга. | Наблюдательная одноклассница и подруга Рена, помогающая проверить старые дела о пропавших. |

### Локации и CG-арт

| Японский школьный двор (`bg_school.png`) | Туманная чаща (`bg_forest.png`) |
| :---: | :---: |
| ![Школьный двор](Assets/bg_school.png) | ![Туманная чаща](Assets/bg_forest.png) |

| Стеклянный Архив (`bg_archive.png`) | CG: Паническая атака в лесу (`cg_panic_forest.png`) |
| :---: | :---: |
| ![Стеклянный Архив](Assets/bg_archive.png) | ![CG паника в лесу](Assets/cg_panic_forest.png) |

### Ключевые механики и 4 концовки
- **3 встроенные 2D-головоломки:** *Комната Юны* (`yuna_room` → секрет `HasMioDrawing`), *Заброшенное святилище* (`misty_shrine`) и *Зал Трёх Зеркал* (`glass_labyrinth` с хронологическим порядком активации).
- **Живой Блокнот расследования (`N`):** улики по персонажам + красное зачёркивание опровергнутых фактов.
- **Автосохранение (`AutoSave`) + 6 ручных слотов + глобальные Достижения.**
- **4 концовки:** **«Реальность»**, **«Сон»**, **«Рассвет» *(истинная)*** и **«Подозреваемый» *(паранойя)***.

---

## Быстрый старт и сборка

### Требования
- **.NET 9 SDK**, **CMake** и **Visual Studio** (Desktop development with C++ x64)
- **SFML 3.1** уже включена в `EngineCore/SFML`

### Основные команды

```powershell
# Запустить игру «Осколки Прошлого» сразу в игровом режиме
dotnet run --project EnginePlayer/EnginePlayer.csproj -- --play "ShardsOfThePast.novel"

# Запустить визуальный редактор
dotnet run --project EngineEditor/EngineEditor.csproj

# Собрать C++ ядро + редактор + плеер
dotnet build EnginePlayer/EnginePlayer.csproj -m:1 -nr:false

# Запустить все 35 модульных тестов
dotnet test EngineEditor.Tests/EngineEditor.Tests.csproj -m:1 -nr:false -p:EnableNativeEngineBuild=false

# Собрать архивы для скачивания на сайте (website/downloads/)
powershell -ExecutionPolicy Bypass -File .\scripts\package_site_downloads.ps1
```

### Сборка на Linux x64 и Android

```bash
# Linux x64: собрать libEngineCore.so (SFML 3.1 подтягивается автоматически при отсутствии в системе)
bash scripts/build-enginecore.sh Release ./out-linux
dotnet test EngineEditor.Tests/EngineEditor.Tests.csproj -c Release -p:EnableNativeEngineBuild=false

# Android: подготовить офлайн-ассеты и собрать APK (JDK 17 + Android SDK)
bash scripts/prepare-android-assets.sh
cd EngineAndroid && gradle assembleRelease
```

Автоматическая сборка и публикация релизов для **Linux x64** (`ShardsOfThePast_Demo_Linux64.tar.gz`, `MyGameNovella_Editor_v0.9.4_Linux64.tar.gz`) и **Android** (`ShardsOfThePast_v0.9.4_Android.apk`) настроены в [`.github/workflows/build-ports.yml`](.github/workflows/build-ports.yml).

---

## Игровое управление

| Клавиша / Кнопка | Режим | Действие |
|---|---|---|
| `ЛКМ` / `Пробел` | Новелла | Следующая реплика / ускорить печать |
| `WASD` / Стрелки | 2D-головоломка | Перемещение персонажа по комнате |
| `E` / `Пробел` / `Enter` | 2D-головоломка | Осмотреть объект / закрыть окно осмотра / выйти через дверь |
| `N` (`NOTES`) | Оба режима | Открыть/закрыть Блокнот расследования |
| `F5` / `F9` | Новелла | Быстрое сохранение / загрузка |
| `L` / `A` / `H` / `T` | Новелла | История / Авточтение / Скрыть UI / Пропуск прочитанного |
| `Esc` (`MENU`) | Оба режима | Главное меню и настройки (возвращает обратно в новеллу или 2D-комнату) |
