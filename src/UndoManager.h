#include <iostream>
#include <vector>
#include <functional>
#include <utility>
#include <string>

using Action = std::function<void()>;
using ActionGroup = std::vector<Action>;

class UndoManager {
public:

    // Registers a single action. It automatically routes to Undo or Redo stack based on current state.
    void RegisterUndo(Action action);

#if 0
    //  The following code was tried first, but it was found very difficult to use, 
    //  because we need to guess whether the arguments will be stored as value or reference
    //  according to the mechanism of perfect forwarding.
    //  It seems that constructing lambda every time is much easier, with specific care about
    //  value/reference issue on capturing.
    //
    // Registers a single action with arguments.
    // Note: this must be defined in the header file
    template <typename F, typename... Args>
    void RegisterUndoWithArgs(F&& f, Args&&... args)
    {
        // f and argments are captured with perfect forwarding,
        // and the arguments are packed into a tuple
        Action action = [f = std::forward<F>(f), 
                        capturedArgs = std::make_tuple(std::forward<Args>(args)...)]() mutable {
            // std::apply will unpack the tuple and call f as those arguments
            std::apply(std::move(f), std::move(capturedArgs));
        };
    //  C++20 version:
    //    Action action = [f = std::forward<F>(f), ...capturedArgs = std::forward<Args>(args)]() mutable {
    //        std::invoke(f, capturedArgs...);
    //    };
        RegisterUndo(action);
    }
#endif

    void BeginUndoGrouping();
    void EndUndoGrouping();
    void ClearHistory();
    void Undo();
    void Redo();

    bool CanUndo() const { return !m_undoStack.empty(); }
    bool CanRedo() const { return !m_redoStack.empty(); }

    void ClearRedo() {
        m_redoStack.clear();
        m_currentRedoGroup.clear();
    }

    void SetUndoEnabled(bool enabled = true) { m_undoEnabled = enabled; }
    bool IsUndoEnabled() { return m_undoEnabled; }
    void SetChangeCallback(std::function<void()> callback) { m_onChange = std::move(callback); }

    void SetSavedState() {
        m_lastSavedState = static_cast<int>(m_undoStack.size());
        if (m_onChange) m_onChange();
    }
    bool IsDirty() const { return m_lastSavedState != static_cast<int>(m_undoStack.size()); }

private:
    enum class SourceStack { Undo, Redo };
    SourceStack m_currentSource = SourceStack::Undo; // Tracks where registered actions should go
    enum class UndoMode { Normal, Undoing, Redoing };
    UndoMode m_currentMode = UndoMode::Normal;
    bool m_undoEnabled = true;
    bool m_isGrouping = false;
    std::function<void()> m_onChange;
    
    int m_lastSavedState = -1; //  Index of the undo stack where last saved

    ActionGroup m_currentUndoGroup;
    ActionGroup m_currentRedoGroup;

    std::vector<ActionGroup> m_undoStack;
    std::vector<ActionGroup> m_redoStack;
};
