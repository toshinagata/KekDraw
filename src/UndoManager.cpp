#include "UndoManager.h"

void UndoManager::RegisterUndo(Action action)
{
    if (!m_undoEnabled)
        return;

    // Determine which target group to push into (Undo or Redo)
    auto& targetGroup = (m_currentSource == SourceStack::Undo) ? m_currentUndoGroup : m_currentRedoGroup;
    auto& targetStack = (m_currentSource == SourceStack::Undo) ? m_undoStack : m_redoStack;

    if (!m_isGrouping) {
        BeginUndoGrouping();
    }
    targetGroup.push_back(std::move(action));
    if (m_onChange)
        m_onChange();
    // If a new user action happens outside of Undo/Redo processing, clear Redo history
    if (m_currentSource == SourceStack::Undo) {
        ClearRedo();
    }
}

void UndoManager::BeginUndoGrouping() {
    if (m_isGrouping) return; // Nested grouping is not supported yet
    m_isGrouping = true;
}

void UndoManager::EndUndoGrouping() {
    if (!m_isGrouping) return;
    m_isGrouping = false;

    // Commit Undo group
    if (!m_currentUndoGroup.empty()) {
        m_undoStack.push_back(std::move(m_currentUndoGroup));
        m_currentUndoGroup.clear();
        
        // If this was a fresh user action sequence, clear Redo history
        if (m_currentSource == SourceStack::Undo) {
            ClearRedo();
        }
    }

    // Commit Redo group
    if (!m_currentRedoGroup.empty()) {
        m_redoStack.push_back(std::move(m_currentRedoGroup));
        m_currentRedoGroup.clear();
    }
}

// Performs Undo: Takes from Undo stack, executes actions, and routes their side-effects to Redo stack.
void UndoManager::Undo() {
    if (m_isGrouping) EndUndoGrouping(); // Flush any pending group first

    if (m_undoStack.empty()) {
        std::cout << "Nothing to undo.\n";
        return;
    }

    // Pop the latest group from Undo stack
    ActionGroup groupToUndo = std::move(m_undoStack.back());
    m_undoStack.pop_back();

    // Switch state: Any registerUndo() called inside these actions will go to REDO stack
    m_currentSource = SourceStack::Redo;
    BeginUndoGrouping();

    // Execute in REVERSE order
    for (auto it = groupToUndo.rbegin(); it != groupToUndo.rend(); ++it) {
        (*it)();
    }

    EndUndoGrouping();
    m_currentSource = SourceStack::Undo; // Restore state
}

// Performs Redo: Takes from Redo stack, executes actions, and routes their side-effects to Undo stack.
void UndoManager::Redo() {
    if (m_isGrouping) EndUndoGrouping();

    if (m_redoStack.empty()) {
        std::cout << "Nothing to redo.\n";
        return;
    }

    // Pop the latest group from Redo stack
    ActionGroup groupToRedo = std::move(m_redoStack.back());
    m_redoStack.pop_back();

    // Switch state: Any registerUndo() called inside these actions will go to UNDO stack
    m_currentSource = SourceStack::Undo;
    BeginUndoGrouping();

    // Execute in REVERSE order
    for (auto it = groupToRedo.rbegin(); it != groupToRedo.rend(); ++it) {
        (*it)();
    }

    EndUndoGrouping();
    // m_currentSource remains SourceStack::Undo
}

//void UndoManager::ClearUndoStack()
//{
//    EndUndoGrouping();
//}

void UndoManager::ClearHistory()
{
    m_currentUndoGroup.clear();
    m_currentRedoGroup.clear();
    m_undoStack.clear();
    m_redoStack.clear();
    m_isGrouping = false;
    m_currentSource = SourceStack::Undo;
}
