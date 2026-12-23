#include "FileStorage.h"
#include "Exceptions.h"
#include "ExerciseFactory.h"
#include "RecordFormat.h"
#include "TextExercise.h"

#include <QFile>
#include <QMap>
#include <QSet>
#include <QRegularExpression>
#include <QFileInfo>
#include <QSaveFile>
#include <QTextStream>

namespace {
const QString kUsersFile = QStringLiteral("users.txt");
const QString kExercisesFile = QStringLiteral("exercises.txt");
const QString kSessionsFile = QStringLiteral("sessions.txt");
const QString kErrorsFile = QStringLiteral("errors.txt");
}

FileStorage::FileStorage(const QString& dataDir)
    : m_dataDir(dataDir)
{
}

QStringList FileStorage::readLines(const QString& fileName) const
{
    const QString path = filePath(fileName);
    QFile file(path);
    if (!file.exists())
        throw fileError(path, QStringLiteral("Файл не найден"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        throw fileError(path, QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString()));
    QTextStream in(&file);
    QStringList lines;
    while (!in.atEnd())
        lines << in.readLine();
    return lines;
}

void FileStorage::replaceFile(const QString& path, const QByteArray& data)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        throw fileError(path, QString("Не удалось записать %1. %2").arg(path, file.errorString()));
}

void FileStorage::saveAll(const Repository<UserProfile>& users, const Repository<Exercise>& exercises,
                          const Repository<SessionResult>& sessions)
{
    QMap<QString, QByteArray> files;
    files[kUsersFile] = "# id;login;displayName;role;language;goalWpm;createdAt\n";
    files[kExercisesFile] = "# id;type;language;title;level;authorId;...\n";
    files[kSessionsFile] = "# id;userId;exerciseId;language;startedAt;durationMs;totalKeys;correctKeys;completed;passed;title;firstCorrect\n";
    files[kErrorsFile] = "# sessionId;symbol;attempts;errors\n";
    for (const auto& user : users)
        files[kUsersFile] += joinRecord(user->toRecord()).toUtf8() + '\n';
    for (const auto& ex : exercises) {
        files[kExercisesFile] += joinRecord(ex->toRecord()).toUtf8() + '\n';
        auto* text = dynamic_cast<TextExercise*>(ex.get());
        if (text && !text->textFile().isEmpty())
            files[text->textFile()] = text->text().toUtf8() + '\n';
    }
    for (const auto& result : sessions) {
        files[kSessionsFile] += joinRecord(result->toRecord()).toUtf8() + '\n';
        for (const auto& fields : result->statsToRecords())
            files[kErrorsFile] += joinRecord(fields).toUtf8() + '\n';
    }

    // Сначала читаем все прежние версии. Записываем только изменённые файлы.
    QMap<QString, QByteArray> before;
    QStringList changed;
    if (!m_dataDir.mkpath("texts") || QFileInfo(filePath("texts")).isSymLink())
        throw fileError(dataDir(), "Недоступна папка текстов");
    for (auto it = files.cbegin(); it != files.cend(); ++it) {
        const QString path = filePath(it.key());
        QFile old(path);
        if (QFileInfo(path).isSymLink())
            throw fileError(path, "Вместо файла данных обнаружена ссылка");
        if (old.exists()) {
            if (!old.open(QIODevice::ReadOnly))
                throw fileError(path, "Не удалось прочитать прежнюю версию " + path);
            before[it.key()] = old.readAll();
            if (old.error() != QFileDevice::NoError)
                throw fileError(path, old.errorString());
            if (it.value() == before[it.key()])
                continue;
        }
        changed << it.key();
    }

    int saved = 0;
    try {
        for (const auto& name : changed) {
            replaceFile(filePath(name), files[name]);
            ++saved;
        }
    } catch (const TrainerException&) {
        while (saved > 0) {
            const QString name = changed.at(--saved);
            if (before.contains(name))
                replaceFile(filePath(name), before[name]);
            else if (!QFile::remove(filePath(name)))
                throw fileError(filePath(name), "Не удалось откатить запись " + name);
        }
        throw;
    }
}

QStringList FileStorage::splitRecord(const QString& line)
{
    return RecordFormat::split(line);
}

QString FileStorage::joinRecord(const QStringList& fields)
{
    return RecordFormat::join(fields);
}

QString FileStorage::readText(const QString& fileName) const
{
    static const QRegularExpression validPath("^texts/[A-Za-z0-9_-]+[.]txt$");
    const QString path = filePath(fileName);
    if (!validPath.match(fileName).hasMatch() || QFileInfo(path).isSymLink()
        || QFileInfo(filePath("texts")).isSymLink())
        throw fileError(path, "Недопустимое имя файла с текстом");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        throw fileError(path, QStringLiteral("Не удалось открыть файл текста"));
    QTextStream in(&file);
    return in.readAll().trimmed();
}

void FileStorage::loadUsers(Repository<UserProfile>& repo)
{
    repo.clear();
    const QStringList lines = readLines(kUsersFile);
    QSet<QString> logins;
    for (int i = 0; i < lines.size(); ++i) {
        if (RecordFormat::isSkipped(lines[i]))
            continue;
        try {
            auto u = std::make_shared<UserProfile>();
            u->fromRecord(splitRecord(lines[i]));
            u->validate();
            if (u->id() <= 0 || logins.contains(u->login().toLower()))
                throw invalidField("login", "Повтор логина или неверный идентификатор");
            logins.insert(u->login().toLower());
            repo.add(u);
        } catch (const TrainerException& e) {
            throw formatError(filePath(kUsersFile), i + 1, e.message());
        }
    }
}

void FileStorage::loadExercises(Repository<Exercise>& repo, const Repository<UserProfile>& users)
{
    repo.clear();
    const QStringList lines = readLines(kExercisesFile);
    QSet<QString> paths;
    const QString path = filePath(kExercisesFile);
    for (int i = 0; i < lines.size(); ++i) {
        if (RecordFormat::isSkipped(lines[i]))
            continue;
        std::shared_ptr<Exercise> ex;
        try {
            ex = ExerciseFactory::fromRecord(splitRecord(lines[i]));
        } catch (const TrainerException& e) {
            throw formatError(path, i + 1, e.message());
        }
        if (ex->id() <= 0 || (ex->authorId() != 0 && !users.findById(ex->authorId())))
            throw formatError(path, i + 1, "Недопустимый номер упражнения или автора");
        if (auto* text = dynamic_cast<TextExercise*>(ex.get())) {
            if (!text->textFile().isEmpty()) {
                const QString key = text->textFile().toLower();
                if (paths.contains(key))
                    throw formatError(path, i + 1, "Два упражнения ссылаются на один текст");
                paths.insert(key);
                try {
                    text->setText(readText(text->textFile()));
                } catch (const TrainerException& e) {
                    throw formatError(path, i + 1, e.message() + " " + e.path());
                }
            }
        }
        try {
            ex->validate();
            repo.add(ex);
        } catch (const TrainerException& e) {
            throw formatError(path, i + 1, e.message());
        }
    }
}

void FileStorage::loadSessions(Repository<SessionResult>& repo, const Repository<UserProfile>& users)
{
    repo.clear();
    if (!QFileInfo::exists(filePath(kSessionsFile)) && !QFileInfo::exists(filePath(kErrorsFile)))
        return;
    QStringList lines = readLines(kSessionsFile);
    const QString path = filePath(kSessionsFile);
    for (int i = 0; i < lines.size(); ++i) {
        if (RecordFormat::isSkipped(lines[i]))
            continue;
        auto r = std::make_shared<SessionResult>();
        try {
            r->fromRecord(splitRecord(lines[i]));
        } catch (const TrainerException& e) {
            throw formatError(path, i + 1, e.message());
        }
        if (!users.findById(r->userId()))
            throw formatError(path, i + 1, "В результате указан неизвестный профиль");
        try {
            repo.add(r);
        } catch (const TrainerException& e) {
            throw formatError(path, i + 1, e.message());
        }
    }

    lines = readLines(kErrorsFile);
    const QString errPath = filePath(kErrorsFile);
    for (int i = 0; i < lines.size(); ++i) {
        if (RecordFormat::isSkipped(lines[i]))
            continue;
        const QStringList f = splitRecord(lines[i]);
        bool ok1 = false, ok2 = false, ok3 = false;
        const int sessionId = f.size() >= 4 ? f[0].toInt(&ok1) : 0;
        const int attempts = f.size() >= 4 ? f[2].toInt(&ok2) : 0;
        const int errors = f.size() >= 4 ? f[3].toInt(&ok3) : 0;
        if (f.size() != 4 || attempts < 1 || f[1].size() != 1 || !ok1 || !ok2 || !ok3 || errors < 0 || errors > attempts)
            throw formatError(errPath, i + 1,
                                      QStringLiteral("Ожидалась запись «sessionId;symbol;attempts;errors»"));
        auto r = repo.findById(sessionId);
        if (!r || r->charStats().count(f[1].at(0)))
            throw formatError(errPath, i + 1, "Неизвестный сеанс или повторяющийся символ");
        r->setCharStat(f[1].at(0), attempts, errors);
    }
}

// ---------------- раскладки и словари

KeyboardLayout FileStorage::loadLayout(Language lang)
{
    const QDir dir(filePath(QStringLiteral("layouts")));
    const QStringList files = dir.entryList({QStringLiteral("*.layout")}, QDir::Files, QDir::Name);
    for (const QString& name : files) {
        KeyboardLayout layout;
        layout.loadFromFile(dir.absoluteFilePath(name));
        if (layout.language() == lang)
            return layout;
    }
    throw fileError(dir.absolutePath(),
                        QStringLiteral("Не найден файл раскладки для языка «%1»").arg(Enums::languageName(lang)));
}

Dictionary FileStorage::loadDictionary(Language lang)
{
    Dictionary dict;
    Words::load(dict, filePath(QStringLiteral("dictionaries/%1.txt").arg(Enums::languageToCode(lang))));
    return dict;
}

// ---------------- отчёт CSV

void FileStorage::exportCsv(const QString& path, const std::vector<std::shared_ptr<SessionResult>>& results,
                            const Repository<Exercise>& exercises, const Repository<UserProfile>& users)
{
    auto csv = [](QString v) {
        v.replace('\n', ' ');
        v.replace('\r', ' ');
        const QString trimmed = v.trimmed();
        if (!trimmed.isEmpty() && QString("=+-@").contains(trimmed.front()))
            v.prepend(QLatin1Char(39));
        if (v.contains(QLatin1Char(';')) || v.contains(QLatin1Char('"'))) {
            v.replace(QLatin1String("\""), QLatin1String("\"\""));
            v = QLatin1Char('"') + v + QLatin1Char('"');
        }
        return v;
    };
    auto num = [](double v) { return QString::number(v, 'f', 1).replace(QLatin1Char('.'), QLatin1Char(',')); };

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        throw fileError(path, QStringLiteral("Не удалось создать файл отчёта: %1").arg(file.errorString()));
    QTextStream out(&file);
    out.setGenerateByteOrderMark(true);
    out << "Дата;Пользователь;Язык;Упражнение;Время;CPM;WPM;Точность, %;Состояние\r\n";
    for (const auto& r : results) {
        const auto ex = exercises.findById(r->exerciseId());
        const auto user = users.findById(r->userId());
        const qint64 sec = r->durationMs() / 1000;
        out << csv(r->startedAt().toString(QStringLiteral("dd.MM.yyyy HH:mm"))) << ';'
            << csv(user ? user->displayName() : QStringLiteral("—")) << ';'
            << csv(Enums::languageName(r->language())) << ';'
            << csv(!r->exerciseTitle().isEmpty() ? r->exerciseTitle() : ex ? ex->title() : "упражнение удалено") << ';'
            << QStringLiteral("%1:%2").arg(sec / 60).arg(sec % 60, 2, 10, QLatin1Char('0')) << ';'
            << num(r->cpm()) << ';' << num(r->wpm()) << ';' << num(r->accuracy()) << ';'
            << (r->passed() ? "зачтено" : r->completed() ? "не зачтено" : "прервано") << "\r\n";
    }
    out.flush();
    if (!file.commit())
        throw fileError(path, QStringLiteral("Не удалось сохранить файл отчёта"));
}
