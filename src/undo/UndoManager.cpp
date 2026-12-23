#include "UndoManager.h"

UndoManager::UndoManager(std::size_t limit, QObject* parent)
    : QObject(parent), m_limit(limit)
{
}

void UndoManager::execute(Command cmd)
{
    cmd.second(true);
    try {
        if (m_save)
            m_save();
    } catch (...) {
        cmd.second(false);
        throw;
    }
    m_undoStack.push_back(std::move(cmd));
    while (m_undoStack.size() > m_limit)
        m_undoStack.pop_front();
    m_redoStack.clear();
    emit stateChanged();
}

bool UndoManager::undo()
{
    if (m_undoStack.empty())
        return false;
    auto& cmd = m_undoStack.back();
    cmd.second(false);
    try {
        if (m_save)
            m_save();
    } catch (...) {
        cmd.second(true);
        throw;
    }
    m_redoStack.push_back(std::move(cmd));
    m_undoStack.pop_back();
    emit stateChanged();
    return true;
}

bool UndoManager::redo()
{
    if (m_redoStack.empty())
        return false;
    auto& cmd = m_redoStack.back();
    cmd.second(true);
    try {
        if (m_save)
            m_save();
    } catch (...) {
        cmd.second(false);
        throw;
    }
    m_undoStack.push_back(std::move(cmd));
    m_redoStack.pop_back();
    emit stateChanged();
    return true;
}

QString UndoManager::undoText() const
{
    return m_undoStack.empty() ? QString() : m_undoStack.back().first;
}

QString UndoManager::redoText() const
{
    return m_redoStack.empty() ? QString() : m_redoStack.back().first;
}

void UndoManager::clear()
{
    m_undoStack.clear();
    m_redoStack.clear();
    emit stateChanged();
}
