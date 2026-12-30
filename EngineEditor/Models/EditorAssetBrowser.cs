using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;

namespace EngineEditor.Models;

/// <summary>Категория файла ресурса в браузере ассетов редактора.</summary>
public enum EditorAssetType
{
    All,
    Image,
    Audio,
    Other
}

/// <summary>Метаданные одного файла ресурса (относительный/полный путь, размер, дата изменения, тип).</summary>
public sealed record EditorAssetInfo(string RelativePath, string FullPath, long Length, DateTime LastModifiedUtc, EditorAssetType Type);

/// <summary>
/// Поисковик ресурсов проекта в каталоге <c>Assets</c>: классифицирует файлы по расширениям
/// и фильтрует их по поисковому запросу и категории.
/// </summary>
public static class EditorAssetBrowser
{
    private static readonly HashSet<string> ImageExtensions = new(StringComparer.OrdinalIgnoreCase)
        { ".png", ".jpg", ".jpeg", ".bmp", ".gif", ".webp" };
    private static readonly HashSet<string> AudioExtensions = new(StringComparer.OrdinalIgnoreCase)
        { ".wav", ".ogg", ".flac", ".mp3" };

    /// <summary>Определяет категорию ассета по расширению файла.</summary>
    public static EditorAssetType GetType(string path)
    {
        string extension = Path.GetExtension(path);
        if (ImageExtensions.Contains(extension))
            return EditorAssetType.Image;
        if (AudioExtensions.Contains(extension))
            return EditorAssetType.Audio;
        return EditorAssetType.Other;
    }

    /// <summary>
    /// Рекурсивно сканирует <paramref name="assetsDirectory"/>, применяет фильтр по типу и строке поиска
    /// и возвращает отсортированный список ресурсов с путями в формате POSIX (<c>/</c>).
    /// </summary>
    public static IReadOnlyList<EditorAssetInfo> Find(string assetsDirectory, string projectDirectory,
        string? query = null, EditorAssetType type = EditorAssetType.All)
    {
        if (!Directory.Exists(assetsDirectory))
            return Array.Empty<EditorAssetInfo>();

        return Directory.EnumerateFiles(assetsDirectory, "*", SearchOption.AllDirectories)
            .Select(path => new FileInfo(path))
            .Where(file => type == EditorAssetType.All || GetType(file.FullName) == type)
            .Where(file => string.IsNullOrWhiteSpace(query)
                || Path.GetRelativePath(projectDirectory, file.FullName)
                    .Contains(query.Trim(), StringComparison.OrdinalIgnoreCase))
            .OrderBy(file => file.FullName, StringComparer.OrdinalIgnoreCase)
            .Select(file => new EditorAssetInfo(
                // Нормализуем разделители на '/', чтобы пути в .novel были переносимыми.
                Path.GetRelativePath(projectDirectory, file.FullName).Replace(Path.DirectorySeparatorChar, '/'),
                file.FullName, file.Length, file.LastWriteTimeUtc, GetType(file.FullName)))
            .ToArray();
    }
}

/// <summary>Вспомогательный фильтр поиска сцен в иерархии редактора по имени и тексту реплики.</summary>
public static class EditorSceneSearch
{
    /// <summary>Возвращает <c>true</c>, если сцена удовлетворяет поисковому запросу без учёта регистра.</summary>
    public static bool Matches(SceneModel scene, string? query)
    {
        if (scene is null)
            throw new ArgumentNullException(nameof(scene));
        if (string.IsNullOrWhiteSpace(query))
            return true;
        string value = query.Trim();
        return (scene.Name?.Contains(value, StringComparison.OrdinalIgnoreCase) ?? false)
            || (scene.Text?.Contains(value, StringComparison.OrdinalIgnoreCase) ?? false);
    }
}
