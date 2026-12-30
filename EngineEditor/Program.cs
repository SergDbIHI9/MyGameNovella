using Avalonia;
using System;

namespace EngineEditor
{
    /// <summary>Точка входа визуального редактора <c>EngineEditor</c>.</summary>
    public class Program
    {
        /// <summary>Инициализирует платформенный бэкенд Avalonia и запускает главный цикл настольного приложения.</summary>
        [STAThread]
        public static void Main(string[] args)
        {
            AppBuilder.Configure<App>()
                .UsePlatformDetect()
                .LogToTrace()
                .StartWithClassicDesktopLifetime(args);
        }
    }
}
