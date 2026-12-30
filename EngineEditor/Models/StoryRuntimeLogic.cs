using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using System.Text.RegularExpressions;

namespace EngineEditor.Models
{
    /// <summary>
    /// Чистая логика выполнения графа истории (не зависит от UI и SFML,
    /// благодаря чему полностью покрыта модульными тестами).
    /// Отвечает за поиск целевых сцен, вычисление условий, операции над переменными
    /// и подстановку переменных вида <c>{Shards}</c> в реплики.
    /// </summary>
    public static partial class StoryRuntimeLogic
    {
        // Регулярное выражение для команд вида "Shards = 1", "TrustYuna + 2", "Sanity - 5.5".
        private static readonly Regex VariableAssignmentPattern = new(
            @"^\s*(?<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?<operator>=|\+|-)\s*(?<value>[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?)\s*$",
            RegexOptions.CultureInvariant);

        // Регулярное выражение для поиска подстановок переменных "{ИмяПеременной}" в тексте.
        private static readonly Regex TextVariablePattern = new(
            @"\{([A-Za-z_][A-Za-z0-9_]*)\}",
            RegexOptions.CultureInvariant);

        /// <summary>
        /// Находит целевую сцену по её стабильному ID (приоритетно) или по уникальному имени.
        /// Возвращает <c>null</c>, если оба поля пусты (конец ветки).
        /// </summary>
        public static SceneModel? ResolveTarget(
            IEnumerable<SceneModel> scenes,
            string? targetId,
            string? targetName)
        {
            var sceneList = scenes as IReadOnlyCollection<SceneModel> ?? scenes.ToArray();

            if (!string.IsNullOrWhiteSpace(targetId))
            {
                var target = sceneList.SingleOrDefault(scene => scene.Id == targetId);
                return target ?? throw new InvalidOperationException($"Unknown scene ID '{targetId}'.");
            }

            if (string.IsNullOrWhiteSpace(targetName))
                return null;

            // Берём не более 2 совпадений, чтобы быстро обнаружить неоднозначное имя.
            var matches = sceneList.Where(scene => scene.Name == targetName).Take(2).ToArray();
            return matches.Length switch
            {
                0 => throw new InvalidOperationException($"Unknown scene '{targetName}'."),
                1 => matches[0],
                _ => throw new InvalidOperationException($"Scene name '{targetName}' is ambiguous.")
            };
        }

        /// <summary>
        /// Вычисляет логическое условие узла <c>Condition</c> относительно текущего словаря переменных.
        /// Если переменная ещё не задавалась, её значение считается равным <c>0</c>.
        /// </summary>
        public static bool EvaluateCondition(
            SceneModel scene,
            IReadOnlyDictionary<string, float> variables)
        {
            if (!float.TryParse(scene.ConditionValue, NumberStyles.Float, CultureInfo.InvariantCulture, out float targetValue)
                || !float.IsFinite(targetValue))
            {
                throw new FormatException($"Condition '{scene.Name}' has an invalid numeric value.");
            }

            string variableName = (scene.ConditionVariable ?? "").Trim();
            string operatorSymbol = (scene.ConditionOperator ?? "").Trim();
            float currentValue = variables.TryGetValue(variableName, out float value) ? value : 0;
            return operatorSymbol switch
            {
                "==" => currentValue == targetValue,
                ">" => currentValue > targetValue,
                "<" => currentValue < targetValue,
                ">=" => currentValue >= targetValue,
                "<=" => currentValue <= targetValue,
                "!=" => currentValue != targetValue,
                var op => throw new FormatException($"Condition '{scene.Name}' has unsupported operator '{op}'.")
            };
        }

        /// <summary>
        /// Разбирает и применяет арифметическую команду над числовой переменной (<c>=</c>, <c>+</c>, <c>-</c>).
        /// Защищает словарь от <c>NaN</c> и переполнения (<c>Infinity</c>).
        /// </summary>
        public static void ApplyVariableCommand(string expression, IDictionary<string, float> variables)
        {
            if (string.IsNullOrWhiteSpace(expression))
                throw new FormatException("Expected a command such as 'HP = 10', 'HP + 5' or 'HP - 2'.");

            var match = VariableAssignmentPattern.Match(expression);
            if (!match.Success)
                throw new FormatException("Expected a command such as 'HP = 10', 'HP + 5' or 'HP - 2'.");

            string name = match.Groups["name"].Value;
            string operation = match.Groups["operator"].Value;
            if (!float.TryParse(match.Groups["value"].Value, NumberStyles.Float, CultureInfo.InvariantCulture, out float operand)
                || !float.IsFinite(operand))
            {
                throw new FormatException("The variable command value must be a finite number.");
            }

            float currentValue = variables.TryGetValue(name, out float value) ? value : 0;
            float newValue = operation switch
            {
                "=" => operand,
                "+" => currentValue + operand,
                "-" => currentValue - operand,
                _ => throw new InvalidOperationException($"Unsupported variable operation '{operation}'.")
            };
            if (!float.IsFinite(newValue))
                throw new OverflowException($"Variable '{name}' would exceed the supported numeric range.");

            variables[name] = newValue;
        }

        /// <summary>
        /// Заменяет шаблоны <c>{ИмяПеременной}</c> в тексте реплики или кнопки выбора на их значения.
        /// Неизвестные шаблоны остаются в исходном виде, чтобы автор сразу заметил опечатку.
        /// </summary>
        public static string SubstituteTextVariables(
            string? text,
            IReadOnlyDictionary<string, float> variables)
        {
            if (string.IsNullOrEmpty(text))
                return text ?? "";

            return TextVariablePattern.Replace(text, match =>
                variables.TryGetValue(match.Groups[1].Value, out float value)
                    ? value.ToString(CultureInfo.InvariantCulture)
                    : match.Value);
        }
    }
}
