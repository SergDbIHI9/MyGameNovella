using Avalonia;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Markup.Xaml;
using System;
using EngineEditor.Views;

namespace EngineEditor
{
    /// <summary>
    /// Корневой класс приложения Avalonia UI.
    /// Поддерживает два режима запуска: обычный редактор и прямой игровой режим (<c>--play &lt;путь.novel&gt;</c>).
    /// </summary>
    public partial class App : Application
    {
        /// <summary>Загружает глобальные стили и ресурсы XAML приложения.</summary>
        public override void Initialize()
        {
            AvaloniaXamlLoader.Load(this);
        }

        /// <summary>
        /// Вызывается после инициализации фреймворка Avalonia: разбирает флаг <c>--play</c>
        /// и создаёт <see cref="MainWindow"/> в режиме редактора или автономного плеера.
        /// </summary>
        public override void OnFrameworkInitializationCompleted()
        {
            if (ApplicationLifetime is IClassicDesktopStyleApplicationLifetime desktop)
            {
                string? playProjectPath = null;
                string[] args = desktop.Args ?? Array.Empty<string>();
                for (int index = 0; index < args.Length - 1; index++)
                {
                    if (args[index] == "--play")
                    {
                        playProjectPath = args[index + 1];
                        break;
                    }
                }

                desktop.MainWindow = new MainWindow(playProjectPath);
            }

            base.OnFrameworkInitializationCompleted();
        }
    }
}
