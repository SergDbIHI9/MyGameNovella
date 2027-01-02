using System;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;

namespace EngineEditor
{
    /// <summary>
    /// Статическая P/Invoke-обёртка над нативной C++ библиотекой <c>EngineCore</c> (<c>EngineCore.dll</c> / <c>libEngineCore.so</c>, SFML 3.1).
    /// Все строки передаются в кодировке UTF-8 (<see cref="UnmanagedType.LPUTF8Str"/>) с соглашением вызова <c>Cdecl</c>.
    /// </summary>
    public static class Engine
    {
        static Engine()
        {
            NativeLibrary.SetDllImportResolver(typeof(Engine).Assembly, ResolveEngineCore);
        }

        private static IntPtr ResolveEngineCore(string libraryName, Assembly assembly, DllImportSearchPath? searchPath)
        {
            if (string.Equals(libraryName, "EngineCore", StringComparison.Ordinal) && !OperatingSystem.IsWindows())
            {
                string fileName = OperatingSystem.IsMacOS() ? "libEngineCore.dylib" : "libEngineCore.so";
                string candidate = Path.Combine(AppContext.BaseDirectory, fileName);
                if (File.Exists(candidate) && NativeLibrary.TryLoad(candidate, out IntPtr localHandle))
                    return localHandle;
            }

            if (NativeLibrary.TryLoad(libraryName, assembly, searchPath, out IntPtr defaultHandle))
                return defaultHandle;

            return IntPtr.Zero;
        }
        // =====================================================================
        //  ЖИЗНЕННЫЙ ЦИКЛ ОКНА И РЕНДЕРА
        // =====================================================================

        /// <summary>
        /// Инициализирует окно SFML, загружает шрифт и сбрасывает состояние сессии.
        /// </summary>
        /// <param name="width">Ширина окна в пикселях (по умолчанию 1280).</param>
        /// <param name="height">Высота окна в пикселях (по умолчанию 720).</param>
        /// <param name="title">Заголовок окна в UTF-8.</param>
        /// <param name="basePath">Базовый путь к каталогу приложения для поиска шрифтов.</param>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void InitEngine(
            int width,
            int height,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string title,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string basePath);

        /// <summary>
        /// Выполняет один шаг игрового цикла: опрос событий, обновление анимаций/VFX и отрисовку кадра.
        /// Возвращает <c>false</c>, если пользователь закрыл окно.
        /// </summary>
        /// <param name="deltaTime">Время, прошедшее с предыдущего кадра (в секундах).</param>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        [return: MarshalAs(UnmanagedType.I1)]
        public static extern bool TickEngine(float deltaTime);

        /// <summary>
        /// Останавливает звук, закрывает окно SFML и освобождает нативные ресурсы (в C++ экспортировано как <c>ShutdownEngine</c>).
        /// </summary>
        [DllImport("EngineCore", EntryPoint = "ShutdownEngine", CallingConvention = CallingConvention.Cdecl)]
        public static extern void CloseEngine();

        /// <summary>
        /// Считывает накопленные нативные ошибки (например, отсутствующий файл ресурса) и очищает буфер.
        /// </summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern int GetLastErrorMessage([Out] byte[] buffer, int capacity);

        // =====================================================================
        //  СЦЕНА, ПЕРСОНАЖИ, ПОГОДА И ВИЗУАЛЬНЫЕ ЭФФЕКТЫ
        // =====================================================================

        /// <summary>
        /// Обновляет текущую сцену новеллы: фон (с плавным crossfade при смене), текст реплики,
        /// имя говорящего и основной спрайт персонажа с координатами.
        /// </summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void UpdateScene(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string bgName,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string text,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string charName,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string charSpriteName,
            float charX,
            float charY);

        /// <summary>
        /// Устанавливает второго персонажа на экране одновременно с основным, а также управляет
        /// лёгким затемнением неактивного собеседника для фокуса внимания игрока.
        /// </summary>
        /// <param name="spritePath">Путь к PNG-спрайту 2-го персонажа (пусто или null — убрать 2-го персонажа).</param>
        /// <param name="x">Координата X 2-го персонажа.</param>
        /// <param name="y">Координата Y 2-го персонажа.</param>
        /// <param name="primaryDimmed">Затемнять ли 1-го (основного) персонажа.</param>
        /// <param name="secondaryDimmed">Затемнять ли 2-го персонажа.</param>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetSecondaryCharacter(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? spritePath,
            float x,
            float y,
            [MarshalAs(UnmanagedType.I1)] bool primaryDimmed,
            [MarshalAs(UnmanagedType.I1)] bool secondaryDimmed);

        /// <summary>
        /// Включает атмосферный погодный эффект поверх сцены:
        /// <c>None</c>, <c>Rain</c> (дождь), <c>Fog</c> (туман), <c>Fireflies</c> (светлячки), <c>Shards</c> (осколки стекла).
        /// </summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetWeather([MarshalAs(UnmanagedType.LPUTF8Str)] string? weatherName);

        /// <summary>
        /// Показывает всплывающее уведомление-тост в правом верхнем углу экрана (например, автосохранение).
        /// </summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void ShowToast(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string title,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string subtitle,
            [MarshalAs(UnmanagedType.I1)] bool isGold);

        /// <summary>
        /// Запускает затухающую тряску игровой камеры (интерфейс остаётся неподвижным).
        /// </summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void ShakeScreen(float duration, float intensity = 10f);

        /// <summary>
        /// Выводит полноэкранную цветовую вспышку формата <c>#RRGGBB</c> с плавным затуханием.
        /// </summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void FlashScreen(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string hexColor,
            float duration = 0.5f);

        /// <summary>
        /// Задаёт анимацию появления основного персонажа (<c>None</c>, <c>FadeIn</c>, <c>SlideLeft</c>, <c>SlideRight</c>, <c>Bounce</c>).
        /// </summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetCharacterAnimation([MarshalAs(UnmanagedType.LPUTF8Str)] string animType);

        /// <summary>
        /// Устанавливает индивидуальные цвета диалогового окна и акцента для текущей сцены (для цветового кодирования миров).
        /// </summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetWindowColors(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? bgHex,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? accentHex);

        // =====================================================================
        //  2D ПИКСЕЛЬНЫЕ ГОЛОВОЛОМКИ (OMORI-STYLE EXPLORATION)
        // =====================================================================

        /// <summary>
        /// Делегат, вызываемый C++ ядром после завершения 2D-комнаты исследования.
        /// Передаёт количество найденных необязательных секретов и количество ошибок в порядке активации.
        /// </summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate void PuzzleCompletedCallback(int optionalFound, int mistakes);

        /// <summary>
        /// Регистрирует C# обработчик завершения 2D-головоломки.
        /// </summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void RegisterPuzzleCompletedCallback(PuzzleCompletedCallback callback);

        /// <summary>
        /// Переключает игровое окно в 2D пиксельный режим исследования/головоломки.
        /// </summary>
        /// <param name="presetOrConfig">Имя пресета (<c>yuna_room</c>, <c>misty_shrine</c>, <c>glass_labyrinth</c>) или текст кастомной карты.</param>
        /// <param name="title">Заголовок комнаты в верхней панели HUD.</param>
        /// <param name="accentHex">Акцентный цвет рамок (#RRGGBB) или пустая строка для цвета по умолчанию.</param>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void StartPuzzle2D(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string presetOrConfig,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string title,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? accentHex);

        /// <summary>
        /// Принудительно закрывает 2D-режим и возвращает окно в режим диалогов визуальной новеллы.
        /// </summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void StopPuzzle2D();

        // =====================================================================
        //  ГЛАВНОЕ МЕНЮ, НАСТРОЙКИ И ОТОБРАЖЕНИЕ
        // =====================================================================

        /// <summary>Показывает или скрывает Главное меню игры.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetMainMenuVisible([MarshalAs(UnmanagedType.I1)] bool visible);

        /// <summary>Показывает или скрывает экран настроек.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetSettingsVisible([MarshalAs(UnmanagedType.I1)] bool visible);

        /// <summary>Задаёт заголовок новеллы для Главного меню.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetGameTitle([MarshalAs(UnmanagedType.LPUTF8Str)] string? title);

        /// <summary>Полностью настраивает тексты и цветовую палитру Главного меню.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetMainMenuStyle(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? title,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? subtitle,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? footer,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? panelHex,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? accentHex,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? titleHex);

        /// <summary>Переключает оконный и полноэкранный режим.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetDisplayMode([MarshalAs(UnmanagedType.I1)] bool fullscreen);

        /// <summary>Задаёт размер шрифта диалогового текста (12..32 px).</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetFontSize(int size);

        /// <summary>Задаёт скорость постепенной печати текста (символов в секунду; 0 — мгновенно).</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetTextRevealSpeed(float charactersPerSecond);

        // =====================================================================
        //  ОБРАТНЫЕ ВЫЗОВЫ СОБЫТИЙ ВВОДА И UI
        // =====================================================================

        /// <summary>Делегат выбора варианта ответа (индекс 0..3).</summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate void ChoiceClickedCallback(int choiceIndex);

        /// <summary>Регистрирует обработчик нажатия кнопки выбора.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void RegisterChoiceCallback(ChoiceClickedCallback callback);

        /// <summary>Делегат клика по диалоговому окну для перехода к следующей сцене.</summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate void WindowClickedCallback();

        /// <summary>Регистрирует обработчик клика по диалоговому окну.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void RegisterClickCallback(WindowClickedCallback callback);

        /// <summary>Делегат горячих клавиш быстрого сохранения/загрузки (F5/F9).</summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate void HotkeyCallback(int hotkey);

        /// <summary>Регистрирует обработчик горячих клавиш.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void RegisterHotkeyCallback(HotkeyCallback callback);

        /// <summary>Делегат действий встроенного интерфейса (панель инструментов, меню, слоты, ссылки).</summary>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        public delegate void UiActionCallback(int action);

        /// <summary>Регистрирует обработчик UI-действий.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void RegisterUiActionCallback(UiActionCallback callback);

        /// <summary>Сообщает движку, была ли текущая сцена уже просмотрена и является ли она узлом выбора.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetPlaybackState(
            [MarshalAs(UnmanagedType.I1)] bool sceneSeen,
            [MarshalAs(UnmanagedType.I1)] bool isChoice);

        /// <summary>Передаёт битовую маску флагов UI (HideUI, Auto, Skip, History).</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetGameUiState(int state);

        /// <summary>Открывает или закрывает модальное окно слотов сохранения (0 — закрыто, 1 — сохранить, 2 — загрузить).</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetSaveMenuState(int mode);

        /// <summary>Заполняет описание конкретного слота сохранения (0..5) для отображения в окне слотов.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetSaveSlotInfo(
            int slotIndex,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string description,
            [MarshalAs(UnmanagedType.I1)] bool exists);

        /// <summary>Добавляет реплику в журнал истории диалогов.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void AddDialogueHistory(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string speaker,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string text);

        /// <summary>Обновляет до 4 кнопок выбора (null или пустая строка скрывают кнопку).</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void UpdateChoices(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? c1,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? c2,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? c3,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? c4);

        // =====================================================================
        //  БЛОКНОТ РАССЛЕДОВАНИЯ И ВНУТРИИГРОВЫЕ ДОСТИЖЕНИЯ
        // =====================================================================

        /// <summary>Добавляет новый факт в карточку персонажа в Блокноте и показывает уведомление.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void AddNotebookNote(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string characterName,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string factText);

        /// <summary>Перечёркивает красной линией ранее добавленный факт в карточке персонажа.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void CrossNotebookNote(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string characterName,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string factText);

        /// <summary>Полностью очищает Блокнот (вызывается при старте Новой игры или перед загрузкой слота).</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void ClearNotebook();

        /// <summary>Тихо восстанавливает запись Блокнота из слота сохранения (без показа тост-уведомления).</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void RestoreNotebookNote(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string characterName,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string factText,
            [MarshalAs(UnmanagedType.I1)] bool crossed);

        /// <summary>Открывает внутриигровое достижение и показывает золотое уведомление-тост.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void UnlockAchievement(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string id,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string title,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string description);

        /// <summary>Тихо загружает ранее открытое достижение с диска при запуске игры (без тоста).</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void LoadAchievementSilent(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string id,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string title,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string description);

        // =====================================================================
        //  АУДИОСИСТЕМА (МУЗЫКА И ЗВУКОВЫЕ ЭФФЕКТЫ)
        // =====================================================================

        /// <summary>Запускает зацикленную фоновую музыку (WAV / OGG / FLAC).</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void PlayMusic([MarshalAs(UnmanagedType.LPUTF8Str)] string trackName);

        /// <summary>Мгновенно останавливает фоновую музыку.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void StopMusic();

        /// <summary>Задаёт громкость фоновой музыки (0..100).</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetMusicVolume(float volume);

        /// <summary>Плавно снижает громкость фоновой музыки до нуля за указанное число секунд.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void StartMusicFadeOut(float durationSeconds);

        /// <summary>Воспроизводит однократный звуковой эффект (до 16 одновременных каналов).</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void PlaySound([MarshalAs(UnmanagedType.LPUTF8Str)] string soundPath);

        /// <summary>Останавливает все активные звуковые эффекты.</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void StopSounds();

        /// <summary>Задаёт громкость звуковых эффектов (0..100).</summary>
        [DllImport("EngineCore", CallingConvention = CallingConvention.Cdecl)]
        public static extern void SetSfxVolume(float volume);
    }
}
