using System;
using System.IO;
using System.Linq;

namespace EnginePlayer;

/// <summary>
/// Точка входа автономного плеера (<c>EnginePlayer.exe</c>).
/// Запускает runtime движка сразу в игровом режиме (<c>--play</c>), минуя интерфейс редактора графа.
/// </summary>
public static class Program
{
    /// <summary>
    /// Разбирает аргументы командной строки:
    /// 1) если уже передан флаг <c>--play</c>, пробрасывает аргументы как есть;
    /// 2) если передан путь к <c>.novel</c>, преобразует его в абсолютный и запускает с <c>--play</c>;
    /// 3) без аргументов открывает встроенный файл <c>Content/game.novel</c> рядом с <c>EnginePlayer.exe</c>.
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
            playerArgs = new[] { "--play", Path.Combine(AppContext.BaseDirectory, "Content", "game.novel") };
        }

        // Делегируем запуск общему runtime-ядру из EngineEditor.
        EngineEditor.Program.Main(playerArgs);
    }
}
