using System;
using System.Globalization;
using Avalonia.Data.Converters;

namespace EngineEditor.Converters
{
    /// <summary>
    /// Конвертер Avalonia XAML: возвращает <c>true</c>, если <c>NodeType</c> равен строке-параметру
    /// (используется для показа секций Инспектора только для нужного типа узла).
    /// </summary>
    public class NodeTypeEqualsConverter : IValueConverter
    {
        public object? Convert(object? value, Type targetType, object? parameter, CultureInfo culture)
        {
            return value is string s && parameter is string p && string.Equals(s, p, StringComparison.Ordinal);
        }

        public object? ConvertBack(object? value, Type targetType, object? parameter, CultureInfo culture)
            => throw new NotSupportedException();
    }

    /// <summary>
    /// Инверсный конвертер Avalonia XAML: возвращает <c>true</c>, если <c>NodeType</c> НЕ совпадает с параметром.
    /// </summary>
    public class NodeTypeNotEqualsConverter : IValueConverter
    {
        public object? Convert(object? value, Type targetType, object? parameter, CultureInfo culture)
        {
            return !(value is string s && parameter is string p && string.Equals(s, p, StringComparison.Ordinal));
        }

        public object? ConvertBack(object? value, Type targetType, object? parameter, CultureInfo culture)
            => throw new NotSupportedException();
    }
}
