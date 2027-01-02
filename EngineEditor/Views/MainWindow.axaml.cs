using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Input;
using Avalonia.Interactivity;
using System.Collections.Generic;
using System.Collections.Concurrent;
using System.Threading.Tasks;
using Avalonia.Threading;
using System;
using System.Collections.ObjectModel;
using System.Linq;
using Avalonia.Media;
using System.Threading;
using System.Globalization;
using System.Diagnostics;
using EngineEditor.Models;
using Avalonia.Platform.Storage;
using System.IO;
using System.Text;
using System.Text.Json;
using Avalonia.Media.Imaging;
using System.Runtime.InteropServices;

namespace EngineEditor.Views
{
    /// <summary>
    /// Главное окно визуального редактора новелл и хост-контроллер игрового runtime.
    /// Управляет графом сцен, инспектором, историей Undo/Redo, браузером ассетов,
    /// живой отладкой переменных и синхронизацией с нативным C++ потоком <c>EngineCore.dll</c>.
    /// </summary>
    public partial class MainWindow : Window
    {
        // Статические ссылки на делегаты коллбэков не дают сборщику мусора .NET (GC)
        // освободить их, пока нативные указатели на функции хранятся внутри EngineCore.dll.
        private static Engine.ChoiceClickedCallback? _choiceCallbackDelegate;
        private static Engine.WindowClickedCallback? _clickCallbackDelegate;
        private static Engine.HotkeyCallback? _hotkeyCallbackDelegate;
        private static Engine.UiActionCallback? _uiActionCallbackDelegate;
        // Делегат завершения 2D пиксельной головоломки (удерживается в статическом поле от сборки мусора GC).
        private static Engine.PuzzleCompletedCallback? _puzzleCompletedCallbackDelegate;

        /// <summary>Потокобезопасный словарь числовых переменных текущего прохождения.</summary>
        public ConcurrentDictionary<string, float> GameVariables = new();
        /// <summary>Коллекция строк «Имя = Значение» для живой панели отладки Variables (Live).</summary>
        public ObservableCollection<string> LiveVariables { get; } = new();
        // Множество ID уже просмотренных диалогов (используется режимом Skip).
        private readonly HashSet<string> _seenDialogueSceneIds = new(StringComparer.Ordinal);
        private volatile bool _isEngineRunning = false;
        // Очередь команд из UI-потока Avalonia, которые выполняются строго внутри потока SFML.
        private readonly ConcurrentQueue<Action> _runtimeActions = new();
        private readonly byte[] _nativeErrorBuffer = new byte[4096];
        private bool _nativeErrorApiSupported = true;
        private bool _nativeRevealApiSupported = true;
        private bool _nativeGameUiApiSupported = true;
        private bool _nativeEngineAvailable = true;
        private int _gameUiState;
        private bool _skipEnabled;
        private bool _skipHeld;

        public ObservableCollection<SceneModel> Scenes { get; set; } = new ObservableCollection<SceneModel>();
        public MainMenuSettings MainMenuSettings { get; } = new();
        public ObservableCollection<string> ProjectAssets { get; } = new();
        public ObservableCollection<string> ConsoleMessages { get; } = new();
        private readonly ObservableCollection<SceneModel> _filteredScenes = new();
        private readonly EditorUndoHistory<string> _undoHistory = new(100);
        private string? _inspectorEditSnapshot;
        private string? _dragStartSnapshot;
        private bool _restoringEditorState;
        private bool _applyingWorkspaceSettings;
        private Bitmap? _assetPreviewBitmap;
        private string? _selectedAudioPath;
        private IReadOnlyList<EditorAssetInfo> _allAssets = Array.Empty<EditorAssetInfo>();
        private const uint PlaySoundAsync = 0x0001;
        private const uint PlaySoundFilename = 0x00020000;

        [DllImport("winmm.dll", EntryPoint = "PlaySoundW", CharSet = CharSet.Unicode)]
        [return: MarshalAs(UnmanagedType.Bool)]
        private static extern bool PlayWaveFile(string? fileName, IntPtr module, uint flags);

        private readonly ScaleTransform _canvasScale = new ScaleTransform(1, 1);
        private readonly TranslateTransform _canvasPan = new TranslateTransform(0, 0);

        private double _zoom = 1.0;
        private bool _isPanningCanvas = false;
        private Point _lastPanPoint;

        private bool _isDraggingNode = false;
        private Point _dragOffset;
        private SceneModel? _draggedScene = null;
        private Control? _draggedContainer = null;

        private bool _isLinkingNodes = false;
        private SceneModel? _linkSourceScene = null;

        private bool _isDraggingFromPalette = false;
        private string? _pendingNodeType = null;
        private string? _currentProjectPath;
        private bool _isPlayerMode;
        private SceneModel? _activeRuntimeScene;
        private bool _suppressSelectionEngineUpdate;
        private Thread? _engineThread;
        private readonly List<NotebookNoteSaveEntry> _notebookNotes = new();
        private readonly List<AchievementSaveEntry> _unlockedAchievements = new();
        // Единое переиспользуемое окно диагностики в режиме плеера (не спамит десятками табличек и не блокирует выход).
        private Window? _activeDiagnosticDialog;
        private TextBlock? _activeDiagnosticText;
        private readonly List<string> _diagnosticLines = new();
        private string? _nativeEngineLoadError;

        private static string NativeCoreLibraryName =>
            OperatingSystem.IsWindows() ? "EngineCore.dll" : (OperatingSystem.IsMacOS() ? "libEngineCore.dylib" : "libEngineCore.so");

        /// <summary>Создаёт окно в обычном режиме визуального редактора.</summary>
        public MainWindow() : this(null)
        {
        }

        /// <summary>
        /// Инициализирует окно редактора или автономного плеера (если передан <paramref name="playProjectPath"/>).
        /// Настраивает трансформации холста графа, регистрирует коллбэки C++ ядра и загружает стартовые сцены.
        /// </summary>
        public MainWindow(string? playProjectPath)
        {
            _applyingWorkspaceSettings = true;
            InitializeComponent();
            DataContext = this;
            LoadWorkspaceSettings();
            InspectorTabs.AddHandler(InputElement.GotFocusEvent, OnInspectorGotFocus, RoutingStrategies.Bubble);
            InspectorTabs.AddHandler(InputElement.LostFocusEvent, OnInspectorLostFocus, RoutingStrategies.Bubble);

            var transformGroup = new TransformGroup();
            transformGroup.Children.Add(_canvasScale);
            transformGroup.Children.Add(_canvasPan);
            GraphCanvas.RenderTransform = transformGroup;

            InitEngineCallback();

            Scenes.Add(new SceneModel { Name = "Сцена 1: Старт", Text = "Текст первого диалога...", X = 50, Y = 100, HeaderColor = "#6478E8" });
            Scenes.Add(new SceneModel { Name = "Сцена 2: Выбор", Text = "Куда пойдем?", X = 400, Y = 250, HeaderColor = "#D7A541" });
            Scenes[0].Choices.Add(new ChoiceModel { Text = "Далее", TargetSceneName = Scenes[1].Name, TargetSceneId = Scenes[1].Id });

            ScenesListBox.ItemsSource = _filteredScenes;
            ScenesListBox.SelectedIndex = 0;
            RefreshFilteredScenes();

            UpdateConnectionLine();

            if (!string.IsNullOrWhiteSpace(playProjectPath))
            {
                try
                {
                    var document = ProjectFileService.LoadDocument(File.ReadAllText(playProjectPath, Encoding.UTF8));
                    MainMenuSettings.CopyFrom(document.MainMenu);
                    _currentProjectPath = Path.GetFullPath(playProjectPath);
                    _isPlayerMode = true;
                    Scenes.Clear();
                    foreach (var scene in document.Scenes)
                        Scenes.Add(scene);
                    _undoHistory.Clear();
                    UpdateUndoButtons();
                    RefreshFilteredScenes();

                    RefreshProjectAssets();
                    UpdateSelectedSceneDiagnostics();
                    ShowInTaskbar = false;
                    Opened += OnPlayerWindowOpened;
                    SetProjectStatus($"Запуск игры: {_currentProjectPath}", isError: false);
                }

                catch (Exception ex)
                {
                    SetProjectStatus($"Не удалось открыть игру «{playProjectPath}»: {ex.Message}", isError: true);
                }
            }
        }

        /// <summary>
        /// Восстанавливает сохранённую раскладку окна и панелей с учётом DPI-масштабирования монитора.
        /// </summary>
        private void LoadWorkspaceSettings()
        {
            var settings = EditorWorkspaceSettings.Load(onError: message =>
                SetProjectStatus($"Не удалось прочитать раскладку редактора; применены значения по умолчанию: {message}", isError: true));
            _applyingWorkspaceSettings = true;
            var savedPosition = settings.PositionX != int.MinValue && settings.PositionY != int.MinValue
                ? new PixelPoint(settings.PositionX, settings.PositionY)
                : (PixelPoint?)null;
            var screen = (savedPosition.HasValue
                ? Screens.All.FirstOrDefault(candidate => candidate.Bounds.Contains(savedPosition.Value))
                : null) ?? Screens.Primary ?? Screens.All.FirstOrDefault();
            if (screen is not null)
            {
                double scale = screen.Scaling;
                double availableWidth = Math.Max(1, screen.WorkingArea.Width / scale);
                double availableHeight = Math.Max(1, screen.WorkingArea.Height / scale);
                settings.ClampToAvailableSize(availableWidth, availableHeight);
                MinWidth = Math.Min(1120, availableWidth);
                MinHeight = Math.Min(720, availableHeight);
            }
            Width = settings.WindowWidth;
            Height = settings.WindowHeight;
            WorkspaceGrid.ColumnDefinitions[0].Width = new GridLength(settings.HierarchyWidth);
            WorkspaceGrid.ColumnDefinitions[4].Width = new GridLength(settings.InspectorWidth);
            WorkspaceGrid.RowDefinitions[3].Height = new GridLength(settings.BottomHeight);
            if (screen is not null && savedPosition.HasValue)
            {
                double scale = screen.Scaling;
                int maxX = screen.WorkingArea.Right - (int)Math.Ceiling(Width * scale);
                int maxY = screen.WorkingArea.Bottom - (int)Math.Ceiling(Height * scale);
                Position = new PixelPoint(
                    Math.Clamp(savedPosition.Value.X, screen.WorkingArea.X, Math.Max(screen.WorkingArea.X, maxX)),
                    Math.Clamp(savedPosition.Value.Y, screen.WorkingArea.Y, Math.Max(screen.WorkingArea.Y, maxY)));
            }
            InspectorTabs.SelectedIndex = settings.InspectorTab;
            BottomTabs.SelectedIndex = settings.BottomTab;
            _applyingWorkspaceSettings = false;
        }

        /// <summary>Сохраняет текущие размеры окна, ширину боковых панелей и выбранные вкладки на диск.</summary>
        private void SaveWorkspaceSettings()
        {
            if (_applyingWorkspaceSettings || WorkspaceGrid is null || InspectorTabs is null
                || BottomTabs is null || WindowState != WindowState.Normal)
                return;
            try
            {
                var settings = new EditorWorkspaceSettings
                {
                    WindowWidth = Width,
                    WindowHeight = Height,
                    PositionX = Position.X,
                    PositionY = Position.Y,
                    HierarchyWidth = WorkspaceGrid.ColumnDefinitions[0].ActualWidth,
                    InspectorWidth = WorkspaceGrid.ColumnDefinitions[4].ActualWidth,
                    BottomHeight = WorkspaceGrid.RowDefinitions[3].ActualHeight,
                    InspectorTab = InspectorTabs.SelectedIndex,
                    BottomTab = BottomTabs.SelectedIndex
                };
                if (!settings.IsValid())
                    return;
                settings.Save();
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or InvalidOperationException)
            {
                SetProjectStatus($"Не удалось сохранить раскладку редактора: {ex.Message}", isError: true);
            }
        }

        /// <summary>Сохраняет раскладку после перетаскивания разделителя панелей.</summary>
        private void OnWorkspaceSplitterDragCompleted(object? sender, VectorEventArgs e) => SaveWorkspaceSettings();

        /// <summary>Сохраняет активную вкладку инспектора или нижней панели при переключении.</summary>
        private void OnWorkspaceTabChanged(object? sender, SelectionChangedEventArgs e)
        {
            if (!_applyingWorkspaceSettings)
                SaveWorkspaceSettings();
        }

        /// <summary>
        /// В режиме <c>--play</c> скрывает окно редактора и сразу запускает нативное игровое окно SFML.
        /// </summary>
        private void OnPlayerWindowOpened(object? sender, EventArgs e)
        {
            if (!_nativeEngineAvailable)
            {
                string details = string.IsNullOrWhiteSpace(_nativeEngineLoadError) ? "" : $"{Environment.NewLine}{_nativeEngineLoadError}";
                ShowPlayerError($"Игра загружена, но запуск недоступен: рядом с приложением отсутствует {NativeCoreLibraryName} или её системные зависимости.{details}");
                return;
            }
            Hide();
            Dispatcher.UIThread.Post(() =>
            {
                if (ScenesListBox.SelectedItem is null)
                    ScenesListBox.SelectedIndex = 0;
                OnStartEngineClick(this, new RoutedEventArgs());
            });
        }

        /// <summary>
        /// Регистрирует все C# обработчики событий (клики, выборы, горячие клавиши, UI, 2D-головоломки)
        /// внутри нативной библиотеки <c>EngineCore.dll</c>. При отсутствии DLL переводит редактор в автономный режим.
        /// </summary>
        public void InitEngineCallback()
        {
            try
            {
                if (_choiceCallbackDelegate == null)
                {
                    _choiceCallbackDelegate = OnChoiceClicked;
                    Engine.RegisterChoiceCallback(_choiceCallbackDelegate);
                }

                if (_clickCallbackDelegate == null)
                {
                    _clickCallbackDelegate = OnEngineWindowClicked;
                    Engine.RegisterClickCallback(_clickCallbackDelegate);
                }
            }
            catch (Exception ex) when (ex is DllNotFoundException or BadImageFormatException)
            {
                _nativeEngineAvailable = false;
                _nativeEngineLoadError = ex.Message;
                SetProjectStatus($"Нативный preview отключён: {NativeCoreLibraryName} или её зависимости недоступны. Редактор проектов продолжит работу. {ex.Message}", isError: true);
                return;
            }

            if (_hotkeyCallbackDelegate == null)
            {
                _hotkeyCallbackDelegate = OnGameHotkey;
                try
                {
                    Engine.RegisterHotkeyCallback(_hotkeyCallbackDelegate);
                }
                catch (EntryPointNotFoundException)
                {
                    SetProjectStatus("EngineCore.dll устарела: горячие клавиши сохранения недоступны. Пересоберите нативное ядро.", isError: true);
                }
            }

            if (_uiActionCallbackDelegate == null)
            {
                _uiActionCallbackDelegate = OnGameUiAction;
                try
                {
                    Engine.RegisterUiActionCallback(_uiActionCallbackDelegate);
                }
                catch (EntryPointNotFoundException)
                {
                    _nativeGameUiApiSupported = false;
                    SetProjectStatus("EngineCore.dll устарела: меню игры недоступно. Пересоберите нативное ядро.", isError: true);
                }
            }

            if (_puzzleCompletedCallbackDelegate == null)
            {
                _puzzleCompletedCallbackDelegate = OnPuzzleCompleted;
                try
                {
                    Engine.RegisterPuzzleCompletedCallback(_puzzleCompletedCallbackDelegate);
                }
                catch (EntryPointNotFoundException)
                {
                    SetProjectStatus("EngineCore.dll устарела: режим 2D-головоломок недоступен. Пересоберите нативное ядро.", isError: true);
                }
            }
        }

        /// <summary>
        /// Вызывается из C++ потока после завершения 2D-комнаты исследования.
        /// Сохраняет число найденных секретов в целевую переменную и переводит историю к следующему узлу.
        /// </summary>
        private void OnPuzzleCompleted(int optionalFound, int mistakes)
        {
            Dispatcher.UIThread.Post(() =>
            {
                if (GetActiveRuntimeScene() is not SceneModel { NodeType: "Exploration" } currentScene)
                    return;

                if (!string.IsNullOrWhiteSpace(currentScene.PuzzleSecretVar) && optionalFound > 0)
                {
                    GameVariables[currentScene.PuzzleSecretVar.Trim()] = optionalFound;
                }
                RefreshLiveVariables();

                try
                {
                    var nextScene = FindReferencedScene(currentScene.TargetSceneId, currentScene.TargetSceneName);
                    if (nextScene is not null)
                    {
                        NavigateToScene(nextScene);
                    }
                    else
                    {
                        SetProjectStatus($"2D-головоломка «{currentScene.Name}» завершена (секретов: {optionalFound}, ошибок: {mistakes}), но следующий переход не задан.", isError: false);
                    }
                }
                catch (InvalidOperationException ex)
                {
                    SetProjectStatus($"Ошибка перехода после 2D-головоломки: {ex.Message}", isError: true);
                }
            });
        }

        /// <summary>Обновляет отображаемый список переменных на вкладке Variables (Live).</summary>
        private void RefreshLiveVariables()
        {
            if (LiveVariables is null)
                return;
            LiveVariables.Clear();
            foreach (var pair in GameVariables.OrderBy(kv => kv.Key, StringComparer.Ordinal))
                LiveVariables.Add($"{pair.Key} = {pair.Value.ToString(CultureInfo.InvariantCulture)}");
            if (LiveVariables.Count == 0)
                LiveVariables.Add("(Переменных пока нет — появятся при SetVar или вводе выше)");
        }

        /// <summary>Обработчик кнопки «Обновить» на панели Variables (Live).</summary>
        private void OnRefreshLiveVariablesClick(object? sender, RoutedEventArgs e) => RefreshLiveVariables();

        /// <summary>Позволяет разработчику или тестеру изменить переменную прямо во время игры.</summary>
        private void OnSetLiveVariableClick(object? sender, RoutedEventArgs e)
        {
            string name = (LiveVarNameBox?.Text ?? "").Trim();
            string rawVal = (LiveVarValueBox?.Text ?? "").Trim();
            if (string.IsNullOrWhiteSpace(name))
            {
                SetProjectStatus("Введите имя переменной.", isError: true);
                return;
            }
            if (!float.TryParse(rawVal, NumberStyles.Float, CultureInfo.InvariantCulture, out float parsed) || !float.IsFinite(parsed))
            {
                SetProjectStatus("Значение переменной должно быть конечным числом.", isError: true);
                return;
            }
            GameVariables[name] = parsed;
            RefreshLiveVariables();
            SetProjectStatus($"Live-переменная установлена: {name} = {parsed.ToString(CultureInfo.InvariantCulture)}", isError: false);
        }

        /// <summary>Вставляет выбранный в конструкторе шаблон системной команды в текущий узел Action.</summary>
        private void OnInsertCommandTemplateClick(object? sender, RoutedEventArgs e)
        {
            if (ScenesListBox.SelectedItem is not SceneModel { NodeType: "Action" } scene)
                return;
            if (CommandTemplateBox?.SelectedItem is ComboBoxItem { Content: string template })
            {
                scene.SystemCommand = template;
                SetProjectStatus($"Вставлен шаблон команды: {template}", isError: false);
            }
        }

        /// <summary>Обрабатывает быстрые клавиши сохранения (100..105 = F5) и загрузки (200..205 = F9) из C++ окна.</summary>
        private void OnGameHotkey(int hotkey)
        {
            Dispatcher.UIThread.Post(() =>
            {
                if (hotkey is >= 100 and < 100 + GameSaveService.SlotCount)
                    SaveGameProgress(hotkey - 100);
                else if (hotkey is >= 200 and < 200 + GameSaveService.SlotCount)
                    LoadGameProgress(hotkey - 200);
            });
        }

        /// <summary>
        /// Диспетчер всех действий встроенного UI игрового окна (панель инструментов, Главное меню,
        /// слоты сохранения/загрузки и ссылки поддержки авторов).
        /// </summary>
        private void OnGameUiAction(int action)
        {
            Dispatcher.UIThread.Post(() =>
            {
                switch (action)
                {
                    case 0:
                        ShowSaveSlots();
                        break;
                    case 1:
                        ShowLoadSlots();
                        break;
                    case 2:
                        ToggleGameUiState(8);
                        break;
                    case 3:
                        ToggleGameUiState(2);
                        break;
                    case 4:
                        ToggleGameUiState(1);
                        break;
                    case 5:
                        _skipEnabled = !_skipEnabled;
                        UpdateNativeGameUiState();
                        break;
                    case 6:
                        _skipHeld = true;
                        UpdateNativeGameUiState();
                        break;
                    case 7:
                        _skipHeld = false;
                        UpdateNativeGameUiState();
                        break;
                    case 8:
                        QueueRuntimeAction(() => Engine.SetSaveMenuState(0));
                        break;
                    case 9:
                        // Main menu opened from in-game toolbar or ESC
                        break;
                    case 10:
                        StartNewGameFromMenu();
                        break;
                    case 11:
                        QueueRuntimeAction(() => TrySetMainMenuVisible(false));
                        break;
                    case 12:
                        ShowLoadSlots();
                        break;
                    case 13:
                        _isEngineRunning = false;
                        break;
                    case 971:
                        OpenExternalUrl("https://boosty.to/mygamenovella");
                        break;
                    case 972:
                        OpenExternalUrl("https://www.donationalerts.com/r/mygamenovella");
                        break;
                    default:
                        if (action is >= 100 and < 100 + GameSaveService.SlotCount)
                            SaveGameProgress(action - 100);
                        else if (action is >= 200 and < 200 + GameSaveService.SlotCount)
                            LoadGameProgress(action - 200);
                        break;
                }
            });
        }

        /// <summary>Инвертирует указанный битовый флаг состояния UI (HideUI=1, Auto=2, Skip=4, History=8).</summary>
        private void ToggleGameUiState(int flag)
        {
            _gameUiState ^= flag;
            UpdateNativeGameUiState();
        }

        /// <summary>Синхронизирует итоговую битовую маску флагов UI (с учётом удержания Space для Skip) с C++ ядром.</summary>
        private void UpdateNativeGameUiState()
        {
            int state = _gameUiState;
            if (_skipEnabled || _skipHeld)
                state |= 4;
            else
                state &= ~4;

            if (_nativeGameUiApiSupported)
                QueueRuntimeAction(() => Engine.SetGameUiState(state));
        }

        /// <summary>Открывает в игровом окне меню выбора слота для сохранения прогресса.</summary>
        private void ShowSaveSlots()
        {
            ShowSaveSlotDialog(isSaving: true);
        }

        /// <summary>Открывает в игровом окне меню выбора слота для загрузки прогресса.</summary>
        private void ShowLoadSlots()
        {
            ShowSaveSlotDialog(isSaving: false);
        }

        /// <summary>Считывает метаданные всех 6 слотов с диска и передаёт их в нативное окно сохранений.</summary>
        private void ShowSaveSlotDialog(bool isSaving)
        {
            if (_currentProjectPath is null)
            {
                ShowRuntimeDiagnostic("Слоты сохранения доступны после открытия игрового проекта.");
                return;
            }

            var slotDescriptions = new (string Description, bool Exists)[GameSaveService.SlotCount];
            for (int slotIndex = 0; slotIndex < GameSaveService.SlotCount; slotIndex++)
            {
                string slotPath = GameSaveService.GetSlotSavePath(_currentProjectPath, slotIndex);
                string description = isSaving ? "Пустой слот — нажмите, чтобы сохранить здесь." : "Пустой слот.";
                bool exists = false;

                if (File.Exists(slotPath))
                {
                    try
                    {
                        GameSaveData saved = GameSaveService.Load(slotPath, Scenes);
                        SceneModel savedScene = Scenes.Single(scene => scene.Id == saved.SceneId);
                        string savedAt = saved.SavedAtUtc == default
                            ? File.GetLastWriteTime(slotPath).ToString("g")
                            : saved.SavedAtUtc.LocalDateTime.ToString("g");
                        description = $"{savedScene.Name}  |  {savedAt}";
                        exists = true;
                    }
                    catch (Exception ex) when (ex is IOException or InvalidDataException
                        or UnauthorizedAccessException or ArgumentException or InvalidOperationException)
                    {
                        description = $"Слот повреждён или не подходит этому проекту: {ex.Message}";
                        exists = true;
                    }
                }

                slotDescriptions[slotIndex] = (description, exists);
            }

            int mode = isSaving ? 1 : 2;
            QueueRuntimeAction(() =>
            {
                for (int slotIndex = 0; slotIndex < slotDescriptions.Length; slotIndex++)
                {
                    var slot = slotDescriptions[slotIndex];
                    Engine.SetSaveSlotInfo(slotIndex, slot.Description, slot.Exists);
                }
                Engine.SetSaveMenuState(mode);
            });
        }

        /// <summary>Возвращает текущую сцену: активную runtime-сцену во время игры или выделенную в редакторе.</summary>
        private SceneModel? GetActiveRuntimeScene() =>
            _isEngineRunning ? (_activeRuntimeScene ?? ScenesListBox.SelectedItem as SceneModel) : ScenesListBox.SelectedItem as SceneModel;

        /// <summary>Открывает внешний URL (Boosty / DonationAlerts) в системном браузере.</summary>
        private static void OpenExternalUrl(string url)
        {
            try
            {
                Process.Start(new ProcessStartInfo(url) { UseShellExecute = true });
            }
            catch (Exception ex)
            {
                Console.WriteLine($"Не удалось открыть ссылку {url}: {ex.Message}");
            }
        }

        /// <summary>
        /// Сохраняет текущую сцену, переменные, историю просмотров и Блокнот в указанный слот (<c>0..5</c>).
        /// При <paramref name="isAutoSave"/> показывает ненавязчивый тост «АВТОСОХРАНЕНИЕ».
        /// </summary>
        private void SaveGameProgress(int slotIndex, bool isAutoSave = false)
        {
            if (_currentProjectPath is null || GetActiveRuntimeScene() is not SceneModel scene)
            {
                if (!isAutoSave)
                    ShowRuntimeDiagnostic("Невозможно сохранить игру: сначала откройте проект и выберите сцену.");
                return;
            }

            try
            {
                string savePath = GameSaveService.GetSlotSavePath(_currentProjectPath, slotIndex);
                GameSaveService.Save(savePath, scene.Id, GameVariables, _seenDialogueSceneIds, _notebookNotes);
                if (isAutoSave)
                {
                    QueueRuntimeAction(() => TryShowToast("АВТОСОХРАНЕНИЕ", $"Прогресс сохранён (Слот {slotIndex + 1})", false));
                }
                else
                {
                    QueueRuntimeAction(() => Engine.SetSaveMenuState(0));
                    SetProjectStatus($"Игра сохранена в слот {slotIndex + 1}: {savePath}", isError: false);
                }
            }
            catch (Exception ex)
            {
                if (!isAutoSave)
                    ShowRuntimeDiagnostic($"Не удалось сохранить игру: {ex.Message}");
            }
        }

        /// <summary>
        /// Загружает прогресс из слота <paramref name="slotIndex"/>: восстанавливает переменные,
        /// список прочитанных сцен, записи Блокнота (с красным зачёркиванием) и переходит на сохранённый узел.
        /// </summary>
        private bool LoadGameProgress(int slotIndex)
        {
            if (_currentProjectPath is null)
            {
                ShowRuntimeDiagnostic("Невозможно загрузить игру: проект не открыт.");
                return false;
            }

            try
            {
                string savePath = GameSaveService.GetSlotSavePath(_currentProjectPath, slotIndex);
                GameSaveData save = GameSaveService.Load(savePath, Scenes);
                GameVariables.Clear();
                foreach (var (name, value) in save.Variables)
                    GameVariables[name] = value;
                _seenDialogueSceneIds.Clear();
                foreach (string sceneId in save.SeenSceneIds)
                    _seenDialogueSceneIds.Add(sceneId);

                _notebookNotes.Clear();
                var restoredNotes = new List<NotebookNoteSaveEntry>();
                foreach (var note in save.NotebookNotes)
                {
                    var copy = new NotebookNoteSaveEntry
                    {
                        Character = note.Character,
                        Text = note.Text,
                        Crossed = note.Crossed
                    };
                    _notebookNotes.Add(copy);
                    restoredNotes.Add(copy);
                }

                QueueRuntimeAction(() =>
                {
                    Engine.ClearNotebook();
                    foreach (var note in restoredNotes)
                        Engine.RestoreNotebookNote(note.Character, note.Text, note.Crossed);
                });

                SceneModel savedScene = Scenes.Single(scene => scene.Id == save.SceneId);
                NavigateToScene(savedScene);
                QueueRuntimeAction(() =>
                {
                    Engine.SetSaveMenuState(0);
                    TrySetMainMenuVisible(false);
                });
                SetProjectStatus($"Слот {slotIndex + 1} загружен.", isError: false);
                return true;
            }
            catch (Exception ex) when (ex is IOException or InvalidDataException
                or UnauthorizedAccessException or ArgumentException or InvalidOperationException)
            {
                ShowRuntimeDiagnostic($"Не удалось загрузить сохранение: {ex.Message}");
                return false;
            }
        }

        /// <summary>
        /// Масштабирует холст графа колёсиком мыши относительно точки курсора (диапазон 20%..300%).
        /// </summary>
        private void OnCanvasPointerWheelChanged(object? sender, PointerWheelEventArgs e)
        {
            if (sender is Border border)
            {
                var pointerPos = e.GetPosition(border);

                double zoomDelta = e.Delta.Y > 0 ? 1.1 : 0.9;
                double newZoom = Math.Clamp(_zoom * zoomDelta, 0.2, 3.0);
                double actualZoomDelta = newZoom / _zoom;
                _zoom = newZoom;

                _canvasScale.ScaleX = _zoom;
                _canvasScale.ScaleY = _zoom;

                // Смещаем панораму так, чтобы точка под курсором оставалась на месте при зуме.
                _canvasPan.X = pointerPos.X - (pointerPos.X - _canvasPan.X) * actualZoomDelta;
                _canvasPan.Y = pointerPos.Y - (pointerPos.Y - _canvasPan.Y) * actualZoomDelta;
            }
        }

        /// <summary>Обновляет фильтр иерархии сцен при вводе поискового запроса.</summary>
        private void OnSceneSearchChanged(object? sender, TextChangedEventArgs e)
        {
            RefreshFilteredScenes();
        }

        /// <summary>Перестраивает отфильтрованный список сцен в левой панели, сохраняя текущее выделение.</summary>
        private void RefreshFilteredScenes()
        {
            string query = SceneSearchBox?.Text?.Trim() ?? "";
            string? selectedId = (ScenesListBox?.SelectedItem as SceneModel)?.Id;
            _filteredScenes.Clear();
            foreach (var scene in Scenes.Where(scene => EditorSceneSearch.Matches(scene, query)))
                _filteredScenes.Add(scene);

            if (ScenesListBox is null)
                return;
            if (selectedId is not null)
                ScenesListBox.SelectedItem = _filteredScenes.FirstOrDefault(scene => scene.Id == selectedId);
            if (ScenesListBox.SelectedItem is null && _filteredScenes.Count > 0)
                ScenesListBox.SelectedIndex = 0;
        }

        /// <summary>Запускает валидатор проекта и выводит диагностику, относящуюся к выбранной сцене.</summary>
        private void UpdateSelectedSceneDiagnostics()
        {
            if (ScenesListBox?.SelectedItem is not SceneModel selected)
                return;

            selected.SelectedSceneDiagnostics.Clear();
            var diagnostics = StoryProjectValidator.Validate(Scenes, GetProjectAssetDirectory());
            foreach (var diagnostic in diagnostics.Where(item =>
                         item.Message.Contains($"«{selected.Name}»", StringComparison.Ordinal)
                         || item.Message.Contains($"'{selected.Name}'", StringComparison.Ordinal)))
                selected.SelectedSceneDiagnostics.Add(
                    $"{(diagnostic.Severity == StoryDiagnosticSeverity.Error ? "ОШИБКА" : "ПРЕДУПРЕЖДЕНИЕ")}: {diagnostic.Message}");
        }

        /// <summary>Сериализует текущее состояние всех узлов графа в JSON-снимок для стека Undo/Redo.</summary>
        private string CaptureSceneSnapshot() => JsonSerializer.Serialize(Scenes);

        /// <summary>Записывает снимок в историю отмены, если граф реально изменился после действия.</summary>
        private void RecordUndoSnapshot(string snapshot)
        {
            if (!_restoringEditorState && !string.Equals(snapshot, CaptureSceneSnapshot(), StringComparison.Ordinal))
            {
                _undoHistory.Record(snapshot);
                UpdateUndoButtons();
            }
        }

        /// <summary>Синхронизирует доступность кнопок Undo и Redo на верхней панели инструментов.</summary>
        private void UpdateUndoButtons()
        {
            if (UndoButton is not null)
                UndoButton.IsEnabled = _undoHistory.CanUndo;
            if (RedoButton is not null)
                RedoButton.IsEnabled = _undoHistory.CanRedo;
        }

        /// <summary>Фиксирует снимок графа в момент входа фокуса в текстовое поле Инспектора.</summary>
        private void OnInspectorGotFocus(object? sender, RoutedEventArgs e)
        {
            if (e.Source is TextBox && _inspectorEditSnapshot is null)
                _inspectorEditSnapshot = CaptureSceneSnapshot();
        }

        /// <summary>Сохраняет шаг в Undo и обновляет граф/диагностику после завершения редактирования поля.</summary>
        private void OnInspectorLostFocus(object? sender, RoutedEventArgs e)
        {
            if (e.Source is not TextBox || _inspectorEditSnapshot is null)
                return;
            RecordUndoSnapshot(_inspectorEditSnapshot);
            _inspectorEditSnapshot = null;
            RefreshFilteredScenes();
            UpdateConnectionLine();
            UpdateSelectedSceneDiagnostics();
        }

        /// <summary>Обработчик кнопки Undo.</summary>
        private void OnUndoClick(object? sender, RoutedEventArgs e) => Undo();
        /// <summary>Обработчик кнопки Redo.</summary>
        private void OnRedoClick(object? sender, RoutedEventArgs e) => Redo();

        /// <summary>Отменяет последнее изменение графа сцен.</summary>
        private void Undo()
        {
            string current = CaptureSceneSnapshot();
            if (_undoHistory.TryUndo(current, out string previous))
            {
                RestoreSceneSnapshot(previous);
                UpdateUndoButtons();
            }
        }

        /// <summary>Повторяет ранее отменённое изменение графа сцен.</summary>
        private void Redo()
        {
            string current = CaptureSceneSnapshot();
            if (_undoHistory.TryRedo(current, out string next))
            {
                RestoreSceneSnapshot(next);
                UpdateUndoButtons();
            }
        }

        /// <summary>Восстанавливает коллекцию сцен из JSON-снимка Undo/Redo, сохраняя выделенный узел.</summary>
        private void RestoreSceneSnapshot(string snapshot)
        {
            try
            {
                var restored = JsonSerializer.Deserialize<ObservableCollection<SceneModel>>(snapshot)
                    ?? throw new InvalidDataException("Снимок сцены пуст.");
                _restoringEditorState = true;
                string? selectedId = (ScenesListBox.SelectedItem as SceneModel)?.Id;
                Scenes.Clear();
                foreach (var scene in restored)
                    Scenes.Add(scene);
                RefreshReferenceNames();
                RefreshFilteredScenes();
                ScenesListBox.SelectedItem = Scenes.FirstOrDefault(scene => scene.Id == selectedId)
                    ?? _filteredScenes.FirstOrDefault();
                UpdateConnectionLine();
                UpdateSelectedSceneDiagnostics();
            }
            catch (Exception ex) when (ex is JsonException or InvalidDataException)
            {
                SetProjectStatus($"Не удалось восстановить историю изменений: {ex.Message}", isError: true);
                _undoHistory.Clear();
                UpdateUndoButtons();
            }
            finally
            {
                _restoringEditorState = false;
            }
        }

        /// <summary>Обрабатывает глобальные горячие клавиши редактора (<c>Ctrl+Z</c> / <c>Ctrl+Y</c> вне текстовых полей).</summary>
        protected override void OnKeyDown(KeyEventArgs e)
        {
            if (e.KeyModifiers.HasFlag(KeyModifiers.Control) && e.Key == Key.Z)
            {
                if (e.Source is not TextBox)
                {
                    Undo();
                    e.Handled = true;
                }
            }
            else if (e.KeyModifiers.HasFlag(KeyModifiers.Control) && e.Key == Key.Y)
            {
                if (e.Source is not TextBox)
                {
                    Redo();
                    e.Handled = true;
                }
            }
            base.OnKeyDown(e);
        }

        /// <summary>Запускает панорамирование холста графа при нажатии средней кнопки мыши.</summary>
        protected override void OnPointerPressed(PointerPressedEventArgs e)
        {
            base.OnPointerPressed(e);

            if (e.GetCurrentPoint(this).Properties.IsMiddleButtonPressed)
            {
                _isPanningCanvas = true;
                _lastPanPoint = e.GetPosition(this);
                Cursor = new Cursor(StandardCursorType.SizeAll);
                e.Handled = true;
            }
        }

        /// <summary>Начинает перетаскивание нового узла выбранного типа из палитры на холст.</summary>
        private void OnPaletteItemPointerPressed(object? sender, PointerPressedEventArgs e)
        {
            if (sender is Border border && border.Tag is string nodeType
                && e.GetCurrentPoint(border).Properties.IsLeftButtonPressed)
            {
                _isDraggingFromPalette = true;
                _pendingNodeType = nodeType;
                e.Pointer.Capture(border);
                e.Handled = true;
            }
        }

        /// <summary>Начинает перетаскивание существующей карточки узла по холсту графа.</summary>
        private void OnNodePointerPressed(object? sender, PointerPressedEventArgs e)
        {
            if (sender is Border border && border.DataContext is SceneModel scene
                && e.GetCurrentPoint(border).Properties.IsLeftButtonPressed)
            {
                _isDraggingNode = true;
                _draggedScene = scene;
                _draggedContainer = NodesItemsControl.ContainerFromItem(scene);
                _dragStartSnapshot = CaptureSceneSnapshot();

                var pos = e.GetPosition(GraphCanvas);
                _dragOffset = new Point(pos.X - scene.X, pos.Y - scene.Y);

                e.Pointer.Capture(border);
                e.Handled = true;
            }
        }

        /// <summary>Начинает протягивание новой соединительной линии перехода от выходного порта узла.</summary>
        private void OnConnectorPointerPressed(object? sender, PointerPressedEventArgs e)
        {
            if (sender is Control ctrl && ctrl.DataContext is SceneModel scene
                && e.GetCurrentPoint(ctrl).Properties.IsLeftButtonPressed)
            {
                _isLinkingNodes = true;
                _linkSourceScene = scene;

                e.Pointer.Capture(ctrl);
                e.Handled = true;
            }
        }

        /// <summary>Обрабатывает движение мыши: панорамирование, спавн из палитры, перетаскивание узла и предпросмотр связи.</summary>
        protected override void OnPointerMoved(PointerEventArgs e)
        {
            base.OnPointerMoved(e);

            if (_isPanningCanvas)
            {
                var currentPos = e.GetPosition(this);
                _canvasPan.X += currentPos.X - _lastPanPoint.X;
                _canvasPan.Y += currentPos.Y - _lastPanPoint.Y;
                _lastPanPoint = currentPos;
                return;
            }

            if (_isDraggingFromPalette && _pendingNodeType != null)
            {
                var pos = e.GetPosition(GraphCanvas);

                var newScene = new SceneModel { X = pos.X - 120, Y = pos.Y - 20 };
                ConfigureNewNode(newScene, _pendingNodeType);

                _dragStartSnapshot = CaptureSceneSnapshot();
                Scenes.Add(newScene);
                RefreshFilteredScenes();
                ScenesListBox.SelectedItem = newScene;

                _draggedScene = newScene;
                _isDraggingNode = true;
                _dragOffset = new Point(120, 20);

                _isDraggingFromPalette = false;
                _pendingNodeType = null;
            }

            if (_isDraggingNode && _draggedScene != null)
            {
                var pos = e.GetPosition(GraphCanvas);
                _draggedScene.X = pos.X - _dragOffset.X;
                _draggedScene.Y = pos.Y - _dragOffset.Y;

                _draggedContainer ??= NodesItemsControl.ContainerFromItem(_draggedScene);
                if (_draggedContainer != null)
                {
                    Canvas.SetLeft(_draggedContainer, _draggedScene.X);
                    Canvas.SetTop(_draggedContainer, _draggedScene.Y);
                }

                UpdateConnectionLine();
            }

            if (_isLinkingNodes && _linkSourceScene != null && TempLinkLine != null)
            {
                var pos = e.GetPosition(GraphCanvas);

                double outX = _linkSourceScene.X + 240;
                double outY = _linkSourceScene.Y + 80;

                var geometry = new Avalonia.Media.PathGeometry();
                var figure = new Avalonia.Media.PathFigure
                {
                    StartPoint = new Point(outX, outY),
                    IsClosed = false,
                    Segments = new Avalonia.Media.PathSegments
                    {
                        new Avalonia.Media.LineSegment { Point = pos }
                    }
                };
                geometry.Figures = new Avalonia.Media.PathFigures { figure };
                TempLinkLine.Data = geometry;
            }
        }

        /// <summary>Завершает перетаскивание, панорамирование или создание связи между двумя узлами при отпускании ЛКМ.</summary>
        protected override void OnPointerReleased(PointerReleasedEventArgs e)
        {
            base.OnPointerReleased(e);

            if (_isPanningCanvas)
            {
                _isPanningCanvas = false;
                Cursor = new Cursor(StandardCursorType.Arrow);
                e.Handled = true;
                return;
            }

            if (_isDraggingFromPalette && _pendingNodeType != null)
            {
                var newScene = new SceneModel { X = 300, Y = 200 };
                ConfigureNewNode(newScene, _pendingNodeType);

                _dragStartSnapshot = CaptureSceneSnapshot();
                Scenes.Add(newScene);
                RefreshFilteredScenes();
                ScenesListBox.SelectedItem = newScene;

                _isDraggingFromPalette = false;
                _pendingNodeType = null;
                if (_dragStartSnapshot is not null)
                    RecordUndoSnapshot(_dragStartSnapshot);
                _dragStartSnapshot = null;
            }

            if (_isDraggingNode)
            {
                _isDraggingNode = false;
                _draggedScene = null;
                _draggedContainer = null;
                if (_dragStartSnapshot is not null)
                    RecordUndoSnapshot(_dragStartSnapshot);
                _dragStartSnapshot = null;
            }

            if (_isLinkingNodes && _linkSourceScene != null)
            {
                var pos = e.GetPosition(GraphCanvas);
                var target = FindNodeAt(pos, exclude: _linkSourceScene);

                if (target != null)
                {
                    string beforeLink = CaptureSceneSnapshot();
                    if (_linkSourceScene.NodeType == "Choice")
                    {
                        _linkSourceScene.Choices.Add(new ChoiceModel { Text = "Вариант", TargetSceneName = target.Name, TargetSceneId = target.Id });
                    }
                    else
                    {
                        _linkSourceScene.TargetSceneName = target.Name;
                        _linkSourceScene.TargetSceneId = target.Id;
                    }
                    RecordUndoSnapshot(beforeLink);
                    UpdateConnectionLine();
                }

                _isLinkingNodes = false;
                _linkSourceScene = null;
                if (TempLinkLine != null) TempLinkLine.Data = null;
            }

            e.Pointer.Capture(null);
        }

        /// <summary>Сбрасывает незавершённые операции мыши, если окно потеряло захват указателя.</summary>
        protected override void OnPointerCaptureLost(PointerCaptureLostEventArgs e)
        {
            base.OnPointerCaptureLost(e);
            ResetPointerInteractionState();
        }

        /// <summary>Очищает флаги панорамирования, перетаскивания узлов и временную линию соединения.</summary>
        private void ResetPointerInteractionState()
        {
            _isPanningCanvas = false;
            _isDraggingFromPalette = false;
            _pendingNodeType = null;
            _isDraggingNode = false;
            _draggedScene = null;
            _draggedContainer = null;
            _dragStartSnapshot = null;
            _isLinkingNodes = false;
            _linkSourceScene = null;
            if (TempLinkLine != null)
                TempLinkLine.Data = null;
            Cursor = new Cursor(StandardCursorType.Arrow);
        }

        /// <summary>Ищет карточку узла на холсте под координатами <paramref name="pos"/> (для привязки стрелок).</summary>
        private SceneModel? FindNodeAt(Point pos, SceneModel? exclude = null)
        {
            foreach (var scene in Scenes)
            {
                if (scene == exclude) continue;

                var container = NodesItemsControl.ContainerFromItem(scene);
                double width = container?.Bounds.Width > 0 ? container.Bounds.Width : 240;
                double height = container?.Bounds.Height > 0 ? container.Bounds.Height : 100;

                if (pos.X >= scene.X && pos.X <= scene.X + width &&
                    pos.Y >= scene.Y && pos.Y <= scene.Y + height)
                {
                    return scene;
                }
            }
            return null;
        }

        /// <summary>Добавляет новый вариант ответа в выбранный узел <c>Choice</c>.</summary>
        private void OnAddChoiceClick(object? sender, RoutedEventArgs e)
        {
            if (ScenesListBox.SelectedItem is SceneModel scene)
            {
                string before = CaptureSceneSnapshot();
                scene.Choices.Add(new ChoiceModel());
                RecordUndoSnapshot(before);
            }
        }

        /// <summary>Удаляет выбранный вариант ответа из узла и перерисовывает линии графа.</summary>
        private void OnRemoveChoiceClick(object? sender, RoutedEventArgs e)
        {
            if (sender is Button btn && btn.Tag is ChoiceModel choice && ScenesListBox.SelectedItem is SceneModel scene)
            {
                string before = CaptureSceneSnapshot();
                scene.Choices.Remove(choice);
                RecordUndoSnapshot(before);
                UpdateConnectionLine();
            }
        }

        /// <summary>Перерисовывает граф и обновляет живой предпросмотр в игровом окне при изменении поля в Инспекторе.</summary>
        private void OnAnyFieldChanged(object? sender, RoutedEventArgs e)
        {
            UpdateConnectionLine();
            TriggerEngineUpdate(musicChanged: false);
        }

        /// <summary>Находит целевую сцену по ID или имени, выбрасывая исключение при битой ссылке.</summary>
        private SceneModel? FindReferencedScene(string? id, string? name)
        {
            return StoryRuntimeLogic.ResolveTarget(Scenes, id, name);
        }

        /// <summary>Безопасный поиск целевой сцены (возвращает <c>null</c> вместо исключения при битой ссылке).</summary>
        private SceneModel? TryFindReferencedScene(string? id, string? name)
        {
            try
            {
                return FindReferencedScene(id, name);
            }
            catch (InvalidOperationException)
            {
                return null;
            }
        }

        /// <summary>Обновляет отображаемые имена переходов во всех узлах после переименования сцены.</summary>
        private void OnSceneNameChanged(object? sender, RoutedEventArgs e)
        {
            RefreshReferenceNames();
            UpdateConnectionLine();
        }

        /// <summary>Синхронизирует текстовые имена всех ссылок с актуальными названиями узлов по их стабильным ID.</summary>
        private void RefreshReferenceNames()
        {
            var byId = Scenes.ToDictionary(scene => scene.Id, StringComparer.Ordinal);
            foreach (var scene in Scenes)
            {
                if (byId.TryGetValue(scene.TargetSceneId, out var target))
                    scene.TargetSceneName = target.Name;
                if (byId.TryGetValue(scene.TargetSceneIfTrueId, out target))
                    scene.TargetSceneIfTrue = target.Name;
                if (byId.TryGetValue(scene.TargetSceneIfFalseId, out target))
                    scene.TargetSceneIfFalse = target.Name;
                foreach (var choice in scene.Choices)
                {
                    if (byId.TryGetValue(choice.TargetSceneId, out target))
                        choice.TargetSceneName = target.Name;
                }
            }
        }

        /// <summary>Обновляет ID основного перехода при ручном вводе имени целевой сцены.</summary>
        private void OnTargetSceneNameChanged(object? sender, RoutedEventArgs e)
        {
            if (sender is TextBox { DataContext: SceneModel scene })
                ResolveEditedReference(scene.Name, scene.TargetSceneName, id => scene.TargetSceneId = id);
            UpdateConnectionLine();
        }

        /// <summary>Обновляет ID ветви <c>True</c> узла <c>Condition</c> при вводе имени цели.</summary>
        private void OnTargetSceneIfTrueChanged(object? sender, RoutedEventArgs e)
        {
            if (sender is TextBox { DataContext: SceneModel scene })
                ResolveEditedReference(scene.Name, scene.TargetSceneIfTrue, id => scene.TargetSceneIfTrueId = id);
            UpdateConnectionLine();
        }

        /// <summary>Обновляет ID ветви <c>False</c> узла <c>Condition</c> при вводе имени цели.</summary>
        private void OnTargetSceneIfFalseChanged(object? sender, RoutedEventArgs e)
        {
            if (sender is TextBox { DataContext: SceneModel scene })
                ResolveEditedReference(scene.Name, scene.TargetSceneIfFalse, id => scene.TargetSceneIfFalseId = id);
            UpdateConnectionLine();
        }

        /// <summary>Обновляет ID перехода для отредактированного варианта выбора.</summary>
        private void OnChoiceTargetSceneNameChanged(object? sender, RoutedEventArgs e)
        {
            if (sender is TextBox { DataContext: ChoiceModel choice })
                ResolveEditedReference("choice", choice.TargetSceneName, id => choice.TargetSceneId = id);
            UpdateConnectionLine();
        }

        /// <summary>Разрешает введённое пользователем имя сцены в её уникальный ID или сообщает об ошибке в статусе.</summary>
        private void ResolveEditedReference(string sourceName, string targetName, Action<string> setId)
        {
            if (string.IsNullOrWhiteSpace(targetName))
            {
                setId("");
                SetProjectStatus("Переход очищен.", isError: false);
                return;
            }

            var matches = Scenes.Where(scene => scene.Name == targetName).ToList();
            if (matches.Count == 1)
            {
                setId(matches[0].Id);
                SetProjectStatus($"Переход из «{sourceName}» связан со сценой «{matches[0].Name}».", isError: false);
            }
            else
            {
                setId("");
                SetProjectStatus(matches.Count == 0
                    ? $"Не найдена целевая сцена «{targetName}». Исправьте ссылку перед сохранением."
                    : $"Имя сцены «{targetName}» неоднозначно. Имена сцен должны быть уникальны для ссылок по имени.",
                    isError: true);
            }
        }

        /// <summary>Записывает сообщение в консоль редактора (до 300 записей) и обновляет строку статуса внизу окна.</summary>
        private void SetProjectStatus(string message, bool isError)
        {
            string prefix = isError ? "ERROR" : "INFO";
            ConsoleMessages.Add($"[{DateTime.Now:HH:mm:ss}] [{prefix}] {message}");
            while (ConsoleMessages.Count > 300)
                ConsoleMessages.RemoveAt(0);

            if (ProjectStatus is not null)
            {
                ProjectStatus.Text = message;
                ProjectStatus.Foreground = isError
                    ? new SolidColorBrush(Color.Parse("#ff6b6b"))
                    : new SolidColorBrush(Color.Parse("#93A4BA"));
            }

            if (CurrentProjectDisplay is not null)
                CurrentProjectDisplay.Text = _currentProjectPath ?? "Проект не открыт";
        }

        /// <summary>Перечитывает список файлов в папке <c>Assets</c> текущего проекта.</summary>
        private void OnRefreshAssetsClick(object? sender, RoutedEventArgs e)
        {
            if (_currentProjectPath is null)
            {
                SetProjectStatus("Сначала откройте или сохраните проект.", isError: true);
                return;
            }

            RefreshProjectAssets();
        }

        /// <summary>Открывает каталог <c>Assets</c> проекта в системном Проводнике.</summary>
        private void OnOpenAssetsFolderClick(object? sender, RoutedEventArgs e)
        {
            try
            {
                if (_currentProjectPath is null)
                {
                    SetProjectStatus("Сначала откройте или сохраните проект.", isError: true);
                    return;
                }

                string assetsDirectory = Path.Combine(GetProjectAssetDirectory(), "Assets");
                Directory.CreateDirectory(assetsDirectory);
                Process.Start(new ProcessStartInfo
                {
                    FileName = assetsDirectory,
                    UseShellExecute = true
                });
            }
            catch (Exception ex)
            {
                SetProjectStatus($"Не удалось открыть папку ресурсов: {ex.Message}", isError: true);
            }
        }

        /// <summary>Очищает журнал сообщений на вкладке Console.</summary>
        private void OnClearConsoleClick(object? sender, RoutedEventArgs e)
        {
            ConsoleMessages.Clear();
        }

        /// <summary>Обновляет отображаемый список ассетов при изменении строки поиска или фильтра категорий.</summary>
        private void OnAssetFilterChanged(object? sender, RoutedEventArgs e) => ApplyAssetFilter();

        /// <summary>Применяет текущий текстовый запрос и фильтр типа (Image/Audio/Other) к списку <see cref="ProjectAssets"/>.</summary>
        private void ApplyAssetFilter()
        {
            string query = AssetSearchBox?.Text?.Trim() ?? "";
            EditorAssetType type = AssetTypeFilter?.SelectedIndex switch
            {
                1 => EditorAssetType.Image,
                2 => EditorAssetType.Audio,
                3 => EditorAssetType.Other,
                _ => EditorAssetType.All
            };
            ProjectAssets.Clear();
            foreach (var asset in _allAssets.Where(asset =>
                         (type == EditorAssetType.All || asset.Type == type)
                         && (query.Length == 0 || asset.RelativePath.Contains(query, StringComparison.OrdinalIgnoreCase))))
                ProjectAssets.Add(asset.RelativePath);
        }

        /// <summary>Показывает метаданные, миниатюру изображения или панель прослушивания WAV для выбранного ассета.</summary>
        private void OnAssetSelected(object? sender, SelectionChangedEventArgs e)
        {
            StopAssetAudio();
            if (AssetListBox?.SelectedItem is not string relativePath)
            {
                ClearAssetPreview();
                return;
            }

            var asset = _allAssets.FirstOrDefault(item => item.RelativePath == relativePath);
            if (asset is null)
            {
                ClearAssetPreview();
                return;
            }

            AssetPreviewTitle.Text = relativePath;
            AudioPreviewControls.IsVisible = false;
            AssetPreviewImage.IsVisible = false;
            try
            {
                var details = new StringBuilder()
                    .AppendLine($"{asset.Type} • {asset.Length:N0} байт")
                    .Append($"Изменён: {asset.LastModifiedUtc.ToLocalTime():g}");

                if (asset.Type == EditorAssetType.Image)
                {
                    if (asset.Length > 64L * 1024 * 1024)
                        throw new InvalidDataException("Изображение больше 64 МБ; предпросмотр пропущен.");
                    DisposeAssetPreviewBitmap();
                    _assetPreviewBitmap = new Bitmap(asset.FullPath);
                    AssetPreviewImage.Source = _assetPreviewBitmap;
                    AssetPreviewImage.IsVisible = true;
                    details.AppendLine().Append($"Размер: {_assetPreviewBitmap.Size.Width} × {_assetPreviewBitmap.Size.Height}");
                }
                else if (asset.Type == EditorAssetType.Audio)
                {
                    if (string.Equals(Path.GetExtension(asset.FullPath), ".wav", StringComparison.OrdinalIgnoreCase))
                    {
                        if (asset.Length > 64L * 1024 * 1024)
                            throw new InvalidDataException("WAV больше 64 МБ; предпросмотр пропущен.");
                        _selectedAudioPath = asset.FullPath;
                        AudioPreviewControls.IsVisible = true;
                        details.AppendLine().Append("Предпросмотр воспроизводит WAV.");
                    }
                    else
                    {
                        details.AppendLine().Append("Встроенный предпросмотр доступен только для WAV.");
                    }
                }

                AssetPreviewDetails.Text = details.ToString();
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException
                or InvalidDataException or ArgumentException or NotSupportedException)
            {
                AssetPreviewDetails.Text = $"Не удалось показать ресурс: {ex.Message}";
                SetProjectStatus($"Ошибка предпросмотра ресурса «{relativePath}»: {ex.Message}", isError: true);
            }
        }

        /// <summary>Асинхронно проигрывает выбранный WAV-файл через Windows Multimedia API (<c>winmm.dll</c>).</summary>
        private void OnPlayAssetAudioClick(object? sender, RoutedEventArgs e)
        {
            if (_selectedAudioPath is null)
                return;
            try
            {
                if (!OperatingSystem.IsWindows())
                    throw new PlatformNotSupportedException("Встроенный WAV-preview сейчас доступен только в Windows.");
                StopAssetAudio();
                if (!PlayWaveFile(_selectedAudioPath, IntPtr.Zero, PlaySoundAsync | PlaySoundFilename))
                    throw new IOException("Windows не смогла открыть WAV-файл.");
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException
                or InvalidOperationException or DllNotFoundException or PlatformNotSupportedException)
            {
                SetProjectStatus($"Не удалось воспроизвести WAV: {ex.Message}", isError: true);
            }
        }

        /// <summary>Останавливает предпрослушивание WAV-файла по нажатию кнопки Stop.</summary>
        private void OnStopAssetAudioClick(object? sender, RoutedEventArgs e) => StopAssetAudio();

        /// <summary>Прекращает текущее воспроизведение звука в <c>winmm.dll</c>.</summary>
        private void StopAssetAudio()
        {
            if (!OperatingSystem.IsWindows())
                return;
            try
            {
                PlayWaveFile(null, IntPtr.Zero, 0);
            }
            catch (DllNotFoundException)
            {
                SetProjectStatus("WAV-preview недоступен: не найдена библиотека Windows Multimedia.", isError: true);
            }
        }

        /// <summary>Освобождает неуправляемую память предыдущего превью-изображения.</summary>
        private void DisposeAssetPreviewBitmap()
        {
            AssetPreviewImage.Source = null;
            _assetPreviewBitmap?.Dispose();
            _assetPreviewBitmap = null;
        }

        /// <summary>Сбрасывает правую панель предпросмотра ресурсов в пустое состояние.</summary>
        private void ClearAssetPreview()
        {
            StopAssetAudio();
            DisposeAssetPreviewBitmap();
            _selectedAudioPath = null;
            if (AssetPreviewTitle is not null)
                AssetPreviewTitle.Text = "Выберите ресурс";
            if (AssetPreviewDetails is not null)
                AssetPreviewDetails.Text = "";
            if (AudioPreviewControls is not null)
                AudioPreviewControls.IsVisible = false;
        }

        /// <summary>Сканирует папку <c>Assets</c> текущего проекта и обновляет браузер ресурсов.</summary>
        private void RefreshProjectAssets()
        {
            ClearAssetPreview();
            ProjectAssets.Clear();
            _allAssets = Array.Empty<EditorAssetInfo>();
            if (_currentProjectPath is null)
                return;

            try
            {
                string projectDirectory = GetProjectAssetDirectory();
                string assetsDirectory = Path.Combine(projectDirectory, "Assets");
                _allAssets = EditorAssetBrowser.Find(assetsDirectory, projectDirectory);
                ApplyAssetFilter();
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                SetProjectStatus($"Не удалось обновить список ресурсов: {ex.Message}", isError: true);
            }
        }

        /// <summary>Задаёт дефолтное имя, текст, цвет шапки и параметры пресета для нового узла выбранного типа.</summary>
        private void ConfigureNewNode(SceneModel newScene, string nodeType)
        {
            newScene.NodeType = nodeType;

            switch (nodeType)
            {
                case "Choice":
                    newScene.Name = $"Выбор {Scenes.Count + 1}";
                    newScene.Text = "Варианты выбора...";
                    newScene.HeaderColor = "#D7A541";
                    break;
                case "Condition":
                    newScene.Name = $"Условие {Scenes.Count + 1}";
                    newScene.Text = "Системная проверка...";
                    newScene.HeaderColor = "#4AA6B4";
                    break;
                case "Action":
                    newScene.Name = $"Действие {Scenes.Count + 1}";
                    newScene.Text = "Системный скрипт...";
                    newScene.CharacterName = "Система";
                    newScene.HeaderColor = "#CF6C9C";
                    break;
                case "Exploration":
                    newScene.Name = $"2D Головоломка {Scenes.Count + 1}";
                    newScene.Text = "Исследование комнаты (WASD + E)";
                    newScene.CharacterName = "";
                    newScene.HeaderColor = "#2E9E7A";
                    newScene.PuzzlePreset = "yuna_room";
                    newScene.PuzzleTitle = "Комната расследования";
                    break;
                case "Dialogue":
                default:
                    newScene.Name = $"Сцена {Scenes.Count + 1}";
                    newScene.Text = "Новый диалог...";
                    newScene.HeaderColor = "#6478E8";
                    break;
            }
        }

        /// <summary>
        /// Перестраивает геометрию всех кубических кривых Безье между узлами графа
        /// (обычные переходы, варианты Choice и ветви True/False узлов Condition).
        /// </summary>
        private void UpdateConnectionLine()
        {
            if (ConnectionLine == null) return;
            var figures = new Avalonia.Media.PathFigures();
            var geometry = new Avalonia.Media.PathGeometry { Figures = figures };

            void DrawBezierLine(SceneModel source, SceneModel target)
            {
                double outX = source.X + 240;
                double outY = source.Y + 80;
                double inX = target.X;
                double inY = target.Y + 80;

                double tension = Math.Max(Math.Abs(inX - outX) / 2, 50);

                var figure = new Avalonia.Media.PathFigure
                {
                    StartPoint = new Point(outX, outY),
                    IsClosed = false,
                    Segments = new Avalonia.Media.PathSegments
                    {
                        new Avalonia.Media.BezierSegment
                        {
                            Point1 = new Point(outX + tension, outY),
                            Point2 = new Point(inX - tension, inY),
                            Point3 = new Point(inX, inY)
                        }
                    }
                };
                figures.Add(figure);
            }

            foreach (var scene in Scenes)
            {
                if (!string.IsNullOrWhiteSpace(scene.TargetSceneName) || !string.IsNullOrWhiteSpace(scene.TargetSceneId))
                {
                    var target = TryFindReferencedScene(scene.TargetSceneId, scene.TargetSceneName);
                    if (target != null && target != scene) DrawBezierLine(scene, target);
                }

                foreach (var choice in scene.Choices)
                {
                    var target = TryFindReferencedScene(choice.TargetSceneId, choice.TargetSceneName);
                    if (target != null && target != scene) DrawBezierLine(scene, target);
                }

                if (scene.NodeType == "Condition")
                {
                    if (!string.IsNullOrWhiteSpace(scene.TargetSceneIfTrue) || !string.IsNullOrWhiteSpace(scene.TargetSceneIfTrueId))
                    {
                        var target = TryFindReferencedScene(scene.TargetSceneIfTrueId, scene.TargetSceneIfTrue);
                        if (target != null && target != scene) DrawBezierLine(scene, target);
                    }
                    if (!string.IsNullOrWhiteSpace(scene.TargetSceneIfFalse) || !string.IsNullOrWhiteSpace(scene.TargetSceneIfFalseId))
                    {
                        var target = TryFindReferencedScene(scene.TargetSceneIfFalseId, scene.TargetSceneIfFalse);
                        if (target != null && target != scene) DrawBezierLine(scene, target);
                    }
                }
            }

            ConnectionLine.Data = geometry;
        }

        /// <summary>
        /// Вызывается из C++ потока при клике по диалоговому окну: переходит к следующему узлу текущего диалога.
        /// </summary>
        private void OnEngineWindowClicked()
        {
            Dispatcher.UIThread.Post(() =>
            {
                if (GetActiveRuntimeScene() is SceneModel currentScene)
                {
                    if (currentScene.NodeType == "Choice")
                    {
                        SetProjectStatus("Выберите вариант кнопкой в окне игры.", isError: false);
                        return;
                    }

                    if (currentScene.NodeType != "Dialogue")
                        return;

                    try
                    {
                        var nextScene = FindReferencedScene(currentScene.TargetSceneId, currentScene.TargetSceneName);
                        if (nextScene is null)
                        {
                            QueueRuntimeAction(() => Engine.SetPlaybackState(true, true));
                            SetProjectStatus($"Сцена «{currentScene.Name}» завершена; у неё нет следующего перехода.", isError: false);
                            return;
                        }

                        NavigateToScene(nextScene);
                    }
                    catch (InvalidOperationException ex)
                    {
                        SetProjectStatus($"Ошибка перехода: {ex.Message}", isError: true);
                    }
                }
            });
        }

        /// <summary>
        /// Вызывается из C++ потока при клике по кнопке выбора (<c>0..3</c>) и переводит историю по выбранной ветке.
        /// </summary>
        private void OnChoiceClicked(int choiceIndex)
        {
            Dispatcher.UIThread.Post(() =>
            {
                if (GetActiveRuntimeScene() is SceneModel { NodeType: "Choice" } selectedScene
                    && choiceIndex >= 0 && choiceIndex < Math.Min(selectedScene.Choices.Count, 4))
                {
                    var choice = selectedScene.Choices[choiceIndex];
                    try
                    {
                        var nextScene = FindReferencedScene(choice.TargetSceneId, choice.TargetSceneName);
                        if (nextScene is null)
                        {
                            SetProjectStatus($"Для варианта «{choice.Text}» не задан переход.", isError: true);
                            return;
                        }
                        NavigateToScene(nextScene);
                    }
                    catch (InvalidOperationException ex)
                    {
                        SetProjectStatus($"Ошибка перехода по выбору: {ex.Message}", isError: true);
                    }
                }
            });
        }

        /// <summary>
        /// Центральный диспетчер переходов runtime-графа.
        /// Обрабатывает защиту от циклов (<paramref name="visited"/>), запуск 2D-головоломок (<c>Exploration</c>),
        /// отправку сцен в C++ ядро, выполнение команд/Lua в <c>Action</c> и ветвление в <c>Condition</c>.
        /// </summary>
        private void NavigateToScene(SceneModel scene, HashSet<string>? visited = null)
        {
            visited ??= new HashSet<string>();

            if (!visited.Add(scene.Id))
            {
                Console.WriteLine("Обнаружена зацикленная цепочка системных нодов — остановлено во избежание зависания.");
                return;
            }

            _activeRuntimeScene = scene;
            _suppressSelectionEngineUpdate = true;
            try
            {
                ScenesListBox.SelectedItem = scene;
            }
            finally
            {
                _suppressSelectionEngineUpdate = false;
            }
            bool sceneWasAlreadySeen = scene.NodeType == "Dialogue"
                && !_seenDialogueSceneIds.Add(scene.Id);

            if (scene.NodeType == "Exploration")
            {
                // Переключаем C++ ядро в 2D пиксельный режим исследования/головоломки.
                string spec = string.Equals((scene.PuzzlePreset ?? "").Trim(), "custom", StringComparison.OrdinalIgnoreCase)
                    ? (scene.PuzzleConfig ?? "")
                    : (string.IsNullOrWhiteSpace(scene.PuzzlePreset) ? "yuna_room" : scene.PuzzlePreset.Trim());
                string roomTitle = string.IsNullOrWhiteSpace(scene.PuzzleTitle) ? scene.Name : scene.PuzzleTitle;
                string accent = string.IsNullOrWhiteSpace(scene.WindowAccentColor) ? scene.HeaderColor : scene.WindowAccentColor;
                string resolvedMusic = ResolveAssetPath(scene.Music);
                QueueRuntimeAction(() =>
                {
                    if (!string.IsNullOrEmpty(resolvedMusic))
                        Engine.PlayMusic(resolvedMusic);
                    TryStartPuzzle2D(spec, roomTitle, accent);
                });
                RefreshLiveVariables();
                return;
            }

            SendSceneToEngine(
                scene,
                playMusic: true,
                recordHistory: true,
                wasSeen: sceneWasAlreadySeen);

            if (scene.NodeType == "Action")
            {
                ExecuteSystemCommand(scene.SystemCommand);
                if (!string.IsNullOrWhiteSpace(scene.LuaScript))
                {
                    _ = RunLuaScriptAsync(scene.LuaScript, () => ContinueAfterAction(scene, visited));
                    return;
                }

                ContinueAfterAction(scene, visited);
            }
            else if (scene.NodeType == "Condition")
            {
                bool isTrue;
                try
                {
                    isTrue = StoryRuntimeLogic.EvaluateCondition(scene, GameVariables);
                }
                catch (FormatException ex)
                {
                    SetProjectStatus(ex.Message, isError: true);
                    return;
                }

                string targetName = isTrue ? scene.TargetSceneIfTrue : scene.TargetSceneIfFalse;
                string targetId = isTrue ? scene.TargetSceneIfTrueId : scene.TargetSceneIfFalseId;
                try
                {
                    var next = FindReferencedScene(targetId, targetName);
                    if (next is not null)
                    {
                        NavigateToScene(next, visited);
                    }
                    else
                    {
                        SetProjectStatus(
                            $"Условие «{scene.Name}» выбрало ветвь {(isTrue ? "true" : "false")}, но переход не задан.",
                            isError: true);
                    }
                }
                catch (InvalidOperationException ex)
                {
                    SetProjectStatus($"Ошибка перехода из условия «{scene.Name}»: {ex.Message}", isError: true);
                }
            }
        }

        /// <summary>Выполняет переход к следующему узлу после завершения системной команды и Lua-скрипта узла Action.</summary>
        private void ContinueAfterAction(SceneModel scene, HashSet<string> visited)
        {
            if (!_isEngineRunning)
                return;

            try
            {
                var next = FindReferencedScene(scene.TargetSceneId, scene.TargetSceneName);
                if (next is not null)
                    NavigateToScene(next, visited);
                else
                    SetProjectStatus($"Действие «{scene.Name}» не имеет следующего перехода.", isError: false);
            }
            catch (InvalidOperationException ex)
            {
                SetProjectStatus($"Ошибка перехода из действия «{scene.Name}»: {ex.Message}", isError: true);
            }
        }

        /// <summary>
        /// Разбирает и исполняет системную команду узла <c>Action</c> формата <c>Команда: аргументы</c>
        /// (аудио, переменные, VFX, погода, AutoSave, тосты, Блокнот и Достижения).
        /// </summary>
        private void ExecuteSystemCommand(string? systemCommand)
        {
            if (!_isEngineRunning || string.IsNullOrWhiteSpace(systemCommand)) return;

            var parts = systemCommand.Split(':', 2);
            string command = parts[0].Trim().ToLowerInvariant();
            string arg = parts.Length > 1 ? parts[1].Trim() : "";

            try
            {
                switch (command)
                {
                    case "playsound":
                        if (!string.IsNullOrEmpty(arg))
                        {
                            string soundPath = ResolveAssetPath(arg);
                            QueueRuntimeAction(() => Engine.PlaySound(soundPath));
                        }
                        break;

                    case "playmusic":
                        if (!string.IsNullOrEmpty(arg))
                        {
                            string musicPath = ResolveAssetPath(arg);
                            QueueRuntimeAction(() => Engine.PlayMusic(musicPath));
                        }
                        break;

                    case "stopmusic":
                        QueueRuntimeAction(Engine.StopMusic);
                        break;

                    case "stopsound":
                        QueueRuntimeAction(Engine.StopSounds);
                        break;

                    case "volume":
                        if (float.TryParse(arg, NumberStyles.Float, CultureInfo.InvariantCulture, out float vol))
                            QueueRuntimeAction(() => Engine.SetMusicVolume(vol));
                        break;

                    case "fadeout":
                        float duration = float.TryParse(arg, NumberStyles.Float, CultureInfo.InvariantCulture, out float d) ? d : 2f;
                        QueueRuntimeAction(() => Engine.StartMusicFadeOut(duration));
                        break;

                    case "fontsize":
                        if (int.TryParse(arg, out int size)) QueueRuntimeAction(() => Engine.SetFontSize(size));
                        break;
                    case "setvar":
                        ProcessSetVar(arg);
                        break;
                    case "shake":
                        if (float.TryParse(arg, NumberStyles.Float, CultureInfo.InvariantCulture, out float shakeDuration))
                        {
                            QueueRuntimeAction(() => Engine.ShakeScreen(shakeDuration, 15f));
                            Console.WriteLine($"[VFX] Тряска экрана на {shakeDuration} сек.");
                        }
                        break;

                    case "flash":
                        string color = string.IsNullOrWhiteSpace(arg) ? "#FFFFFF" : arg;
                        QueueRuntimeAction(() => Engine.FlashScreen(color, 0.5f));
                        Console.WriteLine($"[VFX] Вспышка цветом {color}");
                        break;

                    case "weather":
                        QueueRuntimeAction(() => TrySetWeather(arg));
                        break;

                    case "autosave":
                        // Автосохранение использует 6-й слот (индекс 5), чтобы не перезаписывать быстрый слот F5 (слот 1).
                        SaveGameProgress(GameSaveService.SlotCount - 1, isAutoSave: true);
                        break;

                    case "toast":
                        {
                            string[] toastParts = arg.Split('|', 2);
                            string tTitle = toastParts[0].Trim();
                            string tSub = toastParts.Length >= 2 ? toastParts[1].Trim() : "";
                            QueueRuntimeAction(() => TryShowToast(tTitle, tSub, false));
                        }
                        break;

                    case "noteadd":
                        {
                            string[] noteParts = arg.Split('|', 2);
                            if (noteParts.Length == 2)
                            {
                                string charKey = noteParts[0].Trim();
                                string factVal = noteParts[1].Trim();
                                if (!_notebookNotes.Any(n => n.Character == charKey && n.Text == factVal))
                                {
                                    _notebookNotes.Add(new NotebookNoteSaveEntry
                                    {
                                        Character = charKey,
                                        Text = factVal,
                                        Crossed = false
                                    });
                                }
                                QueueRuntimeAction(() => Engine.AddNotebookNote(charKey, factVal));
                            }
                        }
                        break;

                    case "notecross":
                        {
                            string[] noteParts = arg.Split('|', 2);
                            if (noteParts.Length == 2)
                            {
                                string charKey = noteParts[0].Trim();
                                string factVal = noteParts[1].Trim();
                                var match = _notebookNotes.FirstOrDefault(n =>
                                    n.Character == charKey && !n.Crossed &&
                                    (n.Text == factVal || n.Text.Contains(factVal, StringComparison.Ordinal)));
                                if (match is not null)
                                    match.Crossed = true;
                                QueueRuntimeAction(() => Engine.CrossNotebookNote(charKey, factVal));
                            }
                        }
                        break;

                    case "achievement":
                        {
                            string[] achParts = arg.Split('|', 3);
                            if (achParts.Length >= 2)
                            {
                                string achId = achParts[0].Trim();
                                string achTitle = achParts[1].Trim();
                                string achDesc = achParts.Length >= 3 ? achParts[2].Trim() : "";
                                if (!_unlockedAchievements.Any(a => a.Id == achId))
                                {
                                    _unlockedAchievements.Add(new AchievementSaveEntry
                                    {
                                        Id = achId,
                                        Title = achTitle,
                                        Description = achDesc
                                    });
                                    PersistAchievementsToDisk();
                                }
                                QueueRuntimeAction(() => Engine.UnlockAchievement(achId, achTitle, achDesc));
                            }
                        }
                        break;
                    default:
                        SetProjectStatus($"Неизвестная системная команда: '{systemCommand}'.", isError: true);
                        break;

                }
            }
            catch (Exception ex)
            {
                SetProjectStatus($"Ошибка выполнения системной команды «{systemCommand}»: {ex.Message}", isError: true);
            }
        }

        /// <summary>Выполняет команду <c>SetVar</c> и сразу обновляет панель живых переменных.</summary>
        private void ProcessSetVar(string expression)
        {
            try
            {
                StoryRuntimeLogic.ApplyVariableCommand(expression, GameVariables);
                RefreshLiveVariables();
                SetProjectStatus($"Выполнено SetVar: {expression}", isError: false);
            }
            catch (Exception ex) when (ex is FormatException or OverflowException)
            {
                SetProjectStatus($"Ошибка команды SetVar «{expression}»: {ex.Message}", isError: true);
            }
        }

        /// <summary>
        /// Асинхронно запускает Lua-скрипт узла <c>Action</c> в фоновом потоке,
        /// пробрасывая все команды рендера/аудио в очередь SFML и вызывая <paramref name="onSuccess"/> в UI-потоке.
        /// </summary>
        private async Task RunLuaScriptAsync(string source, Action onSuccess)
        {
            string projectPath = GetProjectAssetDirectory();
            var runner = new LuaScriptRunner(
                GameVariables,
                path => QueueLuaAudioCommand(() => Engine.PlayMusic(ResolveLuaAssetPath(projectPath, path))),
                path => QueueLuaAudioCommand(() => Engine.PlaySound(ResolveLuaAssetPath(projectPath, path))),
                () => QueueRuntimeAction(Engine.StopMusic),
                () => QueueRuntimeAction(Engine.StopSounds),
                volume => QueueRuntimeAction(() => Engine.SetMusicVolume(volume)),
                duration => QueueRuntimeAction(() => Engine.StartMusicFadeOut(duration)),
                size => QueueRuntimeAction(() => Engine.SetFontSize(size)),
                duration => QueueRuntimeAction(() => Engine.ShakeScreen(duration, 15f)),
                color => QueueRuntimeAction(() => Engine.FlashScreen(color, 0.5f)),
                (ch, fact) => Dispatcher.UIThread.Post(() => ExecuteSystemCommand($"NoteAdd: {ch} | {fact}")),
                (ch, fact) => Dispatcher.UIThread.Post(() => ExecuteSystemCommand($"NoteCross: {ch} | {fact}")),
                (id, title, desc) => Dispatcher.UIThread.Post(() => ExecuteSystemCommand($"Achievement: {id} | {title} | {desc}")),
                weather => QueueRuntimeAction(() => TrySetWeather(weather)));

            try
            {
                await Task.Run(() => runner.Execute(source));
                await Dispatcher.UIThread.InvokeAsync(() =>
                {
                    RefreshLiveVariables();
                    if (_isEngineRunning)
                        onSuccess();
                });
            }

            catch (Exception ex)
            {
                await Dispatcher.UIThread.InvokeAsync(() =>
                    SetProjectStatus($"Ошибка Lua: {ex.Message}", isError: true));
            }
        }

        /// <summary>Ставит аудиокоманду из Lua в очередь потока SFML с перехватом ошибок путей/файлов.</summary>
        private void QueueLuaAudioCommand(Action play)
        {
            QueueRuntimeAction(() =>
            {
                try
                {
                    play();
                }
                catch (Exception ex)
                {
                    Dispatcher.UIThread.Post(() =>
                        SetProjectStatus($"Ошибка аудиокоманды Lua: {ex.Message}", isError: true));
                }
            });
        }

        /// <summary>Открывает диалог выбора файла, копирует ресурс в папку <c>Assets</c> проекта и подставляет относительный путь.</summary>
        private async void OnBrowseAssetClick(object? sender, RoutedEventArgs e)
        {
            if (sender is not Button { Tag: string assetType } || ScenesListBox.SelectedItem is not SceneModel scene)
                return;
            if (_isPlayerMode)
                return;
            if (_currentProjectPath is null)
            {
                SetProjectStatus("Сначала сохраните проект, затем импортируйте в него ресурсы.", isError: true);
                return;
            }

            try
            {
                IReadOnlyList<FilePickerFileType> filters = assetType switch
                {
                    "Background" or "CharacterSprite" or "SecondaryCharacterSprite" => new[]
                    {
                        new FilePickerFileType("Изображения") { Patterns = new[] { "*.png", "*.jpg", "*.jpeg", "*.bmp" } }
                    },
                    "Music" or "Sound" => new[]
                    {
                        new FilePickerFileType("Аудио") { Patterns = new[] { "*.ogg", "*.wav", "*.flac" } }
                    },
                    _ => throw new InvalidOperationException($"Неизвестный тип ресурса «{assetType}».")
                };

                var files = await StorageProvider.OpenFilePickerAsync(new FilePickerOpenOptions
                {
                    Title = "Импортировать ресурс в проект",
                    AllowMultiple = false,
                    FileTypeFilter = filters
                });
                if (files.Count == 0)
                    return;

                string projectDirectory = GetProjectAssetDirectory();
                string relativePath = await Task.Run(() =>
                    ProjectAssetService.Import(files[0].Path.LocalPath, projectDirectory));
                switch (assetType)
                {
                    case "Background":
                        scene.Background = relativePath;
                        break;
                    case "CharacterSprite":
                        scene.CharacterSprite = relativePath;
                        break;
                    case "SecondaryCharacterSprite":
                        scene.SecondaryCharacterSprite = relativePath;
                        break;
                    case "Music":
                        scene.Music = relativePath;
                        break;
                    case "Sound":
                        scene.SystemCommand = $"PlaySound: {relativePath}";
                        break;
                }
                RefreshProjectAssets();
                SetProjectStatus($"Ресурс импортирован: {relativePath}", isError: false);
            }
            catch (Exception ex)
            {
                SetProjectStatus($"Не удалось импортировать ресурс: {ex.Message}", isError: true);
            }
        }

        /// <summary>Валидирует граф и сохраняет проект в файл формата <c>.novel</c>.</summary>
        private async void OnSaveProjectClick(object? sender, RoutedEventArgs e)
        {
            try
            {
                var errors = StoryProjectValidator.Validate(Scenes, GetProjectAssetDirectory())
                    .Where(diagnostic => diagnostic.Severity == StoryDiagnosticSeverity.Error)
                    .Select(diagnostic => diagnostic.Message)
                    .ToArray();
                if (errors.Length > 0)
                {
                    SetProjectStatus($"Сначала исправьте ошибки проекта:{Environment.NewLine}{string.Join(Environment.NewLine, errors)}", isError: true);
                    return;
                }

                var json = ProjectFileService.Save(Scenes, MainMenuSettings);
                var file = await StorageProvider.SaveFilePickerAsync(new FilePickerSaveOptions
                {
                    Title = "Сохранить проект новеллы",
                    SuggestedFileName = _currentProjectPath is null ? "project.novel" : Path.GetFileName(_currentProjectPath),
                    DefaultExtension = "novel",
                    FileTypeChoices = new[]
                    {
                        new FilePickerFileType("Novella project") { Patterns = new[] { "*.novel" } }
                    }
                });
                if (file is null) return;

                await using var stream = await file.OpenWriteAsync();
                if (stream.CanSeek)
                {
                    stream.SetLength(0);
                    stream.Position = 0;
                }
                var data = Encoding.UTF8.GetBytes(json);
                await stream.WriteAsync(data);
                _currentProjectPath = file.Path.LocalPath;
                RefreshProjectAssets();
                SetProjectStatus($"Сохранено: {_currentProjectPath}", isError: false);
            }
            catch (Exception ex)
            {
                SetProjectStatus($"Ошибка сохранения проекта: {ex.Message}", isError: true);
            }
        }

        /// <summary>Открывает файл проекта <c>.novel</c>, обновляет настройки Главного меню, граф и браузер ассетов.</summary>
        private async void OnLoadProjectClick(object? sender, RoutedEventArgs e)
        {
            try
            {
                var files = await StorageProvider.OpenFilePickerAsync(new FilePickerOpenOptions
                {
                    Title = "Открыть проект новеллы",
                    AllowMultiple = false,
                    FileTypeFilter = new[]
                    {
                        new FilePickerFileType("Novella project") { Patterns = new[] { "*.novel" } }
                    }
                });
                if (files.Count == 0) return;

                var file = files[0];
                await using var stream = await file.OpenReadAsync();
                using var reader = new StreamReader(stream, Encoding.UTF8);
                var loadedDocument = ProjectFileService.LoadDocument(await reader.ReadToEndAsync());
                MainMenuSettings.CopyFrom(loadedDocument.MainMenu);

                _undoHistory.Clear();
                UpdateUndoButtons();
                ScenesListBox.SelectedItem = null;
                SceneSearchBox.Text = "";
                _currentProjectPath = file.Path.LocalPath;
                Scenes.Clear();
                foreach (var scene in loadedDocument.Scenes) Scenes.Add(scene);
                RefreshFilteredScenes();
                RefreshReferenceNames();
                RefreshProjectAssets();
                UpdateSelectedSceneDiagnostics();
                SetProjectStatus($"Открыт: {_currentProjectPath}", isError: false);
                UpdateConnectionLine();
            }
            catch (Exception ex)
            {
                SetProjectStatus($"Ошибка открытия проекта: {ex.Message}", isError: true);
            }
        }

        /// <summary>Удаляет выбранную сцену (если в проекте больше 1 узла) и очищает ведущие на неё ссылки.</summary>
        private void OnDeleteSceneClick(object? sender, RoutedEventArgs e)
        {
            if (ScenesListBox.SelectedItem is SceneModel selected && Scenes.Count > 1)
            {
                string before = CaptureSceneSnapshot();
                int filteredIndex = _filteredScenes.IndexOf(selected);
                Scenes.Remove(selected);
                RemoveReferencesToScene(selected);
                RecordUndoSnapshot(before);
                RefreshFilteredScenes();
                if (_filteredScenes.Count > 0 && filteredIndex >= 0)
                    ScenesListBox.SelectedIndex = Math.Clamp(filteredIndex - 1, 0, _filteredScenes.Count - 1);
                UpdateConnectionLine();
            }
        }

        /// <summary>Обнуляет все переходы (обычные, Condition и Choice), указывавшие на удалённый узел.</summary>
        private void RemoveReferencesToScene(SceneModel removed)
        {
            foreach (var scene in Scenes)
            {
                if (scene.TargetSceneId == removed.Id)
                {
                    scene.TargetSceneId = "";
                    scene.TargetSceneName = "";
                }
                if (scene.TargetSceneIfTrueId == removed.Id)
                {
                    scene.TargetSceneIfTrueId = "";
                    scene.TargetSceneIfTrue = "";
                }
                if (scene.TargetSceneIfFalseId == removed.Id)
                {
                    scene.TargetSceneIfFalseId = "";
                    scene.TargetSceneIfFalse = "";
                }
                foreach (var choice in scene.Choices.Where(choice => choice.TargetSceneId == removed.Id))
                {
                    choice.TargetSceneId = "";
                    choice.TargetSceneName = "";
                }
            }
        }

        /// <summary>Обновляет диагностику и синхронизирует выделенную сцену с работающим окном предпросмотра.</summary>
        private void OnSceneSelectionChanged(object? sender, SelectionChangedEventArgs e)
        {
            UpdateSelectedSceneDiagnostics();
            if (!_suppressSelectionEngineUpdate && ScenesListBox.SelectedItem is SceneModel selected)
            {
                if (_isEngineRunning)
                    _activeRuntimeScene = selected;
                TriggerEngineUpdate(musicChanged: true);
            }
        }

        /// <summary>Передаёт новый размер шрифта диалога из ползунка Инспектора в C++ ядро.</summary>
        private void OnFontSizeChanged(object? sender, Avalonia.Controls.Primitives.RangeBaseValueChangedEventArgs e)
        {
            int size = (int)e.NewValue;
            if (FontSizeTxt != null) FontSizeTxt.Text = $"{size}px";
            QueueRuntimeAction(() => Engine.SetFontSize(size));
        }

        /// <summary>Передаёт новую громкость музыки из ползунка Инспектора в C++ ядро.</summary>
        public void OnVolumeChanged(object? sender, Avalonia.Controls.Primitives.RangeBaseValueChangedEventArgs e)
        {
            float volume = (float)e.NewValue;
            if (VolumeTxt != null) VolumeTxt.Text = $"{(int)volume}%";
            QueueRuntimeAction(() => Engine.SetMusicVolume(volume));
        }

        /// <summary>Передаёт новую скорость печатной машинки (знаков/с; 0 — мгновенно) в C++ ядро.</summary>
        private void OnTextRevealSpeedChanged(object? sender, Avalonia.Controls.Primitives.RangeBaseValueChangedEventArgs e)
        {
            float speed = (float)e.NewValue;
            if (TextRevealSpeedTxt is not null)
                TextRevealSpeedTxt.Text = speed <= 0 ? "Мгновенно" : $"{speed:0} знаков/с";
            QueueRuntimeAction(() => TrySetTextRevealSpeed(speed));
        }

        /// <summary>Безопасно вызывает <see cref="Engine.SetTextRevealSpeed"/> с защитой от устаревшей DLL.</summary>
        private void TrySetTextRevealSpeed(float speed)
        {
            if (!_nativeRevealApiSupported)
                return;

            try
            {
                Engine.SetTextRevealSpeed(speed);
            }
            catch (EntryPointNotFoundException)
            {
                _nativeRevealApiSupported = false;
                Dispatcher.UIThread.Post(() =>
                    SetProjectStatus("EngineCore.dll устарела: постепенный вывод текста недоступен. Пересоберите нативное ядро.", isError: true));
            }
        }

        /// <summary>Запускает плавное затухание фоновой музыки за 2 секунды.</summary>
        public void OnFadeOutClick(object? sender, RoutedEventArgs e)
        {
            QueueRuntimeAction(() => Engine.StartMusicFadeOut(2.0f));
        }

        /// <summary>Отправляет актуальные данные выбранной сцены в работающее окно SFML.</summary>
        private void TriggerEngineUpdate(bool musicChanged = false)
        {
            if (!_isEngineRunning || ScenesListBox.SelectedItem is not SceneModel selected) return;
            try
            {
                SendSceneToEngine(selected, musicChanged);
            }
            catch (InvalidOperationException ex)
            {
                SetProjectStatus(ex.Message, isError: true);
            }
        }

        /// <summary>Неизменяемый снимок всех полей сцены для безопасной передачи из UI-потока в поток SFML.</summary>
        private sealed record RuntimeSceneUpdate(
            string Background,
            string Text,
            string CharacterName,
            string CharacterSprite,
            float CharacterX,
            float CharacterY,
            string CharacterAnimation,
            string SecondaryCharacterSprite,
            float SecondaryCharacterX,
            float SecondaryCharacterY,
            string Weather,
            string? Choice1,
            string? Choice2,
            string? Choice3,
            string? Choice4,
            string Music,
            string NodeType,
            bool WasSeen,
            string WindowColor,
            string WindowAccentColor);

        /// <summary>Собирает потокобезопасный снимок сцены с подстановкой переменных и абсолютными путями к файлам.</summary>
        private RuntimeSceneUpdate CreateRuntimeSceneUpdate(SceneModel scene)
        {
            if (scene.Choices.Count > 4)
                throw new InvalidOperationException($"Сцена «{scene.Name}» содержит больше 4 вариантов; preview поддерживает максимум 4.");

            string? c1 = scene.Choices.Count > 0 ? ProcessTextVariables(scene.Choices[0].Text) : null;
            string? c2 = scene.Choices.Count > 1 ? ProcessTextVariables(scene.Choices[1].Text) : null;
            string? c3 = scene.Choices.Count > 2 ? ProcessTextVariables(scene.Choices[2].Text) : null;
            string? c4 = scene.Choices.Count > 3 ? ProcessTextVariables(scene.Choices[3].Text) : null;

            return new RuntimeSceneUpdate(
                ResolveAssetPath(scene.Background),
                ProcessTextVariables(scene.Text),
                scene.CharacterName ?? "",
                ResolveAssetPath(scene.CharacterSprite),
                scene.CharacterX,
                scene.CharacterY,
                scene.CharacterAnimation ?? "None",
                ResolveAssetPath(scene.SecondaryCharacterSprite),
                scene.SecondaryCharacterX,
                scene.SecondaryCharacterY,
                scene.Weather ?? "",
                c1,
                c2,
                c3,
                c4,
                ResolveAssetPath(scene.Music),
                scene.NodeType,
                _seenDialogueSceneIds.Contains(scene.Id),
                scene.WindowColor ?? "",
                scene.WindowAccentColor ?? "");
        }

        /// <summary>Преобразует относительный путь ресурса в абсолютный относительно папки текущего проекта.</summary>
        private string ResolveAssetPath(string? assetPath)
        {
            return ResolveAssetPathFrom(GetProjectAssetDirectory(), assetPath);
        }

        /// <summary>Возвращает базовую папку текущего проекта <c>.novel</c> (или папку приложения, если проект не сохранён).</summary>
        private string GetProjectAssetDirectory()
        {
            if (_currentProjectPath is null)
                return AppDomain.CurrentDomain.BaseDirectory;

            return Path.GetDirectoryName(_currentProjectPath) ?? AppDomain.CurrentDomain.BaseDirectory;
        }

        /// <summary>Разрешает путь к ресурсу относительно указанной директории проекта.</summary>
        private static string ResolveAssetPathFrom(string projectPath, string? assetPath)
        {
            if (string.IsNullOrWhiteSpace(assetPath))
                return "";

            if (Path.IsPathRooted(assetPath))
                return Path.GetFullPath(assetPath);

            return Path.GetFullPath(Path.Combine(projectPath, assetPath));
        }

        /// <summary>
        /// Проверяет и разрешает путь к аудиофайлу из Lua-скрипта, запрещая абсолютные пути и выход за пределы папки проекта (<c>..</c>).
        /// </summary>
        private static string ResolveLuaAssetPath(string projectPath, string assetPath)
        {
            if (string.IsNullOrWhiteSpace(assetPath))
                throw new InvalidOperationException("Lua media path cannot be empty.");
            if (Path.IsPathRooted(assetPath))
                throw new InvalidOperationException("Lua media paths must be relative to the project.");

            string fullProjectPath = Path.GetFullPath(projectPath);
            string resolvedPath = Path.GetFullPath(Path.Combine(fullProjectPath, assetPath));
            string relativePath = Path.GetRelativePath(fullProjectPath, resolvedPath);
            if (Path.IsPathRooted(relativePath)
                || relativePath == ".."
                || relativePath.StartsWith($"..{Path.DirectorySeparatorChar}", StringComparison.Ordinal)
                || relativePath.StartsWith($"..{Path.AltDirectorySeparatorChar}", StringComparison.Ordinal))
            {
                throw new InvalidOperationException("Lua media paths cannot escape the project directory.");
            }

            return resolvedPath;
        }

        /// <summary>Формирует снимок сцены и ставит его применение в очередь потока SFML.</summary>
        public void SendSceneToEngine(
            SceneModel scene,
            bool playMusic = false,
            bool recordHistory = false,
            bool? wasSeen = null)
        {
            if (scene is null || !_isEngineRunning) return;

            RuntimeSceneUpdate update = CreateRuntimeSceneUpdate(scene);
            if (wasSeen.HasValue)
                update = update with { WasSeen = wasSeen.Value };
            _runtimeActions.Enqueue(() => ApplySceneToEngine(update, playMusic, recordHistory));
        }

        /// <summary>Выполняет все P/Invoke-вызовы для отображения сцены (фон, 2 спрайта, погода, анимация, выборы, музыка).</summary>
        private static void ApplySceneToEngine(RuntimeSceneUpdate scene, bool playMusic, bool recordHistory)
        {
            Engine.UpdateScene(
                scene.Background,
                scene.Text,
                scene.CharacterName,
                scene.CharacterSprite,
                scene.CharacterX,
                scene.CharacterY);
            // Второй персонаж слегка затемняется, когда реплику произносит основной персонаж.
            bool hasSecondary = !string.IsNullOrEmpty(scene.SecondaryCharacterSprite);
            TrySetSecondaryCharacter(
                scene.SecondaryCharacterSprite,
                scene.SecondaryCharacterX,
                scene.SecondaryCharacterY,
                primaryDimmed: false,
                secondaryDimmed: hasSecondary && !string.IsNullOrEmpty(scene.CharacterSprite));
            if (!string.IsNullOrWhiteSpace(scene.Weather))
                TrySetWeather(scene.Weather);

            Engine.SetCharacterAnimation(scene.CharacterAnimation);
            TrySetWindowColors(scene.WindowColor, scene.WindowAccentColor);
            Engine.UpdateChoices(scene.Choice1, scene.Choice2, scene.Choice3, scene.Choice4);
            Engine.SetPlaybackState(scene.WasSeen, scene.NodeType == "Choice");
            if (recordHistory && scene.NodeType == "Dialogue")
                Engine.AddDialogueHistory(scene.CharacterName, scene.Text);

            if (playMusic && !string.IsNullOrEmpty(scene.Music))
                Engine.PlayMusic(scene.Music);
        }

        /// <summary>Безопасный вызов <see cref="Engine.SetSecondaryCharacter"/> (игнорируется на старой DLL).</summary>
        private static void TrySetSecondaryCharacter(string sprite, float x, float y, bool primaryDimmed, bool secondaryDimmed)
        {
            try { Engine.SetSecondaryCharacter(sprite, x, y, primaryDimmed, secondaryDimmed); }
            catch (EntryPointNotFoundException) { }
        }

        /// <summary>Безопасный вызов <see cref="Engine.SetWeather"/> (игнорируется на старой DLL).</summary>
        private static void TrySetWeather(string? weather)
        {
            try { Engine.SetWeather(weather ?? "None"); }
            catch (EntryPointNotFoundException) { }
        }

        /// <summary>Безопасный вызов <see cref="Engine.ShowToast"/> для показа всплывающих уведомлений.</summary>
        private static void TryShowToast(string title, string subtitle, bool isGold)
        {
            try { Engine.ShowToast(title, subtitle, isGold); }
            catch (EntryPointNotFoundException) { }
        }

        /// <summary>Безопасный вызов <see cref="Engine.StartPuzzle2D"/> для перехода в 2D пиксельный режим.</summary>
        private static void TryStartPuzzle2D(string spec, string title, string accent)
        {
            try { Engine.StartPuzzle2D(spec, title, accent); }
            catch (EntryPointNotFoundException) { }
        }

        /// <summary>Сохраняет список открытых достижений проекта в глобальный файл <c>*-achievements.json</c>.</summary>
        private void PersistAchievementsToDisk()
        {
            if (string.IsNullOrWhiteSpace(_currentProjectPath))
                return;
            try
            {
                string achPath = GameSaveService.GetAchievementsPath(_currentProjectPath);
                GameSaveService.SaveAchievements(achPath, _unlockedAchievements);
            }
            catch (Exception ex)
            {
                Console.WriteLine($"Не удалось сохранить достижения: {ex.Message}");
            }
        }

        /// <summary>Сбрасывает переменные, историю просмотров и Блокнот, после чего начинает новую игру с первого узла.</summary>
        private void StartNewGameFromMenu()
        {
            var firstScene = Scenes.FirstOrDefault();
            if (firstScene is null)
                return;

            GameVariables.Clear();
            _seenDialogueSceneIds.Clear();
            _notebookNotes.Clear();
            QueueRuntimeAction(() =>
            {
                Engine.ClearNotebook();
                TrySetMainMenuVisible(false);
            });
            NavigateToScene(firstScene);
        }

        /// <summary>Безопасный вызов <see cref="Engine.SetWindowColors"/> для цветового кодирования миров.</summary>
        private static void TrySetWindowColors(string windowColor, string accentColor)
        {
            try
            {
                Engine.SetWindowColors(windowColor, accentColor);
            }
            catch (EntryPointNotFoundException)
            {
            }
        }

        /// <summary>Безопасное переключение видимости Главного меню в C++ ядре.</summary>
        private static void TrySetMainMenuVisible(bool visible)
        {
            try
            {
                Engine.SetMainMenuVisible(visible);
            }
            catch (EntryPointNotFoundException)
            {
            }
        }

        /// <summary>Мгновенно применяет изменённые настройки Главного меню к открытому окну игры.</summary>
        private void OnMainMenuSettingsChanged(object? sender, RoutedEventArgs e)
        {
            if (!_isEngineRunning)
                return;

            var snapshot = CaptureMainMenuStyleSnapshot();
            QueueRuntimeAction(() => ApplyMainMenuStyleSnapshot(snapshot));
        }

        /// <summary>Снимает неизменяемый кортеж настроек Главного меню для передачи в поток SFML.</summary>
        private (string Title, string Subtitle, string Footer, string PanelHex, string AccentHex, string TitleHex) CaptureMainMenuStyleSnapshot()
        {
            string fallbackTitle = _currentProjectPath is not null
                ? Path.GetFileNameWithoutExtension(_currentProjectPath)
                : "Новая новелла";
            string title = string.IsNullOrWhiteSpace(MainMenuSettings.Title)
                ? fallbackTitle
                : MainMenuSettings.Title.Trim();
            return (
                title,
                MainMenuSettings.Subtitle?.Trim() ?? "",
                MainMenuSettings.FooterText?.Trim() ?? "",
                MainMenuSettings.BackgroundColor?.Trim() ?? "",
                MainMenuSettings.AccentColor?.Trim() ?? "",
                MainMenuSettings.TitleColor?.Trim() ?? "");
        }

        /// <summary>Применяет оформление Главного меню в нативном ядре (с откатом к <see cref="TrySetGameTitle"/> на старой DLL).</summary>
        private static void ApplyMainMenuStyleSnapshot(
            (string Title, string Subtitle, string Footer, string PanelHex, string AccentHex, string TitleHex) style)
        {
            try
            {
                Engine.SetMainMenuStyle(
                    style.Title,
                    style.Subtitle,
                    style.Footer,
                    style.PanelHex,
                    style.AccentHex,
                    style.TitleHex);
            }
            catch (EntryPointNotFoundException)
            {
                TrySetGameTitle(style.Title);
            }
        }

        /// <summary>Запасной способ передать только заголовок игры на старой версии DLL.</summary>
        private static void TrySetGameTitle(string title)
        {
            try
            {
                Engine.SetGameTitle(title);
            }
            catch (EntryPointNotFoundException)
            {
            }
        }

        /// <summary>Помещает делегат в потокобезопасную очередь выполнения внутри главного цикла SFML.</summary>
        private void QueueRuntimeAction(Action action)
        {
            if (_isEngineRunning)
                _runtimeActions.Enqueue(action);
        }

        /// <summary>
        /// Запускает игровое окно SFML в отдельном STA-потоке: валидирует проект, загружает профиль достижений,
        /// инициализирует C++ ядро и крутит цикл 60 FPS (<see cref="Engine.TickEngine"/>) с разбором очереди <c>_runtimeActions</c>.
        /// </summary>
        public void OnStartEngineClick(object? sender, RoutedEventArgs e)
        {
            if (_isEngineRunning || _engineThread?.IsAlive == true) return;
            if (!_nativeEngineAvailable)
            {
                string details = string.IsNullOrWhiteSpace(_nativeEngineLoadError) ? "" : $" ({_nativeEngineLoadError})";
                string message = $"Не удалось запустить preview: {NativeCoreLibraryName} или её зависимости отсутствуют. Соберите и разместите нативное ядро рядом с редактором.{details}";
                if (_isPlayerMode)
                    ShowPlayerError(message);
                else
                    SetProjectStatus(message, isError: true);
                return;
            }

            SceneModel? selected = _isPlayerMode
                ? Scenes.FirstOrDefault()
                : ScenesListBox.SelectedItem as SceneModel;
            if (selected is null)
            {
                if (_isPlayerMode)
                    ShowPlayerError("Нельзя запустить игру: в проекте нет сцен.");
                return;
            }

            if (_isPlayerMode)
                ScenesListBox.SelectedItem = selected;

            var errors = StoryProjectValidator.Validate(Scenes, GetProjectAssetDirectory())
                .Where(diagnostic => diagnostic.Severity == StoryDiagnosticSeverity.Error)
                .Select(diagnostic => diagnostic.Message)
                .ToArray();
            if (errors.Length > 0)
            {
                ShowPlayerError($"Нельзя запустить игру. Исправьте ошибки:{Environment.NewLine}{string.Join(Environment.NewLine, errors)}");
                return;
            }

            while (_runtimeActions.TryDequeue(out _)) { }

            int initialFontSize = (int)FontSizeSlider.Value;
            float textRevealSpeed = (float)TextRevealSpeedSlider.Value;
            RuntimeSceneUpdate initialScene = CreateRuntimeSceneUpdate(selected);
            _seenDialogueSceneIds.Clear();
            bool initialSceneWasSeen = selected.NodeType == "Dialogue"
                && !_seenDialogueSceneIds.Add(selected.Id);
            if (initialSceneWasSeen)
                initialScene = initialScene with { WasSeen = true };
            _activeRuntimeScene = selected;
            _isEngineRunning = true;

            var menuStyle = CaptureMainMenuStyleSnapshot();
            bool startWithMainMenu = _isPlayerMode;
            _notebookNotes.Clear();
            _unlockedAchievements.Clear();
            if (!string.IsNullOrWhiteSpace(_currentProjectPath))
            {
                string achPath = GameSaveService.GetAchievementsPath(_currentProjectPath);
                _unlockedAchievements.AddRange(GameSaveService.LoadAchievements(achPath));
            }
            var initialAchievementsSnapshot = _unlockedAchievements.ToList();

            Thread engineThread = new Thread(() =>
            {
                bool runtimeFailed = false;
                try
                {
                    Engine.InitEngine(1280, 720, menuStyle.Title, AppDomain.CurrentDomain.BaseDirectory);
                    ApplyMainMenuStyleSnapshot(menuStyle);
                    foreach (var ach in initialAchievementsSnapshot)
                        Engine.LoadAchievementSilent(ach.Id, ach.Title, ach.Description);
                    Engine.SetFontSize(initialFontSize);
                    TrySetTextRevealSpeed(textRevealSpeed);
                    Engine.SetGameUiState(_gameUiState);
                    if (startWithMainMenu)
                    {
                        ApplySceneToEngine(initialScene, playMusic: true, recordHistory: false);
                        TrySetMainMenuVisible(true);
                    }
                    else if (selected.NodeType is "Action" or "Condition")
                        Dispatcher.UIThread.Post(() => NavigateToScene(selected));
                    else
                        ApplySceneToEngine(initialScene, playMusic: true, recordHistory: false);

                    Stopwatch stopwatch = new Stopwatch();
                    stopwatch.Start();
                    float lastTime = 0f;

                    while (_isEngineRunning)
                    {
                        float currentTime = (float)stopwatch.Elapsed.TotalSeconds;
                        float deltaTime = currentTime - lastTime;
                        lastTime = currentTime;

                        while (_runtimeActions.TryDequeue(out var runtimeAction))
                        {
                            try
                            {
                                runtimeAction();
                            }
                            catch (Exception ex)
                            {
                                Console.WriteLine($"Ошибка команды Runtime: {ex.Message}");
                                Dispatcher.UIThread.Post(() =>
                                    SetProjectStatus($"Ошибка команды Runtime: {ex.Message}", isError: true));
                            }
                        }

                        bool shouldContinue = Engine.TickEngine(deltaTime);
                        ReportNativeErrors();
                        if (!shouldContinue)
                            break;
                    }
                }
                catch (Exception ex)
                {
                    runtimeFailed = true;
                    Console.WriteLine($"Ошибка Runtime: {ex.Message}");
                    Dispatcher.UIThread.Post(() => ShowPlayerError($"Ошибка Runtime: {ex.Message}"));
                }
                finally
                {
                    Engine.CloseEngine();
                    _isEngineRunning = false;
                    _activeRuntimeScene = null;
                    _engineThread = null;
                    while (_runtimeActions.TryDequeue(out _)) { }
                    if (_isPlayerMode && !runtimeFailed)
                        Dispatcher.UIThread.Post(ShutdownPlayerApplication);
                }
            });

            _engineThread = engineThread;
            engineThread.IsBackground = true;
            if (OperatingSystem.IsWindows()) engineThread.SetApartmentState(ApartmentState.STA);
            engineThread.Start();
        }

        /// <summary>Опрашивает буфер ошибок <c>EngineCore.dll</c> и пересылает сообщения о битых файлах в консоль/диалог.</summary>
        private void ReportNativeErrors()
        {
            if (!_nativeErrorApiSupported)
                return;

            try
            {
                int length = Engine.GetLastErrorMessage(_nativeErrorBuffer, _nativeErrorBuffer.Length);
                if (length <= 0)
                    return;

                int availableBytes = Math.Min(length, _nativeErrorBuffer.Length - 1);
                string message = Encoding.UTF8.GetString(_nativeErrorBuffer, 0, availableBytes);
                if (length > availableBytes)
                    message += " (сообщение обрезано)";
                Dispatcher.UIThread.Post(() => ShowRuntimeDiagnostic($"Ошибка ресурсов ядра: {message}"));
            }
            catch (EntryPointNotFoundException)
            {
                _nativeErrorApiSupported = false;
                Dispatcher.UIThread.Post(() =>
                    ShowRuntimeDiagnostic("EngineCore.dll устарела и не сообщает ошибки ресурсов. Пересоберите нативное ядро из текущего проекта."));
            }
        }

        /// <summary>Гарантированно закрывает окно диагностики и завершает процесс плеера без «зависших» окон.</summary>
        private void ShutdownPlayerApplication()
        {
            _isEngineRunning = false;
            if (_activeDiagnosticDialog is not null)
            {
                var dlg = _activeDiagnosticDialog;
                _activeDiagnosticDialog = null;
                _activeDiagnosticText = null;
                dlg.Close();
            }
            Close();
            if (Application.Current?.ApplicationLifetime is IClassicDesktopStyleApplicationLifetime desktop)
                desktop.Shutdown();
        }

        /// <summary>Выводит сообщение об ошибке в консоль редактора, а в режиме плеера показывает единое окно ошибки (без спама).</summary>
        private void ShowRuntimeDiagnostic(string message)
        {
            SetProjectStatus(message, isError: true);
            if (!_isPlayerMode)
                return;

            // Не дублируем подряд одинаковые строки и ограничиваем список 8 последними ошибками.
            if (!_diagnosticLines.Contains(message))
                _diagnosticLines.Add(message);
            while (_diagnosticLines.Count > 8)
                _diagnosticLines.RemoveAt(0);

            string combinedText = string.Join(Environment.NewLine + Environment.NewLine, _diagnosticLines);
            if (_activeDiagnosticDialog is not null && _activeDiagnosticText is not null)
            {
                _activeDiagnosticText.Text = combinedText;
                _activeDiagnosticDialog.Activate();
                return;
            }

            var textBlock = new TextBlock { Text = combinedText, TextWrapping = TextWrapping.Wrap };
            var exitGameButton = new Button { Content = "Выйти из игры" };
            var closeButton = new Button { Content = "Закрыть" };
            var buttonsRow = new StackPanel
            {
                Orientation = Avalonia.Layout.Orientation.Horizontal,
                HorizontalAlignment = Avalonia.Layout.HorizontalAlignment.Right,
                Spacing = 10,
                Children = { exitGameButton, closeButton }
            };
            var dialog = new Window
            {
                Title = "Ошибка игры",
                Width = 560,
                Height = 260,
                CanResize = true,
                WindowStartupLocation = WindowStartupLocation.CenterScreen,
                Content = new DockPanel
                {
                    Margin = new Thickness(20),
                    Children =
                    {
                        buttonsRow,
                        new ScrollViewer { Content = textBlock, Margin = new Thickness(0, 0, 0, 14) }
                    }
                }
            };
            DockPanel.SetDock(buttonsRow, Dock.Bottom);
            _activeDiagnosticDialog = dialog;
            _activeDiagnosticText = textBlock;
            dialog.Closed += (_, _) =>
            {
                _activeDiagnosticDialog = null;
                _activeDiagnosticText = null;
                _diagnosticLines.Clear();
            };
            closeButton.Click += (_, _) => dialog.Close();
            exitGameButton.Click += (_, _) => ShutdownPlayerApplication();
            dialog.Show();
        }

        /// <summary>В случае критической ошибки в режиме <c>--play</c> снова показывает окно, чтобы пользователь увидел текст ошибки.</summary>
        private void ShowPlayerError(string message)
        {
            SetProjectStatus(message, isError: true);
            if (!_isPlayerMode)
                return;

            Opacity = 1;
            ShowInTaskbar = true;
            WindowState = WindowState.Normal;
            Show();
        }

        /// <summary>Подставляет значения переменных вида <c>{Shards}</c> в текст реплики или варианта выбора.</summary>
        private string ProcessTextVariables(string rawText)
        {
            return StoryRuntimeLogic.SubstituteTextVariables(rawText, GameVariables);
        }

        /// <summary>Сигнализирует потоку SFML о необходимости остановить игровой цикл и закрыть окно.</summary>
        public void OnStopEngineClick(object? sender, RoutedEventArgs e) => _isEngineRunning = false;

        /// <summary>Сохраняет раскладку редактора и корректно освобождает аудио, битмапы и игровой поток при закрытии окна.</summary>
        protected override void OnClosing(WindowClosingEventArgs e)
        {
            SaveWorkspaceSettings();
            StopAssetAudio();
            DisposeAssetPreviewBitmap();
            _isEngineRunning = false;
            base.OnClosing(e);
        }
    }
}