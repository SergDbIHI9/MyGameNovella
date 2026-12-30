namespace EngineEditor.ViewModels;

/// <summary>Базовая ViewModel главного окна редактора (заготовка шаблона Avalonia MVVM).</summary>
public partial class MainWindowViewModel : ViewModelBase
{
    /// <summary>Приветственная строка по умолчанию.</summary>
    public string Greeting { get; } = "Welcome to Avalonia!";
}
