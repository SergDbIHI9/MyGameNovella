using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace EngineEditor.Models
{
    /// <summary>
    /// Настройки оформления Главного меню новеллы (тексты и HEX-цвета),
    /// сохраняемые внутри файла проекта <c>.novel</c>.
    /// </summary>
    public sealed class MainMenuSettings : INotifyPropertyChanged
    {
        private string _title = "";
        private string _subtitle = "";
        private string _footerText = "";
        private string _backgroundColor = "";
        private string _accentColor = "";
        private string _titleColor = "";

        /// <summary>Крупный заголовок игры на экране Главного меню.</summary>
        public string Title
        {
            get => _title;
            set { _title = value ?? ""; OnPropertyChanged(); }
        }

        /// <summary>Подзаголовок/слоган под названием игры.</summary>
        public string Subtitle
        {
            get => _subtitle;
            set { _subtitle = value ?? ""; OnPropertyChanged(); }
        }

        /// <summary>Нижняя строка подписи (например, версия или название новеллы).</summary>
        public string FooterText
        {
            get => _footerText;
            set { _footerText = value ?? ""; OnPropertyChanged(); }
        }

        /// <summary>Цвет фона панели меню в формате <c>#RRGGBB</c> (пусто — палитра по умолчанию).</summary>
        public string BackgroundColor
        {
            get => _backgroundColor;
            set { _backgroundColor = value ?? ""; OnPropertyChanged(); }
        }

        /// <summary>Акцентный цвет кнопок, рамок и выделений в формате <c>#RRGGBB</c>.</summary>
        public string AccentColor
        {
            get => _accentColor;
            set { _accentColor = value ?? ""; OnPropertyChanged(); }
        }

        /// <summary>Цвет текста заголовка в формате <c>#RRGGBB</c>.</summary>
        public string TitleColor
        {
            get => _titleColor;
            set { _titleColor = value ?? ""; OnPropertyChanged(); }
        }

        /// <summary>Копирует все поля оформления из другого экземпляра настроек.</summary>
        public void CopyFrom(MainMenuSettings? other)
        {
            Title = other?.Title ?? "";
            Subtitle = other?.Subtitle ?? "";
            FooterText = other?.FooterText ?? "";
            BackgroundColor = other?.BackgroundColor ?? "";
            AccentColor = other?.AccentColor ?? "";
            TitleColor = other?.TitleColor ?? "";
        }

        public event PropertyChangedEventHandler? PropertyChanged;

        /// <summary>Уведомляет привязки Avalonia UI об изменении свойства.</summary>
        private void OnPropertyChanged([CallerMemberName] string? propertyName = null) =>
            PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
    }

    /// <summary>
    /// Корневой JSON-документ проекта <c>.novel</c>: версия формата, настройки меню и список узлов.
    /// </summary>
    public sealed class ProjectDocument
    {
        public int FormatVersion { get; set; } = ProjectFileService.CurrentFormatVersion;
        public MainMenuSettings? MainMenu { get; set; }
        public List<SceneModel> Scenes { get; set; } = new();
    }

    /// <summary>
    /// Сервис сериализации, десериализации, миграции и нормализации проектов <c>.novel</c>.
    /// Обеспечивает обратную совместимость со старыми файлами (массив сцен без обёртки)
    /// и синхронизацию пар <c>TargetSceneId</c> / <c>TargetSceneName</c>.
    /// </summary>
    public static class ProjectFileService
    {
        /// <summary>Текущая поддерживаемая версия схемы файла проекта.</summary>
        public const int CurrentFormatVersion = 1;

        private static readonly JsonSerializerOptions SerializerOptions = new()
        {
            PropertyNameCaseInsensitive = true,
            PropertyNamingPolicy = JsonNamingPolicy.CamelCase,
            WriteIndented = true,
            DefaultIgnoreCondition = JsonIgnoreCondition.Never
        };

        /// <summary>Загружает только список сцен из JSON-строки проекта.</summary>
        public static List<SceneModel> Load(string json) => LoadDocument(json).Scenes;

        /// <summary>
        /// Разбирает JSON-текст файла <c>.novel</c>, проверяет версию формата,
        /// при необходимости мигрирует устаревший массив сцен и нормализует все переходы.
        /// </summary>
        public static ProjectDocument LoadDocument(string json)
        {
            // Удаляем возможный UTF-8 BOM, который иногда добавляют текстовые редакторы Windows.
            json = (json ?? "").TrimStart('\uFEFF');
            using var parsed = JsonDocument.Parse(json);
            List<SceneModel>? scenes;
            MainMenuSettings? mainMenu = null;
            var isLegacy = parsed.RootElement.ValueKind == JsonValueKind.Array;

            if (isLegacy)
            {
                // Устаревший формат: корень файла — просто массив сцен.
                scenes = JsonSerializer.Deserialize<List<SceneModel>>(json, SerializerOptions);
            }
            else if (parsed.RootElement.ValueKind == JsonValueKind.Object)
            {
                // Современный формат: объект с обязательным полем formatVersion.
                var hasVersion = parsed.RootElement.EnumerateObject()
                    .Any(property => string.Equals(property.Name, "formatVersion", StringComparison.OrdinalIgnoreCase));
                if (!hasVersion)
                    throw new InvalidOperationException("The project document is missing its formatVersion.");

                var document = JsonSerializer.Deserialize<ProjectDocument>(json, SerializerOptions)
                    ?? throw new InvalidOperationException("The project document is empty.");
                if (document.FormatVersion != CurrentFormatVersion)
                {
                    throw new InvalidOperationException(
                        $"Unsupported project format version {document.FormatVersion}. This editor supports version {CurrentFormatVersion}.");
                }

                scenes = document.Scenes;
                mainMenu = document.MainMenu;
            }
            else
            {
                throw new InvalidOperationException("A project must be a project document or a legacy scene array.");
            }

            if (scenes is null)
                throw new InvalidOperationException("The project does not contain a scene list.");

            ValidateAndNormalize(scenes, migrateMissingIds: isLegacy);
            return new ProjectDocument
            {
                FormatVersion = CurrentFormatVersion,
                MainMenu = mainMenu ?? new MainMenuSettings(),
                Scenes = scenes
            };
        }

        /// <summary>
        /// Проверяет целостность графа и сериализует проект в форматированный JSON.
        /// </summary>
        public static string Save(IEnumerable<SceneModel> sourceScenes, MainMenuSettings? mainMenu = null)
        {
            var scenes = sourceScenes.ToList();
            ValidateAndNormalize(scenes, migrateMissingIds: false);
            return JsonSerializer.Serialize(
                new ProjectDocument { MainMenu = mainMenu ?? new MainMenuSettings(), Scenes = scenes },
                SerializerOptions);
        }

        /// <summary>
        /// Проверяет обязательные поля сцен, уникальность ID и синхронизирует все ссылки
        /// переходов между узлами (чтобы ID и имя цели всегда соответствовали друг другу).
        /// </summary>
        private static void ValidateAndNormalize(IList<SceneModel> scenes, bool migrateMissingIds)
        {
            if (scenes.Count == 0)
                throw new InvalidOperationException("A project must contain at least one scene.");

            for (var index = 0; index < scenes.Count; index++)
            {
                var scene = scenes[index];
                if (scene is null)
                    throw new InvalidOperationException($"Scene {index + 1} is null.");
                if (string.IsNullOrWhiteSpace(scene.Name))
                    throw new InvalidOperationException($"Scene {index + 1} must have a name.");
                if (migrateMissingIds && string.IsNullOrWhiteSpace(scene.Id))
                    scene.Id = Guid.NewGuid().ToString();
                if (string.IsNullOrWhiteSpace(scene.Id))
                    throw new InvalidOperationException($"Scene '{scene.Name}' is missing its stable ID.");
                scene.Choices ??= new System.Collections.ObjectModel.ObservableCollection<ChoiceModel>();
            }

            // Проверяем, что в проекте нет двух сцен с одинаковым стабильным ID.
            var duplicateId = scenes.GroupBy(scene => scene.Id, StringComparer.Ordinal)
                .FirstOrDefault(group => group.Count() > 1);
            if (duplicateId is not null)
                throw new InvalidOperationException($"Duplicate scene ID '{duplicateId.Key}'.");

            var byId = scenes.ToDictionary(scene => scene.Id, StringComparer.Ordinal);
            var byName = scenes.GroupBy(scene => scene.Name, StringComparer.Ordinal)
                .ToDictionary(group => group.Key, group => group.ToList(), StringComparer.Ordinal);

            // Нормализуем основной переход, ветви Condition и все варианты Choice.
            foreach (var scene in scenes)
            {
                NormalizeReference(scene.Name, scene.TargetSceneName, scene.TargetSceneId,
                    byName, byId, (id, name) => { scene.TargetSceneId = id; scene.TargetSceneName = name; });
                NormalizeReference(scene.Name, scene.TargetSceneIfTrue, scene.TargetSceneIfTrueId,
                    byName, byId, (id, name) => { scene.TargetSceneIfTrueId = id; scene.TargetSceneIfTrue = name; });
                NormalizeReference(scene.Name, scene.TargetSceneIfFalse, scene.TargetSceneIfFalseId,
                    byName, byId, (id, name) => { scene.TargetSceneIfFalseId = id; scene.TargetSceneIfFalse = name; });

                foreach (var choice in scene.Choices)
                {
                    if (choice is null)
                        throw new InvalidOperationException($"Scene '{scene.Name}' contains a null choice.");
                    NormalizeReference(scene.Name, choice.TargetSceneName, choice.TargetSceneId,
                        byName, byId, (id, name) => { choice.TargetSceneId = id; choice.TargetSceneName = name; });
                }
            }
        }

        /// <summary>
        /// Разрешает одну ссылку перехода (приоритет у <paramref name="targetId"/>,
        /// запасной вариант — поиск по уникальному имени <paramref name="targetName"/>)
        /// и записывает актуальную пару (ID, Name) обратно в модель.
        /// </summary>
        private static void NormalizeReference(
            string sourceName,
            string targetName,
            string targetId,
            IReadOnlyDictionary<string, List<SceneModel>> byName,
            IReadOnlyDictionary<string, SceneModel> byId,
            Action<string, string> setReference)
        {
            if (string.IsNullOrWhiteSpace(targetId) && string.IsNullOrWhiteSpace(targetName))
            {
                setReference("", "");
                return;
            }

            if (!string.IsNullOrWhiteSpace(targetId))
            {
                if (!byId.TryGetValue(targetId, out var target))
                    throw new InvalidOperationException($"Scene '{sourceName}' references unknown scene ID '{targetId}'.");
                setReference(target.Id, target.Name);
                return;
            }

            if (!byName.TryGetValue(targetName, out var matches))
                throw new InvalidOperationException($"Scene '{sourceName}' references unknown scene '{targetName}'.");
            if (matches.Count != 1)
                throw new InvalidOperationException(
                    $"Scene '{sourceName}' references the ambiguous scene name '{targetName}'. Use unique scene names to migrate this project.");

            setReference(matches[0].Id, matches[0].Name);
        }
    }
}
