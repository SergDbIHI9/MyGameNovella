using System;
using System.Collections.ObjectModel;
using System.ComponentModel;
using System.Runtime.CompilerServices;
using System.Text.Json.Serialization;

namespace EngineEditor.Models
{
    /// <summary>
    /// Модель одного узла графа истории в редакторе и в файле проекта <c>.novel</c>.
    /// Реализует <see cref="INotifyPropertyChanged"/> для мгновенного обновления холста и Инспектора Avalonia UI.
    /// </summary>
    public class SceneModel : INotifyPropertyChanged
    {
        // --- Базовые поля сцены ---
        private string _name = "Диалог";
        private string _characterAnimation = "None";
        private string _characterName = "Персонаж";
        private string _text = "Текст реплики...";
        private string _headerColor = "#6478E8";
        private string _background = "";
        private string _characterSprite = "";
        private float _characterX = 50f;
        private float _characterY = 100f;
        private string _music = "";
        private double _x = 200;
        private double _y = 200;
        private string _nodeType = "Dialogue";
        private string _targetSceneName = "";
        private string _targetSceneId = "";
        private string _targetSceneIfTrueId = "";
        private string _targetSceneIfFalseId = "";
        private string _systemCommand = "";
        private string _luaScript = "";
        private string _conditionVariable = "";
        private string _conditionOperator = "==";
        private string _conditionValue = "";
        private string _targetSceneIfTrue = "";
        private string _targetSceneIfFalse = "";
        private string _windowColor = "";
        private string _windowAccentColor = "";

        // --- Новые поля v0.9.4: второй персонаж, погода и 2D-головоломка ---
        private string _secondaryCharacterSprite = "";
        private float _secondaryCharacterX = 820f;
        private float _secondaryCharacterY = 90f;
        private string _weather = "";
        private string _puzzlePreset = "";
        private string _puzzleTitle = "";
        private string _puzzleConfig = "";
        private string _puzzleSecretVar = "";

        /// <summary>Уникальный стабильный идентификатор узла (GUID), используемый для надёжных переходов.</summary>
        public string Id { get; set; } = Guid.NewGuid().ToString();

        /// <summary>Отображаемое название узла в иерархии и на шапке карточки графа.</summary>
        public string Name
        {
            get => _name;
            set { _name = value; OnPropertyChanged(); }
        }

        /// <summary>Тип анимации появления основного спрайта: None, FadeIn, SlideLeft, SlideRight, Bounce.</summary>
        public string CharacterAnimation
        {
            get => _characterAnimation;
            set { _characterAnimation = value; OnPropertyChanged(); }
        }

        /// <summary>Имя говорящего персонажа, отображаемое в табличке над диалоговым окном.</summary>
        public string CharacterName
        {
            get => _characterName;
            set { _characterName = value; OnPropertyChanged(); }
        }

        /// <summary>Основной текст реплики (поддерживает подстановку числовых переменных вида <c>{Shards}</c>).</summary>
        public string Text
        {
            get => _text;
            set { _text = value; OnPropertyChanged(); }
        }

        /// <summary>Цвет шапки карточки узла на графе редактора (#RRGGBB).</summary>
        public string HeaderColor
        {
            get => _headerColor;
            set { _headerColor = value; OnPropertyChanged(); }
        }

        /// <summary>Индивидуальный цвет фона диалогового окна на сцене (#RRGGBB; пусто — тема по умолчанию).</summary>
        public string WindowColor
        {
            get => _windowColor;
            set { _windowColor = value; OnPropertyChanged(); }
        }

        /// <summary>Индивидуальный акцентный цвет рамок и имени говорящего (#RRGGBB; пусто — тема по умолчанию).</summary>
        public string WindowAccentColor
        {
            get => _windowAccentColor;
            set { _windowAccentColor = value; OnPropertyChanged(); }
        }

        // --- Поля для узла ветвления (Condition) ---

        /// <summary>Имя числовой переменной для проверки (например, <c>Shards</c> или <c>Paranoia</c>).</summary>
        public string ConditionVariable
        {
            get => _conditionVariable;
            set { _conditionVariable = value; OnPropertyChanged(); }
        }

        /// <summary>Оператор сравнения: ==, !=, &gt;, &lt;, &gt;=, &lt;=.</summary>
        public string ConditionOperator
        {
            get => _conditionOperator;
            set { _conditionOperator = value; OnPropertyChanged(); }
        }

        /// <summary>Целевое числовое значение для сравнения (в инвариантной культуре, точка как разделитель).</summary>
        public string ConditionValue
        {
            get => _conditionValue;
            set { _conditionValue = value; OnPropertyChanged(); }
        }

        /// <summary>Имя целевой сцены, если условие выполнилось (True).</summary>
        public string TargetSceneIfTrue
        {
            get => _targetSceneIfTrue;
            set { _targetSceneIfTrue = value; OnPropertyChanged(); }
        }

        /// <summary>Имя целевой сцены, если условие НЕ выполнилось (False).</summary>
        public string TargetSceneIfFalse
        {
            get => _targetSceneIfFalse;
            set { _targetSceneIfFalse = value; OnPropertyChanged(); }
        }

        /// <summary>Стабильный ID целевой сцены ветви True.</summary>
        public string TargetSceneIfTrueId { get => _targetSceneIfTrueId; set { _targetSceneIfTrueId = value; OnPropertyChanged(); } }

        /// <summary>Стабильный ID целевой сцены ветви False.</summary>
        public string TargetSceneIfFalseId { get => _targetSceneIfFalseId; set { _targetSceneIfFalseId = value; OnPropertyChanged(); } }

        // --- Ресурсы и визуальные параметры сцены ---

        /// <summary>Относительный путь к изображению фона (например, <c>Assets/bg_school.png</c>).</summary>
        public string Background
        {
            get => _background;
            set { _background = value; OnPropertyChanged(); }
        }

        /// <summary>Относительный путь к PNG-спрайту основного (говорящего) персонажа.</summary>
        public string CharacterSprite
        {
            get => _characterSprite;
            set { _characterSprite = value; OnPropertyChanged(); }
        }

        /// <summary>Координата X основного персонажа в окне 1280×720.</summary>
        public float CharacterX
        {
            get => _characterX;
            set { _characterX = value; OnPropertyChanged(); }
        }

        /// <summary>Координата Y основного персонажа в окне 1280×720.</summary>
        public float CharacterY
        {
            get => _characterY;
            set { _characterY = value; OnPropertyChanged(); }
        }

        /// <summary>Относительный путь к PNG-спрайту второго персонажа на экране (пусто — отображается только один).</summary>
        public string SecondaryCharacterSprite
        {
            get => _secondaryCharacterSprite;
            set { _secondaryCharacterSprite = value ?? ""; OnPropertyChanged(); }
        }

        /// <summary>Координата X второго персонажа (по умолчанию правая часть экрана — 820).</summary>
        public float SecondaryCharacterX
        {
            get => _secondaryCharacterX;
            set { _secondaryCharacterX = value; OnPropertyChanged(); }
        }

        /// <summary>Координата Y второго персонажа (по умолчанию 90).</summary>
        public float SecondaryCharacterY
        {
            get => _secondaryCharacterY;
            set { _secondaryCharacterY = value; OnPropertyChanged(); }
        }

        /// <summary>Погодный эффект сцены: пусто (без изменений), None, Rain, Fog, Fireflies или Shards.</summary>
        public string Weather
        {
            get => _weather;
            set { _weather = value ?? ""; OnPropertyChanged(); }
        }

        /// <summary>Относительный путь к фоновой музыке, запускаемой на этой сцене.</summary>
        public string Music
        {
            get => _music;
            set { _music = value; OnPropertyChanged(); }
        }

        // --- Позиция узла на графе редактора ---

        /// <summary>Горизонтальная координата карточки узла на холсте графа.</summary>
        public double X
        {
            get => _x;
            set { _x = value; OnPropertyChanged(); }
        }

        /// <summary>Вертикальная координата карточки узла на холсте графа.</summary>
        public double Y
        {
            get => _y;
            set { _y = value; OnPropertyChanged(); }
        }

        /// <summary>Тип узла: <c>Dialogue</c>, <c>Choice</c>, <c>Action</c>, <c>Condition</c> или <c>Exploration</c>.</summary>
        public string NodeType
        {
            get => _nodeType;
            set { _nodeType = value; OnPropertyChanged(); }
        }

        /// <summary>Имя следующей сцены для прямого перехода (используется в Dialogue, Action и Exploration).</summary>
        public string TargetSceneName
        {
            get => _targetSceneName;
            set { _targetSceneName = value; OnPropertyChanged(); }
        }

        /// <summary>Стабильный ID следующей сцены для прямого перехода.</summary>
        public string TargetSceneId
        {
            get => _targetSceneId;
            set { _targetSceneId = value; OnPropertyChanged(); }
        }

        /// <summary>Системная команда узла Action (например, <c>NoteAdd: Юна | Факт</c> или <c>Weather: Rain</c>).</summary>
        public string SystemCommand
        {
            get => _systemCommand;
            set { _systemCommand = value; OnPropertyChanged(); }
        }

        /// <summary>Опциональный Lua-скрипт узла Action, выполняемый в песочнице MoonSharp.</summary>
        public string LuaScript
        {
            get => _luaScript;
            set { _luaScript = value; OnPropertyChanged(); }
        }

        // --- Поля для узла 2D-головоломки (Exploration) ---

        /// <summary>Пресет 2D-карты: <c>yuna_room</c>, <c>misty_shrine</c>, <c>glass_labyrinth</c> или <c>custom</c>.</summary>
        public string PuzzlePreset
        {
            get => _puzzlePreset;
            set { _puzzlePreset = value ?? ""; OnPropertyChanged(); }
        }

        /// <summary>Заголовок 2D-комнаты, отображаемый в верхней панели HUD.</summary>
        public string PuzzleTitle
        {
            get => _puzzleTitle;
            set { _puzzleTitle = value ?? ""; OnPropertyChanged(); }
        }

        /// <summary>Текстовая конфигурация кастомной 2D-карты (используется, если <see cref="PuzzlePreset"/> == <c>custom</c>).</summary>
        public string PuzzleConfig
        {
            get => _puzzleConfig;
            set { _puzzleConfig = value ?? ""; OnPropertyChanged(); }
        }

        /// <summary>Имя числовой переменной, в которую после прохождения комнаты запишется число найденных секретных улик.</summary>
        public string PuzzleSecretVar
        {
            get => _puzzleSecretVar;
            set { _puzzleSecretVar = value ?? ""; OnPropertyChanged(); }
        }

        /// <summary>Список вариантов ответа (до 4) для узла типа Choice.</summary>
        public ObservableCollection<ChoiceModel> Choices { get; set; } = new ObservableCollection<ChoiceModel>();

        /// <summary>Служебный список диагностических сообщений для Инспектора (не сериализуется в .novel).</summary>
        [JsonIgnore]
        public ObservableCollection<string> SelectedSceneDiagnostics { get; } = new();

        public event PropertyChangedEventHandler? PropertyChanged;

        /// <summary>Уведомляет привязки Avalonia UI об изменении свойства модели.</summary>
        protected void OnPropertyChanged([CallerMemberName] string? propertyName = null)
        {
            PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
        }
    }
}
