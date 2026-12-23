#pragma once

#include "Dictionary.h"
#include "Exercise.h"
#include "ExerciseSession.h"
#include "FileStorage.h"
#include "KeyboardLayout.h"
#include "Repository.h"
#include "SessionFilter.h"
#include "SessionResult.h"
#include "UndoManager.h"
#include "UserProfile.h"

#include <QObject>
#include <map>
#include <set>
#include <memory>
#include <tuple>
#include <vector>

// Контроллер: владеет данными программы и выполняет операции над ними через команды
class TrainerController : public QObject
{
    Q_OBJECT

public:
    // символ, количество попыток, количество ошибок
    using CharStat = std::tuple<QChar, int, int>;

    explicit TrainerController(const QString& dataDir, QObject* parent = nullptr);
    ~TrainerController() override;

    void loadAll();
    void saveAll();

    void login(int userId);
    std::shared_ptr<UserProfile> currentUser() const { return m_currentUser; }
    std::shared_ptr<UserProfile> user(int id) const { return m_users.findById(id); }
    std::vector<std::shared_ptr<UserProfile>> users() const { return m_users.all(); }

    const KeyboardLayout& layout(Language lang) const;
    const Dictionary* dictionary(Language lang) const;
    std::vector<std::shared_ptr<Exercise>> exercises(Language lang) const;
    std::shared_ptr<Exercise> exercise(int id) const { return m_exercises.findById(id); }

    ExerciseSession* startSession(int exerciseId);
    SessionResult finishSession();
    void abortSession();
    ExerciseSession* session() const { return m_session.get(); }

    void addUser(std::shared_ptr<UserProfile> user);
    void editUser(std::shared_ptr<UserProfile> user);
    void removeUser(int id);
    void addExercise(std::shared_ptr<Exercise> ex);
    void editExercise(std::shared_ptr<Exercise> ex);
    void removeExercise(int id);
    void removeSessions(const std::set<int>& ids);
    bool canModify(const Exercise& ex) const;

    void undo();
    void redo();
    UndoManager& undoManager() { return m_undo; }

    std::vector<std::shared_ptr<SessionResult>> searchSessions(const SessionFilter& filter) const;
    QString problemChars(Language lang, int n) const;
    std::vector<CharStat> charStatistics(Language lang) const;
    bool hasPassed(int exerciseId) const;
    void exportReport(const QString& path, const SessionFilter& filter);

    QString dataDir() const { return m_storage.dataDir(); }
    QStringList loadWarnings() const { return m_storage.warnings(); }

signals:
    void dataChanged();

private:
    void requireUser() const;
    void checkSymbols(const Exercise& ex) const;
    void onUndoStateChanged();

    FileStorage m_storage;
    Repository<UserProfile> m_users;
    Repository<Exercise> m_exercises;
    Repository<SessionResult> m_sessions;
    std::map<Language, KeyboardLayout> m_layouts;
    std::map<Language, Dictionary> m_dictionaries;
    UndoManager m_undo;
    std::shared_ptr<UserProfile> m_currentUser;
    std::unique_ptr<ExerciseSession> m_session;
};
