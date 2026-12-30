using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using EngineEditor;
using EngineEditor.Models;
using Xunit;

namespace EngineEditor.Tests;

public sealed class NotebookAndAchievementTests
{
    [Fact]
    public void GameSaveService_RoundTripsNotebookNotesWithCrossedFlags()
    {
        string tempDir = Path.Combine(Path.GetTempPath(), "MyGameNovellaTests_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(tempDir);
        try
        {
            var scenes = new[] { new SceneModel { Id = "scene-1", Name = "Start", NodeType = "Dialogue" } };
            string savePath = Path.Combine(tempDir, "slot1.json");
            var notes = new[]
            {
                new NotebookNoteSaveEntry { Character = "Юна", Text = "Носит ключ-кулон", Crossed = true },
                new NotebookNoteSaveEntry { Character = "Юна", Text = "Спрятала память от боли", Crossed = false }
            };

            GameSaveService.Save(savePath, "scene-1", new Dictionary<string, float> { ["Shards"] = 2 }, new[] { "scene-1" }, notes);
            var loaded = GameSaveService.Load(savePath, scenes);

            Assert.Equal(2, loaded.NotebookNotes.Count);
            Assert.True(loaded.NotebookNotes[0].Crossed);
            Assert.False(loaded.NotebookNotes[1].Crossed);
            Assert.Equal("Юна", loaded.NotebookNotes[0].Character);
        }
        finally
        {
            if (Directory.Exists(tempDir))
                Directory.Delete(tempDir, recursive: true);
        }
    }

    [Fact]
    public void GameSaveService_SavesAndLoadsUniqueAchievements()
    {
        string tempDir = Path.Combine(Path.GetTempPath(), "MyGameNovellaTests_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(tempDir);
        try
        {
            string achPath = Path.Combine(tempDir, "achievements.json");
            var entries = new[]
            {
                new AchievementSaveEntry { Id = "ach_1", Title = "Первый осколок", Description = "Открыт Осколок #1" },
                new AchievementSaveEntry { Id = "ach_1", Title = "Дубликат", Description = "Не должен дублироваться" },
                new AchievementSaveEntry { Id = "ach_2", Title = "Рассвет", Description = "Истинная концовка" }
            };

            GameSaveService.SaveAchievements(achPath, entries);
            var loaded = GameSaveService.LoadAchievements(achPath);

            Assert.Equal(2, loaded.Count);
            Assert.Equal("ach_1", loaded[0].Id);
            Assert.Equal("ach_2", loaded[1].Id);
        }
        finally
        {
            if (Directory.Exists(tempDir))
                Directory.Delete(tempDir, recursive: true);
        }
    }

    [Fact]
    public void StoryProjectValidator_ValidatesNotebookAndAchievementCommands()
    {
        var endScene = new SceneModel { Id = "end", Name = "End", NodeType = "Dialogue", Text = "Done" };
        var validScenes = new[]
        {
            new SceneModel { Id = "a1", Name = "Add", NodeType = "Action", SystemCommand = "NoteAdd: Юна | Ключ", TargetSceneId = "a2" },
            new SceneModel { Id = "a2", Name = "Cross", NodeType = "Action", SystemCommand = "NoteCross: Юна | Ключ", TargetSceneId = "a3" },
            new SceneModel { Id = "a3", Name = "Ach", NodeType = "Action", SystemCommand = "Achievement: id1 | Старт | Описание", TargetSceneId = "end" },
            endScene
        };

        var validDiagnostics = StoryProjectValidator.Validate(validScenes);
        Assert.Empty(validDiagnostics);

        var invalidScenes = new[]
        {
            new SceneModel { Id = "b1", Name = "BadNote", NodeType = "Action", SystemCommand = "NoteAdd: БезРазделителя", TargetSceneId = "end" },
            new SceneModel { Id = "b2", Name = "BadAch", NodeType = "Action", SystemCommand = "Achievement: only_id", TargetSceneId = "end" },
            endScene
        };

        var invalidDiagnostics = StoryProjectValidator.Validate(invalidScenes);
        Assert.Equal(2, invalidDiagnostics.Count(d => d.Severity == StoryDiagnosticSeverity.Error));
    }
}
