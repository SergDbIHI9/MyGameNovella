using System;
using System.Collections.Generic;
using MoonSharp.Interpreter;

namespace EngineEditor.Models
{
    /// <summary>
    /// Безопасный исполнитель пользовательских Lua-скриптов на базе MoonSharp.
    /// Использует профиль <see cref="CoreModules.Preset_HardSandbox"/> — доступ к файловой системе (<c>io</c>),
    /// операционной системе (<c>os</c>) и CLR/.NET полностью отключён.
    /// </summary>
    public sealed class LuaScriptRunner
    {
        private readonly IDictionary<string, float> _variables;
        private readonly Action<string> _playMusic;
        private readonly Action<string> _playSound;
        private readonly Action _stopMusic;
        private readonly Action _stopSounds;
        private readonly Action<float> _setVolume;
        private readonly Action<float> _fadeMusic;
        private readonly Action<int> _setFontSize;
        private readonly Action<float> _shake;
        private readonly Action<string> _flash;
        private readonly Action<string, string>? _addNote;
        private readonly Action<string, string>? _crossNote;
        private readonly Action<string, string, string>? _unlockAchievement;
        private readonly Action<string>? _setWeather;

        /// <summary>
        /// Создаёт экземпляр исполнителя и связывает Lua-функции с командами движка.
        /// Последние 4 делегата (Блокнот, достижения, погода) опциональны для обратной совместимости.
        /// </summary>
        public LuaScriptRunner(
            IDictionary<string, float> variables,
            Action<string> playMusic,
            Action<string> playSound,
            Action stopMusic,
            Action stopSounds,
            Action<float> setVolume,
            Action<float> fadeMusic,
            Action<int> setFontSize,
            Action<float> shake,
            Action<string> flash,
            Action<string, string>? addNote = null,
            Action<string, string>? crossNote = null,
            Action<string, string, string>? unlockAchievement = null,
            Action<string>? setWeather = null)
        {
            _variables = variables;
            _playMusic = playMusic;
            _playSound = playSound;
            _stopMusic = stopMusic;
            _stopSounds = stopSounds;
            _setVolume = setVolume;
            _fadeMusic = fadeMusic;
            _setFontSize = setFontSize;
            _shake = shake;
            _flash = flash;
            _addNote = addNote;
            _crossNote = crossNote;
            _unlockAchievement = unlockAchievement;
            _setWeather = setWeather;
        }

        /// <summary>
        /// Выполняет Lua-скрипт в изолированной песочнице с набором разрешённых функций движка.
        /// </summary>
        public void Execute(string source)
        {
            // HardSandbox отключает io, os, debug и загрузку внешних модулей.
            var script = new Script(CoreModules.Preset_HardSandbox);
            script.Globals["get_var"] = (Func<string, double>)GetVariable;
            script.Globals["set_var"] = (Action<string, double>)SetVariable;
            script.Globals["play_music"] = _playMusic;
            script.Globals["play_sound"] = _playSound;
            script.Globals["stop_music"] = _stopMusic;
            script.Globals["stop_sound"] = _stopSounds;
            script.Globals["set_volume"] = (Action<double>)(value => _setVolume(ToFiniteFloat(value, "volume")));
            script.Globals["fade_music"] = (Action<double>)(seconds => _fadeMusic(ToFiniteFloat(seconds, "fade duration")));
            script.Globals["set_font_size"] = (Action<double>)(size => _setFontSize(ToPositiveInt(size, "font size")));
            script.Globals["shake"] = (Action<double>)(seconds => _shake(ToFiniteFloat(seconds, "shake duration")));
            script.Globals["flash"] = _flash;

            // Расширения v0.9.4: Блокнот расследования, достижения и погода из Lua.
            script.Globals["add_note"] = (Action<string, string>)((ch, fact) => _addNote?.Invoke(ch, fact));
            script.Globals["cross_note"] = (Action<string, string>)((ch, fact) => _crossNote?.Invoke(ch, fact));
            script.Globals["unlock_achievement"] = (Action<string, string, string>)((id, title, desc) => _unlockAchievement?.Invoke(id, title, desc));
            script.Globals["set_weather"] = (Action<string>)(weather => _setWeather?.Invoke(weather));

            script.DoString(source);
        }

        /// <summary>Проверяет синтаксис Lua-скрипта без его фактического выполнения (используется валидатором).</summary>
        public static void ValidateSyntax(string source)
        {
            var script = new Script(CoreModules.Preset_HardSandbox);
            _ = script.LoadString(source);
        }

        /// <summary>Читает значение числовой игровой переменной (возвращает 0, если переменная не задана).</summary>
        private double GetVariable(string name)
        {
            if (string.IsNullOrWhiteSpace(name))
                throw new ScriptRuntimeException("Variable name cannot be empty.");

            return _variables.TryGetValue(name, out float value) ? value : 0d;
        }

        /// <summary>Записывает конечное числовое значение в словарь игровых переменных.</summary>
        private void SetVariable(string name, double value)
        {
            if (string.IsNullOrWhiteSpace(name))
                throw new ScriptRuntimeException("Variable name cannot be empty.");

            _variables[name] = ToFiniteFloat(value, "variable value");
        }

        /// <summary>Проверяет, что переданное из Lua число не является NaN/Infinity и помещается в float.</summary>
        private static float ToFiniteFloat(double value, string parameterName)
        {
            if (!double.IsFinite(value) || value > float.MaxValue || value < -float.MaxValue)
                throw new ScriptRuntimeException($"{parameterName} must be a finite single-precision number.");

            return (float)value;
        }

        /// <summary>Проверяет, что число является целым положительным (например, размер шрифта).</summary>
        private static int ToPositiveInt(double value, string parameterName)
        {
            if (!double.IsFinite(value) || value < 1 || value > int.MaxValue || Math.Truncate(value) != value)
                throw new ScriptRuntimeException($"{parameterName} must be a positive integer.");

            return (int)value;
        }
    }
}
