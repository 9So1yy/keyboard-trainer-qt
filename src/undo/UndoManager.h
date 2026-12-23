#pragma once

#include "Command.h"

#include <QObject>
#include <deque>
#include <functional>
#include <memory>
#include <vector>

// История выполненных команд для отмены и повтора
class UndoManager : public QObject
{
    Q_OBJECT

public:
    explicit UndoManager(std::size_t limit = 50, QObject* parent = nullptr);

    void setSaveHandler(std::function<void()> handler) { m_save = std::move(handler); }
    void execute(Command cmd);
    bool undo();
    bool redo();
    bool canUndo() const { return !m_undoStack.empty(); }
    bool canRedo() const { return !m_redoStack.empty(); }
    QString undoText() const;
    QString redoText() const;
    void clear();

signals:
    void stateChanged();

private:
    std::deque<Command> m_undoStack;
    std::vector<Command> m_redoStack;
    std::size_t m_limit;
    std::function<void()> m_save;
};
