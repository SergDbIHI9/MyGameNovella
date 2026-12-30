using System;
using System.IO;

namespace EngineEditor.Models;

/// <summary>
/// Сервис импорта внешних файлов (спрайтов, фонов, аудио) в папку <c>Assets</c> текущего проекта.
/// </summary>
public static class ProjectAssetService
{
    /// <summary>
    /// Копирует <paramref name="sourceFile"/> в <c>&lt;projectDirectory&gt;/Assets</c>,
    /// автоматически подбирая уникальное имя (<c>-2</c>, <c>-3</c>, …) при совпадении имён,
    /// и возвращает относительный путь в формате <c>Assets/file.png</c>.
    /// </summary>
    public static string Import(string sourceFile, string projectDirectory)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(sourceFile);
        ArgumentException.ThrowIfNullOrWhiteSpace(projectDirectory);

        string sourcePath = Path.GetFullPath(sourceFile);
        if (!File.Exists(sourcePath))
            throw new FileNotFoundException("The selected asset does not exist.", sourcePath);

        string assetsDirectory = Path.Combine(Path.GetFullPath(projectDirectory), "Assets");
        Directory.CreateDirectory(assetsDirectory);

        string fileName = Path.GetFileName(sourcePath);
        string destinationPath = Path.Combine(assetsDirectory, fileName);
        string extension = Path.GetExtension(fileName);
        string nameWithoutExtension = Path.GetFileNameWithoutExtension(fileName);
        // Не перезаписываем существующий файл, а добавляем числовой суффикс.
        for (int suffix = 2; File.Exists(destinationPath); suffix++)
            destinationPath = Path.Combine(assetsDirectory, $"{nameWithoutExtension}-{suffix}{extension}");

        File.Copy(sourcePath, destinationPath);
        return Path.GetRelativePath(Path.GetFullPath(projectDirectory), destinationPath)
            .Replace(Path.DirectorySeparatorChar, '/');
    }
}
