using System;
using System.Collections.Generic;
using System.Linq;
using EngineEditor.Models;
using Xunit;

namespace EngineEditor.Tests;

/// <summary>
/// Модульные тесты для новых возможностей версии v0.9.4:
/// 2D-головоломки (Exploration), погодные эффекты, второй персонаж, команды AutoSave/Toast/Weather и расширенный Lua API.
/// </summary>
public sealed class ExplorationAndFeaturesTests
{
    [Fact]
    public void StoryProjectValidator_ValidatesExplorationWeatherAndNewCommands()
    {
        var endScene = new SceneModel
        {
            Id = "end",
            Name = "Финал",
            NodeType = "Dialogue",
            Text = "Конец",
            Weather = "Fireflies"
        };

        var validScenes = new[]
        {
            new SceneModel
            {
                Id = "exp1",
                Name = "Комната Юны",
                NodeType = "Exploration",
                PuzzlePreset = "yuna_room",
                PuzzleTitle = "Осмотр комнаты",
                PuzzleSecretVar = "HasMioDrawing",
                TargetSceneId = "act1"
            },
            new SceneModel
            {
                Id = "act1",
                Name = "Погода дождь",
                NodeType = "Action",
                SystemCommand = "Weather: Rain",
                TargetSceneId = "act2"
            },
            new SceneModel
            {
                Id = "act2",
                Name = "Автосохранение",
                NodeType = "Action",
                SystemCommand = "AutoSave",
                TargetSceneId = "act3"
            },
            new SceneModel
            {
                Id = "act3",
                Name = "Уведомление",
                NodeType = "Action",
                SystemCommand = "Toast: Глава 1 | Начало расследования",
                TargetSceneId = "end"
            },
            endScene
        };

        var validDiags = StoryProjectValidator.Validate(validScenes);
        Assert.Empty(validDiags);

        var invalidScenes = new[]
        {
            new SceneModel { Id = "bad_exp1", Name = "BadPreset", NodeType = "Exploration", PuzzlePreset = "unknown_map", TargetSceneId = "end" },
            new SceneModel { Id = "bad_exp2", Name = "EmptyCustom", NodeType = "Exploration", PuzzlePreset = "custom", PuzzleConfig = "", TargetSceneId = "end" },
            new SceneModel { Id = "bad_weather", Name = "BadWeather", NodeType = "Dialogue", Weather = "Tornado", TargetSceneId = "end" },
            new SceneModel { Id = "bad_cmd1", Name = "BadWeatherCmd", NodeType = "Action", SystemCommand = "Weather: Snowstorm", TargetSceneId = "end" },
            new SceneModel { Id = "bad_cmd2", Name = "BadAutoSave", NodeType = "Action", SystemCommand = "AutoSave: extra", TargetSceneId = "end" },
            endScene
        };

        var invalidDiags = StoryProjectValidator.Validate(invalidScenes);
        Assert.Equal(5, invalidDiags.Count(d => d.Severity == StoryDiagnosticSeverity.Error));
    }

    [Fact]
    public void ProjectFileService_RoundTripsNewV094SceneFields()
    {
        var scenes = new[]
        {
            new SceneModel
            {
                Id = "s1",
                Name = "Двор",
                NodeType = "Dialogue",
                Text = "Привет",
                SecondaryCharacterSprite = "Assets/char_mika.png",
                SecondaryCharacterX = 760f,
                SecondaryCharacterY = 95f,
                Weather = "Rain",
                TargetSceneId = "s2"
            },
            new SceneModel
            {
                Id = "s2",
                Name = "Комната",
                NodeType = "Exploration",
                PuzzlePreset = "glass_labyrinth",
                PuzzleTitle = "Зал зеркал",
                PuzzleSecretVar = "SecretCount",
                PuzzleConfig = "title=Test"
            }
        };

        string json = ProjectFileService.Save(scenes, new MainMenuSettings { Title = "Осколки Прошлого" });
        var loaded = ProjectFileService.LoadDocument(json);

        Assert.Equal(2, loaded.Scenes.Count);
        Assert.Equal("Assets/char_mika.png", loaded.Scenes[0].SecondaryCharacterSprite);
        Assert.Equal(760f, loaded.Scenes[0].SecondaryCharacterX);
        Assert.Equal("Rain", loaded.Scenes[0].Weather);
        Assert.Equal("Exploration", loaded.Scenes[1].NodeType);
        Assert.Equal("glass_labyrinth", loaded.Scenes[1].PuzzlePreset);
        Assert.Equal("Зал зеркал", loaded.Scenes[1].PuzzleTitle);
        Assert.Equal("SecretCount", loaded.Scenes[1].PuzzleSecretVar);
    }

    [Fact]
    public void LuaScriptRunner_InvokesNotebookAchievementAndWeatherCallbacks()
    {
        var vars = new Dictionary<string, float>();
        string? addedNote = null;
        string? crossedNote = null;
        string? unlockedAch = null;
        string? weatherSet = null;

        var runner = new LuaScriptRunner(
            vars,
            _ => { }, _ => { }, () => { }, () => { }, _ => { }, _ => { }, _ => { }, _ => { }, _ => { },
            addNote: (ch, fact) => addedNote = $"{ch}:{fact}",
            crossNote: (ch, fact) => crossedNote = $"{ch}:{fact}",
            unlockAchievement: (id, title, _) => unlockedAch = $"{id}:{title}",
            setWeather: w => weatherSet = w);

        runner.Execute(@"
            set_var('Clues', 3)
            add_note('Юна', 'Ключ найден')
            cross_note('Юна', 'Старый факт')
            unlock_achievement('ach_lua', 'Мастер скриптов', 'Из Lua')
            set_weather('Shards')
        ");

        Assert.Equal(3f, vars["Clues"]);
        Assert.Equal("Юна:Ключ найден", addedNote);
        Assert.Equal("Юна:Старый факт", crossedNote);
        Assert.Equal("ach_lua:Мастер скриптов", unlockedAch);
        Assert.Equal("Shards", weatherSet);
    }
}
