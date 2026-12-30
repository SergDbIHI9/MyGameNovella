using System.ComponentModel;
using System.Runtime.CompilerServices;

namespace EngineEditor.Models
{
    /// <summary>
    /// Модель одного варианта ответа в узле <c>Choice</c>.
    /// Хранит отображаемый текст кнопки и ссылку (ID + имя) на целевую сцену.
    /// </summary>
    public class ChoiceModel : INotifyPropertyChanged
    {
        private string _text = "Новый выбор";
        private string _targetSceneName = "";
        private string _targetSceneId = "";

        /// <summary>Текст, который увидит игрок на кнопке выбора (поддерживает <c>{Переменные}</c>).</summary>
        public string Text
        {
            get => _text;
            set { _text = value; OnPropertyChanged(); }
        }

        /// <summary>Человекочитаемое имя сцены, на которую ведёт данный вариант выбора.</summary>
        public string TargetSceneName
        {
            get => _targetSceneName;
            set { _targetSceneName = value; OnPropertyChanged(); }
        }

        /// <summary>Стабильный GUID целевой сцены, устойчивый к переименованию узлов.</summary>
        public string TargetSceneId
        {
            get => _targetSceneId;
            set { _targetSceneId = value; OnPropertyChanged(); }
        }

        public event PropertyChangedEventHandler? PropertyChanged;

        /// <summary>Уведомляет привязки Avalonia UI об изменении свойства варианта выбора.</summary>
        protected void OnPropertyChanged([CallerMemberName] string? propertyName = null)
        {
            PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
        }
    }
}
