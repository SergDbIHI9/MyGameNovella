using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

namespace EngineEditor.Models;

/// <summary>
/// Одна сохранённая запись Блокнота расследования (персонаж, текст улики и признак зачёркивания).
/// </summary>
public sealed class NotebookNoteSaveEntry
{
    public string Character { get; set; } = "";
    public string Text { get; set; } = "";
    public bool Crossed { get; set; }
}

/// <summary>
/// Одна запись открытого внутриигрового достижения (сохраняется глобально на проект).
/// </summary>
public sealed class AchievementSaveEntry
{
    public string Id { get; set; } = "";
    public string Title { get; set; } = "";
    public string Description { get; set; } = "";
}

/// <summary>
/// Полный снимок состояния прохождения в одном слоте сохранения.
/// </summary>
public sealed class GameSaveData
{
    /// <summary>Версия формата файла сохранения (текущая — 1).</summary>
    public int FormatVersion { get; set; } = 1;
    /// <summary>Стабильный ID сцены, на которой игрок сохранился.</summary>
    public string SceneId { get; set; } = "";
    /// <summary>Значения всех сюжетных числовых переменных на момент сохранения.</summary>
    public Dictionary<string, float> Variables { get; set; } = new(StringComparer.Ordinal);
    /// <summary>Список ID уже просмотренных сцен (используется режимом Skip).</summary>
    public List<string> SeenSceneIds { get; set; } = new();
    /// <summary>Состояние всех карточек Блокнота расследования (включая зачёркнутые факты).</summary>
    public List<NotebookNoteSaveEntry> NotebookNotes { get; set; } = new();
    /// <summary>Метка времени сохранения в UTC.</summary>
    public DateTimeOffset SavedAtUtc { get; set; }
}

/// <summary>
/// Сервис управления 6 слотами сохранений и глобальным профилем достижений.
/// Все записи выполняются атомарно (через временный <c>.tmp</c>-файл и <see cref="File.Move"/>),
/// чтобы сбой питания или закрытие окна не повредили сохранённый прогресс.
/// </summary>
public static class GameSaveService
{
    /// <summary>Количество слотов сохранения в игровом меню (слот 0 также используется для AutoSave и F5).</summary>
    public const int SlotCount = 6;

    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        PropertyNamingPolicy = JsonNamingPolicy.CamelCase,
        WriteIndented = true
    };

    /// <summary>
    /// Вычисляет уникальный путь к файлу базового слота (слот 1) в <c>%LOCALAPPDATA%\MyGameNovella\Saves</c>.
    /// Добавляет короткий SHA-256 хэш от полного пути <c>.novel</c>, чтобы разные копии проекта не перезаписывали друг друга.
    /// </summary>
    public static string GetDefaultSavePath(string projectFilePath)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(projectFilePath);
        string fullPath = Path.GetFullPath(projectFilePath);
        string localAppData = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
        if (string.IsNullOrWhiteSpace(localAppData))
            throw new InvalidOperationException("The local application data directory is unavailable.");

        // Очищаем имя проекта от символов, недопустимых в именах файлов Windows.
        string projectName = Path.GetFileNameWithoutExtension(fullPath);
        foreach (char invalidCharacter in Path.GetInvalidFileNameChars())
            projectName = projectName.Replace(invalidCharacter, '_');
        if (string.IsNullOrWhiteSpace(projectName))
            projectName = "Game";

        string identity = Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(fullPath.ToUpperInvariant()))[..8])
            .ToLowerInvariant();
        return Path.Combine(localAppData, "MyGameNovella", "Saves", $"{projectName}-{identity}.json");
    }

    /// <summary>Возвращает путь к файлу указанного слота сохранения (<c>0..5</c>).</summary>
    public static string GetSlotSavePath(string projectFilePath, int slotIndex)
    {
        if (slotIndex is < 0 or >= SlotCount)
            throw new ArgumentOutOfRangeException(nameof(slotIndex));

        string defaultPath = GetDefaultSavePath(projectFilePath);
        return slotIndex == 0
            ? defaultPath
            : Path.Combine(
                Path.GetDirectoryName(defaultPath)!,
                $"{Path.GetFileNameWithoutExtension(defaultPath)}-slot-{slotIndex + 1}.json");
    }

    /// <summary>
    /// Сохраняет текущее состояние игры (сцену, переменные, просмотренные узлы и Блокнот)
    /// в указанный файл слота с атомарной заменой.
    /// </summary>
    public static void Save(
        string saveFilePath,
        string sceneId,
        IReadOnlyDictionary<string, float> variables,
        IEnumerable<string>? seenSceneIds = null,
        IEnumerable<NotebookNoteSaveEntry>? notebookNotes = null)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(saveFilePath);
        ArgumentException.ThrowIfNullOrWhiteSpace(sceneId);

        // Защищаем файл сохранения от некорректных имён переменных и NaN/Infinity.
        var copiedVariables = new Dictionary<string, float>(StringComparer.Ordinal);
        foreach (var (name, value) in variables)
        {
            if (string.IsNullOrWhiteSpace(name) || !float.IsFinite(value))
                throw new InvalidDataException("Game saves require named variables with finite values.");
            copiedVariables.Add(name, value);
        }

        // Фильтруем и клонируем записи Блокнота расследования.
        var copiedNotes = new List<NotebookNoteSaveEntry>();
        if (notebookNotes is not null)
        {
            foreach (var note in notebookNotes)
            {
                if (!string.IsNullOrWhiteSpace(note.Character) && !string.IsNullOrWhiteSpace(note.Text))
                {
                    copiedNotes.Add(new NotebookNoteSaveEntry
                    {
                        Character = note.Character,
                        Text = note.Text,
                        Crossed = note.Crossed
                    });
                }
            }
        }

        var data = new GameSaveData
        {
            SceneId = sceneId,
            Variables = copiedVariables,
            SeenSceneIds = seenSceneIds?.Where(id => !string.IsNullOrWhiteSpace(id)).Distinct(StringComparer.Ordinal).ToList()
                ?? new List<string>(),
            NotebookNotes = copiedNotes,
            SavedAtUtc = DateTimeOffset.UtcNow
        };
        string fullPath = Path.GetFullPath(saveFilePath);
        string directory = Path.GetDirectoryName(fullPath)
            ?? throw new InvalidOperationException("The save file path has no parent directory.");
        Directory.CreateDirectory(directory);

        // Атомарная запись: сначала пишем в .tmp, затем мгновенно подменяем основной файл.
        string temporaryPath = fullPath + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            File.WriteAllText(temporaryPath, JsonSerializer.Serialize(data, JsonOptions), new UTF8Encoding(false));
            File.Move(temporaryPath, fullPath, overwrite: true);
        }
        finally
        {
            if (File.Exists(temporaryPath))
                File.Delete(temporaryPath);
        }
    }

    /// <summary>Возвращает путь к глобальному файлу достижений (<c>*-achievements.json</c>) для проекта.</summary>
    public static string GetAchievementsPath(string projectFilePath)
    {
        string defaultPath = GetDefaultSavePath(projectFilePath);
        return Path.Combine(
            Path.GetDirectoryName(defaultPath)!,
            $"{Path.GetFileNameWithoutExtension(defaultPath)}-achievements.json");
    }

    /// <summary>
    /// Сохраняет список открытых достижений (с дедупликацией по ID) в глобальный файл профиля.
    /// </summary>
    public static void SaveAchievements(string achievementsFilePath, IEnumerable<AchievementSaveEntry> achievements)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(achievementsFilePath);
        var list = achievements
            .Where(a => !string.IsNullOrWhiteSpace(a.Id) && !string.IsNullOrWhiteSpace(a.Title))
            .GroupBy(a => a.Id, StringComparer.Ordinal)
            .Select(g => g.First())
            .ToList();

        string fullPath = Path.GetFullPath(achievementsFilePath);
        string directory = Path.GetDirectoryName(fullPath)
            ?? throw new InvalidOperationException("The achievements file path has no parent directory.");
        Directory.CreateDirectory(directory);

        string temporaryPath = fullPath + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            File.WriteAllText(temporaryPath, JsonSerializer.Serialize(list, JsonOptions), new UTF8Encoding(false));
            File.Move(temporaryPath, fullPath, overwrite: true);
        }
        finally
        {
            if (File.Exists(temporaryPath))
                File.Delete(temporaryPath);
        }
    }

    /// <summary>
    /// Загружает ранее открытые достижения с диска. При отсутствии или повреждении файла возвращает пустой список.
    /// </summary>
    public static List<AchievementSaveEntry> LoadAchievements(string achievementsFilePath)
    {
        if (string.IsNullOrWhiteSpace(achievementsFilePath) || !File.Exists(achievementsFilePath))
            return new List<AchievementSaveEntry>();

        try
        {
            string json = File.ReadAllText(achievementsFilePath, Encoding.UTF8);
            var list = JsonSerializer.Deserialize<List<AchievementSaveEntry>>(json, JsonOptions);
            return list?.Where(a => !string.IsNullOrWhiteSpace(a.Id) && !string.IsNullOrWhiteSpace(a.Title)).ToList()
                ?? new List<AchievementSaveEntry>();
        }
        catch (Exception ex) when (ex is IOException or JsonException or UnauthorizedAccessException)
        {
            return new List<AchievementSaveEntry>();
        }
    }

    /// <summary>
    /// Загружает и валидирует файл сохранения, проверяя существование сохранённой сцены в текущем проекте.
    /// </summary>
    public static GameSaveData Load(string saveFilePath, IEnumerable<SceneModel> scenes)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(saveFilePath);
        ArgumentNullException.ThrowIfNull(scenes);

        string json = File.ReadAllText(saveFilePath, Encoding.UTF8);
        GameSaveData data;
        try
        {
            data = JsonSerializer.Deserialize<GameSaveData>(json, JsonOptions)
                ?? throw new InvalidDataException("The save file is empty.");
        }
        catch (JsonException ex)
        {
            throw new InvalidDataException($"The save file is malformed: {saveFilePath}", ex);
        }

        if (data.FormatVersion != 1)
            throw new InvalidDataException($"Unsupported save format version {data.FormatVersion}.");
        if (string.IsNullOrWhiteSpace(data.SceneId))
            throw new InvalidDataException("The save file does not contain a scene ID.");
        if (data.Variables is null || data.Variables.Any(entry =>
                string.IsNullOrWhiteSpace(entry.Key) || !float.IsFinite(entry.Value)))
            throw new InvalidDataException("The save file contains invalid game variables.");
        data.SeenSceneIds ??= new List<string>();
        data.NotebookNotes ??= new List<NotebookNoteSaveEntry>();
        if (data.SeenSceneIds.Any(string.IsNullOrWhiteSpace))
            throw new InvalidDataException("The save file contains invalid scene history.");
        if (!scenes.Any(scene => scene.Id == data.SceneId))
            throw new InvalidDataException($"The saved scene '{data.SceneId}' no longer exists in this project.");

        return data;
    }
}
