using System;
using System.Collections.Generic;

namespace EngineEditor.Models;

/// <summary>
/// Обобщённый стек истории отмены/повтора (<c>Undo</c> / <c>Redo</c>) с ограничением максимальной глубины.
/// Хранит снимки состояния графа сцен в виде JSON-строк.
/// </summary>
public sealed class EditorUndoHistory<T>
{
    private readonly Stack<T> _undo = new();
    private readonly Stack<T> _redo = new();
    private readonly int _capacity;

    /// <summary>Создаёт стек истории с максимальным количеством шагов <paramref name="capacity"/>.</summary>
    public EditorUndoHistory(int capacity = 100)
    {
        if (capacity < 1)
            throw new ArgumentOutOfRangeException(nameof(capacity));
        _capacity = capacity;
    }

    /// <summary>Доступна ли операция отмены последнего действия.</summary>
    public bool CanUndo => _undo.Count > 0;
    /// <summary>Доступна ли операция повтора отменённого действия.</summary>
    public bool CanRedo => _redo.Count > 0;

    /// <summary>
    /// Сохраняет новый снимок в стек отмены и очищает ветку повтора (<c>Redo</c>).
    /// При переполнении ёмкости самый старый снимок удаляется со дна стека.
    /// </summary>
    public void Record(T snapshot)
    {
        if (_undo.Count == _capacity)
        {
            // ToArray() возвращает элементы от вершины к дну, поэтому последний индекс — самый старый снимок.
            var retained = _undo.ToArray();
            _undo.Clear();
            for (int i = retained.Length - 2; i >= 0; i--)
                _undo.Push(retained[i]);
        }
        _undo.Push(snapshot);
        _redo.Clear();
    }

    /// <summary>Извлекает предыдущий снимок из стека отмены и переносит текущее состояние в стек повтора.</summary>
    public bool TryUndo(T current, out T previous)
    {
        if (!_undo.TryPop(out previous!))
            return false;
        _redo.Push(current);
        return true;
    }

    /// <summary>Извлекает следующий снимок из стека повтора и возвращает текущее состояние в стек отмены.</summary>
    public bool TryRedo(T current, out T next)
    {
        if (!_redo.TryPop(out next!))
            return false;
        _undo.Push(current);
        return true;
    }

    /// <summary>Полностью очищает историю отмены и повтора (например, при открытии нового проекта).</summary>
    public void Clear()
    {
        _undo.Clear();
        _redo.Clear();
    }
}
