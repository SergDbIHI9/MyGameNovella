using System;
using System.IO;
using System.Linq;

namespace EnginePlayer;

/// <summary>
/// Точка входа автономного плеера (<c>EnginePlayer</c>).
/// Запускает runtime движка сразу в игровом режиме (<c>--play</c>), минуя интерфейс редактора графа.
/// </summary>
public static class Program
{
    /// <summary>
    /// Разбирает аргументы командной строки:
    /// 1) если уже передан флаг <c>--play</c>, пробрасывает аргументы как есть;
    /// 2) если передан путь к <c>.novel</c>, преобразует его в абсолютный и запускает с <c>--play</c>;
    /// 3) без аргументов ищет встроенный файл <c>Content/game.novel</c>, <c>Content/ShardsOfThePast.novel</c> или первый <c>Content/*.novel</c>.
    /// </summary>
    [STAThread]
    public static void Main(string[] args)
    {
        string[] playerArgs;
        if (args.Contains("--play", StringComparer.Ordinal))
        {
            playerArgs = args;
        }
        else if (args.Length > 0)
        {
            playerArgs = new[] { "--play", Path.GetFullPath(args[0]) };
        }
        else
        {
            playerArgs = new[] { "--play", ResolveDefaultNovelPath() };
        }

        // Делегируем запуск общему runtime-ядру из EngineEditor.
        EngineEditor.Program.Main(playerArgs);
    }

    private static string ResolveDefaultNovelPath()
    {
        string contentDir = Path.Combine(AppContext.BaseDirectory, "Content");
        string gameNovel = Path.Combine(contentDir, "game.novel");
        if (File.Exists(gameNovel))
            return gameNovel;

        string shardsNovel = Path.Combine(contentDir, "ShardsOfThePast.novel");
        if (File.Exists(shardsNovel))
            return shardsNovel;

        if (Directory.Exists(contentDir))
        {
            string? firstNovel = Directory.EnumerateFiles(contentDir, "*.novel")
                .OrderBy(p => p, StringComparer.OrdinalIgnoreCase)
                .FirstOrDefault();
            if (!string.IsNullOrEmpty(firstNovel))
                return firstNovel;
        }

        return gameNovel;
    }
}
