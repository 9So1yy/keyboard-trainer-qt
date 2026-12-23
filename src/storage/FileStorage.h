#pragma once

#include "Dictionary.h"
#include "Exercise.h"
#include "KeyboardLayout.h"
#include "Repository.h"
#include "SessionResult.h"
#include "UserProfile.h"

#include <QDir>
#include <QStringList>
#include <memory>
#include <vector>

// Чтение и запись всех файлов данных каталога data
class FileStorage
{
public:
    explicit FileStorage(const QString& dataDir);

    void loadUsers(Repository<UserProfile>& repo);
    void saveAll(const Repository<UserProfile>& users, const Repository<Exercise>& exercises,
                 const Repository<SessionResult>& sessions);
    void loadExercises(Repository<Exercise>& repo, const Repository<UserProfile>& users);
    void loadSessions(Repository<SessionResult>& repo, const Repository<UserProfile>& users);
    KeyboardLayout loadLayout(Language lang);
    Dictionary loadDictionary(Language lang);
    void exportCsv(const QString& path, const std::vector<std::shared_ptr<SessionResult>>& results,
                   const Repository<Exercise>& exercises, const Repository<UserProfile>& users);

    QString dataDir() const { return m_dataDir.absolutePath(); }
    QString filePath(const QString& fileName) const { return m_dataDir.absoluteFilePath(fileName); }
    // Предупреждения, накопленные при загрузке (пропущенные записи, отсутствующие файлы)
    QStringList warnings() const { return m_warnings; }
    void clearWarnings() { m_warnings.clear(); }

private:
    QStringList readLines(const QString& fileName) const;
    static void replaceFile(const QString& path, const QByteArray& data);
    static QStringList splitRecord(const QString& line);
    static QString joinRecord(const QStringList& fields);
    QString readText(const QString& fileName) const;

    QDir m_dataDir;
    QStringList m_warnings;
};
