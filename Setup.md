# Руководство по установке, сборке и запуску MyGameNovella (Setup)

Это подробная пошаговая инструкция от чистого компьютера на Windows до запуска редактора визуальных новелл, создания своей новеллы и сборки автономной игры для игроков.

---

## Содержание

1. [Системные требования](#1-системные-требования)
2. [Установка необходимых инструментов](#2-установка-необходимых-инструментов)
3. [Скачивание проекта (клонирование)](#3-скачивание-проекта-клонирование)
4. [Сборка и первый запуск редактора](#4-сборка-и-первый-запуск-редактора)
5. [Запуск тестов](#5-запуск-тестов)
6. [Быстрый старт: как создать и проверить новеллу](#6-быстрый-старт-как-создать-и-проверить-новеллу)
7. [Запуск игры через отдельный Player](#7-запуск-игры-через-отдельный-player)
8. [Сборка и экспорт готовой игры (Release-пакет)](#8-сборка-и-экспорт-готовой-игры-release-пакет)
9. [Частые проблемы и их решение](#9-частые-проблемы-и-их-решение)

---

## 1. Системные требования

- **Операционная система:** Windows 10 / Windows 11 (x64).
- **Свободное место на диске:** от 5–8 ГБ (с учётом Visual Studio C++ инструментов и .NET SDK).
- **Права доступа:** возможность запускать PowerShell и устанавливать ПО.

> **Важно:** Библиотека **SFML 3.1.0** (заголовки, `.lib` и `.dll`) уже включена в репозиторий в папку `EngineCore/SFML`. Отдельно скачивать или собирать SFML **не нужно**.

---

## 2. Установка необходимых инструментов

Для работы с проектом вам понадобятся три компонента: **Git**, **.NET 9 SDK** и **Visual Studio с инструментами C++ (MSVC + CMake + Ninja)**.

### Шаг 2.1. Установка Git

Если Git ещё не установлен, скачайте его с [git-scm.com](https://git-scm.com/downloads/win) или установите через PowerShell:

```powershell
winget install --id Git.Git -e --source winget
```

Проверьте установку (в новом окне терминала):
```powershell
git --version
```

### Шаг 2.2. Установка .NET 9 SDK

Редактор `EngineEditor` и плеер `EnginePlayer` написаны на C# (.NET 9 / Avalonia).

1. Скачайте **.NET 9.0 SDK (x64)** с официального сайта [dotnet.microsoft.com/download/dotnet/9.0](https://dotnet.microsoft.com/download/dotnet/9.0) **или** установите через `winget`:
   ```powershell
   winget install --id Microsoft.DotNet.SDK.9 -e --source winget
   ```
2. Перезапустите PowerShell и убедитесь, что SDK установлен:
   ```powershell
   dotnet --version
   ```
   Вывод должен начинаться с `9.` (например, `9.0.xxx`).

### Шаг 2.3. Установка Visual Studio (C++ и CMake/Ninja)

Нативное ядро `EngineCore.dll` написано на C++ и собирается автоматически скриптом `scripts/build-enginecore.ps1` при сборке редактора. Для этого нужны инструменты Visual Studio.

1. Скачайте **Visual Studio Community** (бесплатная) или **Build Tools for Visual Studio** с [visualstudio.microsoft.com](https://visualstudio.microsoft.com/downloads/).
2. В окне **Visual Studio Installer** отметьте рабочую нагрузку (**Workload**):
   - **Разработка классических приложений на C++** (*Desktop development with C++*).
3. Справа в разделе **Сведения об установке** (*Installation details*) убедитесь, что отмечены:
   - **MSVC — средства сборки C++ для x64/x86** (*MSVC v143+ - VS C++ x64/x86 build tools*);
   - **Пакет SDK для Windows 10 или Windows 11** (*Windows 10/11 SDK*);
   - **Средства C++ CMake для Windows** (*C++ CMake tools for Windows* — в него же входит `ninja.exe`).
4. Нажмите **Установить** и дождитесь завершения.

> **Примечание:** Если вы ставите CMake отдельно с `cmake.org`, всё равно обязательно оставьте в Visual Studio компонент *C++ CMake tools for Windows*, так как скрипт сборки использует поставляемый с Visual Studio `ninja.exe`.

---

## 3. Скачивание проекта (клонирование)

Откройте PowerShell в папке, где вы хотите хранить проект (например, `D:\Projects`), и выполните:

```powershell
git clone https://github.com/SergDbIHI9/MyGameNovella.git
cd MyGameNovella
```

Если вы хотите переключиться на конкретную ветку (например, `0.9.1`):

```powershell
git checkout 0.9.1
```

---

## 4. Сборка и первый запуск редактора

### Шаг 4.1. Полная сборка (C# + нативный C++ движок)

Выполните из корневой папки `MyGameNovella`:

```powershell
dotnet build EngineEditor/EngineEditor.csproj
```

**Что происходит автоматически при этой команде:**
1. Восстанавливаются NuGet-пакеты (Avalonia, MoonSharp и др.).
2. Компилируется C# редактор `EngineEditor`.
3. MSBuild запускает `scripts/build-enginecore.ps1` с конфигурацией `Debug`.
4. Скрипт находит Visual Studio через `vswhere.exe`, активирует `VsDevCmd.bat` (`x64`), запускает `cmake` + `ninja` для `EngineCore/EngineCore.cpp` и собирает `EngineCore.dll`.
5. В папку вывода (`EngineEditor/bin/Debug/net9.0/`) автоматически копируются:
   - `EngineCore.dll`
   - `sfml-graphics-d-3.dll`, `sfml-window-d-3.dll`, `sfml-system-d-3.dll`, `sfml-audio-d-3.dll`
   - шрифт `arial.ttf` (из `C:\Windows\Fonts\arial.ttf`).

### Шаг 4.2. Запуск редактора

```powershell
dotnet run --project EngineEditor/EngineEditor.csproj
```

После запуска откроется окно редактора с демонстрационным графом из двух сцен.

### Шаг 4.3. Быстрая сборка только C#-части (опционально)

Если вы меняли только C#-код и `EngineCore.dll` уже лежит в `bin/`, можно пропустить пересборку C++:

```powershell
dotnet build EngineEditor/EngineEditor.csproj -p:EnableNativeEngineBuild=false
```

---

## 5. Запуск тестов

В решении есть проект модульных тестов `EngineEditor.Tests` (проверяет логику переходов, условия, переменные, валидацию проекта, сохранения, Lua-скрипты и миграцию файлов).

Для запуска тестов выполните:

```powershell
dotnet test EngineEditor.Tests/EngineEditor.Tests.csproj
```

Успешный результат покажет, что все тесты пройдены без ошибок и пропусков.

---

## 6. Быстрый старт: как создать и проверить новеллу

1. **Сохраните проект:** перед добавлением картинок и музыки нажмите **Сохранить** в верхней панели и сохраните файл, например `MyStory/game.novel`.
2. **Создайте узлы на графе:** перетащите из левой/верхней палитры нужные узлы на центральный холст:
   - **Dialogue** — реплика, фон, спрайт персонажа, музыка;
   - **Choice** — до 4 кнопок выбора;
   - **Condition** — ветвление по числовой переменной (`==`, `!=`, `>`, `<`, `>=`, `<=`);
   - **Action** — системная команда (`SetVar`, `PlaySound`, `Shake`, `Flash`, `FadeOut` и др.) и/или Lua-скрипт.
3. **Соедините узлы:** потяните мышью от выхода одного узла к другому, либо выберите узел и укажите имя целевой сцены в **Inspector** справа.
4. **Импортируйте ресурсы:** в **Inspector** нажмите кнопку импорта рядом с фоном, спрайтом, музыкой или звуковым эффектом — файл скопируется в папку `Assets` рядом с `.novel`, а в сцену запишется относительный путь.
5. **Запустите проверку (Preview):** выберите стартовую сцену в **Hierarchy** и нажмите **Запустить движок** в верхней панели.
   - Клик по окну раскрывает текст и переходит к следующей реплике.
   - Кнопка **Остановить** закрывает окно preview.

---

## 7. Запуск игры через отдельный Player

`EnginePlayer` запускает проект сразу в игровом окне без интерфейса редактора:

```powershell
dotnet run --project EnginePlayer/EnginePlayer.csproj -- --play "D:\Path\To\MyStory\game.novel"
```

Если аргумент не передавать, `EnginePlayer` попытается открыть файл `Content/game.novel` относительно своего каталога запуска.

---

## 8. Сборка и экспорт готовой игры (Release-пакет)

Чтобы передать игру другим пользователям на Windows x64 (у которых не установлен .NET SDK), используйте скрипт `scripts/publish-game.ps1`.

### Шаг 8.1. Соберите Release-версию нативного ядра

Соберите `EngineEditor` в конфигурации `Release` — это автоматически соберёт Release-версию `EngineCore.dll`:

```powershell
dotnet build EngineEditor/EngineEditor.csproj -c Release
```

### Шаг 8.2. Подготовьте папку с нативным Release-runtime

Соберите в одну временную папку (например, `.\release-native`) следующие файлы:
- `EngineCore\build\editor-msbuild-Release\EngineCore.dll`
- `EngineCore\SFML\bin\sfml-audio-3.dll`
- `EngineCore\SFML\bin\sfml-graphics-3.dll`
- `EngineCore\SFML\bin\sfml-system-3.dll`
- `EngineCore\SFML\bin\sfml-window-3.dll`

*(Важно: именно без суффикса `-d`, так как Release-сборка `EngineCore.dll` линкуется с Release-версиями SFML!)*

Пример команды в PowerShell для копирования этих файлов:

```powershell
New-Item -ItemType Directory -Force -Path .\release-native | Out-Null
Copy-Item .\EngineCore\build\editor-msbuild-Release\EngineCore.dll .\release-native\ -Force
Copy-Item .\EngineCore\SFML\bin\sfml-audio-3.dll .\release-native\ -Force
Copy-Item .\EngineCore\SFML\bin\sfml-graphics-3.dll .\release-native\ -Force
Copy-Item .\EngineCore\SFML\bin\sfml-system-3.dll .\release-native\ -Force
Copy-Item .\EngineCore\SFML\bin\sfml-window-3.dll .\release-native\ -Force
```

### Шаг 8.3. Запустите публикацию игры

Допустим, ваш проект и папка `Assets` лежат в `.\MyNovel\game.novel`:

```powershell
.\scripts\publish-game.ps1 `
  -ProjectFile ".\MyNovel\game.novel" `
  -ContentDirectory ".\MyNovel" `
  -NativeRuntimeDirectory ".\release-native" `
  -FontFile "$env:WINDIR\Fonts\arial.ttf" `
  -OutputDirectory ".\dist" `
  -GameName "MyNovel" `
  -NativeConfiguration Release
```

### Шаг 8.4. Проверьте результат

В папке `.\dist` появятся:
- `.\dist\MyNovel\` — готовая автономная папка с `EnginePlayer.exe`, `EngineCore.dll`, SFML DLL, шрифтом и вашей историей в `Content/`;
- `.\dist\MyNovel.zip` — архив для распространения.

---

## 9. Частые проблемы и их решение

### `Visual Studio C++ x64 build tools were not found`
- **Причина:** не установлена Visual Studio или отсутствует workload *Desktop development with C++* / компонент *MSVC x64/x86 build tools*.
- **Решение:** откройте **Visual Studio Installer** → **Изменить** → установите *Desktop development with C++* с MSVC x64.

### `CMake was not found` или `Visual Studio Ninja was not found`
- **Причина:** в Visual Studio не отмечен компонент *C++ CMake tools for Windows*.
- **Решение:** добавьте компонент *C++ CMake tools for Windows* через **Visual Studio Installer** (или установите CMake отдельно и добавьте в `PATH`, но Ninja берётся из Visual Studio).

### При запуске Preview пишет: `EngineCore.dll или её зависимости отсутствуют`
- **Причина:**
  1. Проект собирался с `-p:EnableNativeEngineBuild=false` до первой полной сборки.
  2. Рядом с `.exe`/`.dll` отсутствуют `sfml-*-3.dll` или перепутаны Debug (`-d-3.dll`) и Release (`-3.dll`) версии.
- **Решение:** выполните полную сборку без флага отключения:
  ```powershell
  dotnet build EngineEditor/EngineEditor.csproj
  ```

### В игровом окне не отображается текст / ошибка шрифта
- **Причина:** рядом с приложением отсутствует `arial.ttf` (и не найден системный шрифт Windows).
- **Решение:** убедитесь, что `arial.ttf` скопирован в каталог с `EngineEditor.dll` / `EnginePlayer.exe`.

### Ресурсы не загружаются или при сохранении выдаёт ошибку пути
- **Причина:** пути к картинкам/аудио указываются вне папки проекта или на несохранённый проект.
- **Решение:** сначала сохраните `.novel` в отдельную папку, затем импортируйте файлы кнопками импорта, чтобы они лежали в `Assets/` рядом с `.novel`.
