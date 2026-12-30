using System;
using System.Diagnostics.CodeAnalysis;
using Avalonia.Controls;
using Avalonia.Controls.Templates;
using EngineEditor.ViewModels;

namespace EngineEditor;

/// <summary>
/// Стандартный локатор представлений Avalonia: по типу ViewModel подбирает одноимённый View
/// (заменяя суффикс <c>ViewModel</c> на <c>View</c>).
/// </summary>
[RequiresUnreferencedCode(
    "Default implementation of ViewLocator involves reflection which may be trimmed away.",
    Url = "https://docs.avaloniaui.net/docs/concepts/view-locator")]
public class ViewLocator : IDataTemplate
{
    /// <summary>Создаёт экземпляр View-контрола для переданной ViewModel или заглушку с именем ненайденного типа.</summary>
    public Control? Build(object? param)
    {
        if (param is null)
            return null;

        var name = param.GetType().FullName!.Replace("ViewModel", "View", StringComparison.Ordinal);
        var type = Type.GetType(name);

        if (type != null)
        {
            return (Control)Activator.CreateInstance(type)!;
        }

        return new TextBlock { Text = "Not Found: " + name };
    }

    /// <summary>Проверяет, является ли объект данных наследником <see cref="ViewModelBase"/>.</summary>
    public bool Match(object? data)
    {
        return data is ViewModelBase;
    }
}
