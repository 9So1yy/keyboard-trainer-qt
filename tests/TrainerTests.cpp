// Модульные тесты логики тренажёра (Qt Test)
#include "LessonExercise.h"
#include "Algorithms.h"
#include "Command.h"
#include "Dictionary.h"
#include "Exceptions.h"
#include "ExerciseFactory.h"
#include "ExerciseSession.h"
#include "FileStorage.h"
#include "KeyboardLayout.h"
#include "List.h"
#include "RecordFormat.h"
#include "Repository.h"
#include "SessionFilter.h"
#include "TextExercise.h"
#include "TrainerController.h"
#include "UndoManager.h"

#include <QTemporaryDir>
#include <numeric>
#include <QtTest>


class TrainerTests : public QObject
{
    Q_OBJECT

private:
    static QString dataDir() { return QDir(QCoreApplication::applicationDirPath()).filePath("data"); }

    // Копия каталога data во временный каталог, чтобы тесты не меняли исходные файлы
    static bool copyDir(const QString& from, const QString& to)
    {
        QDir src(from);
        QDir().mkpath(to);
        for (const QFileInfo& fi : src.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QString target = to + QLatin1Char('/') + fi.fileName();
            if (fi.isDir()) {
                if (!copyDir(fi.absoluteFilePath(), target))
                    return false;
            } else if (fi.fileName() != QLatin1String("settings.ini") &&
                       fi.fileName() != QLatin1String("sessions.txt") &&
                       fi.fileName() != QLatin1String("errors.txt")) {
                if (!QFile::copy(fi.absoluteFilePath(), target))
                    return false;
            }
        }
        return true;
    }

private slots:
    void listAndIterators()
    {
        Repository<UserProfile> users;
        for (int i = 1; i <= 5; ++i)
            users.add(std::make_shared<UserProfile>());
        QCOMPARE(users.size(), std::size_t(5));
        auto it = users.begin();
        QCOMPARE((*it++)->id(), 1);
        QCOMPARE((*it)->id(), 2);
        auto last = users.end();
        QCOMPARE((*--last)->id(), 5);
        auto second = users.remove(2);
        users.insertAt(1, second);
        QCOMPARE(users.indexOf(2), 1);
        int sum = 0;
        for (const auto& user : users) sum += user->id();
        QCOMPARE(sum, 15);
    }

    void algorithms()
    {
        std::list<int> list;
        for (int v : {5, 3, 9, 1, 7, 3})
            list.push_back(v);
        Algorithms::mergeSort(list, std::less<int>());
        std::vector<int> sorted(list.begin(), list.end());
        QCOMPARE(sorted, (std::vector<int>{1, 3, 3, 5, 7, 9}));
        auto found = Algorithms::findIf(list.begin(), list.end(), [](int v) { return v > 4; });
        QCOMPARE(*found, 5);
        std::vector<int> odd;
        Algorithms::copyIf(list.begin(), list.end(), std::back_inserter(odd), [](int v) { return v % 3 == 0; });
        QCOMPARE(odd, (std::vector<int>{3, 3, 9}));
        QVERIFY(Algorithms::binarySearch(sorted.begin(), sorted.end(), 7) != sorted.end());
        QVERIFY(Algorithms::binarySearch(sorted.begin(), sorted.end(), 4) == sorted.end());
    }

    void recordEscaping()
    {
        const QStringList fields{QStringLiteral("a;b"), QStringLiteral("c\\d"), QStringLiteral("e\nf"), QString()};
        QCOMPARE(RecordFormat::split(RecordFormat::join(fields)), fields);
        QCOMPARE(RecordFormat::split(QStringLiteral("wxcvbn,\\;:!")).size(), 1);
    }

    void repositoryAndUndo()
    {
        Repository<UserProfile> repo;
        UndoManager undo;
        auto u = std::make_shared<UserProfile>(QStringLiteral("tester"), QStringLiteral("Тест"), UserRole::Student);
        undo.execute(change(repo, u));
        QCOMPARE(repo.size(), std::size_t(1));
        const int id = u->id();

        auto edited = std::shared_ptr<UserProfile>(u->clone());
        edited->setDisplayName(QStringLiteral("Изменён"));
        undo.execute(change(repo, u, edited));
        QCOMPARE(repo.findById(id)->displayName(), QStringLiteral("Изменён"));
        QVERIFY(undo.undo());
        QCOMPARE(repo.findById(id)->displayName(), QStringLiteral("Тест"));
        QVERIFY(undo.redo());
        QCOMPARE(repo.findById(id)->displayName(), QStringLiteral("Изменён"));

        auto other = std::make_shared<UserProfile>(QStringLiteral("second"), QStringLiteral("Второй"), UserRole::Teacher);
        repo.add(other);
        const QString label = QStringLiteral("Удаление двух");
    std::vector<Command> steps;
        steps.push_back(change(repo, id));
        steps.push_back(change(repo, other->id()));
        undo.execute(group(label, std::move(steps)));
        QVERIFY(repo.isEmpty());
        QVERIFY(undo.undo());
        QCOMPARE(repo.size(), std::size_t(2));
        QCOMPARE(repo.indexOf(id), 0);   // прежняя позиция восстановлена

        QVERIFY_THROWS_EXCEPTION(TrainerException, repo.remove(999));
    }

    void validation()
    {
        UserProfile u(QStringLiteral("ab"), QStringLiteral("x"), UserRole::Student);
        QVERIFY_THROWS_EXCEPTION(TrainerException, u.validate());
        LessonExercise lesson;
        lesson.setTitle(QStringLiteral("Урок"));
        QVERIFY_THROWS_EXCEPTION(TrainerException, lesson.validate());   // пустой набор символов
        QVERIFY_THROWS_EXCEPTION(TrainerException,
                                 ExerciseFactory::fromRecord({QStringLiteral("1"), QStringLiteral("unknown")}));
    }

    void exercisesPolymorphism()
    {
        auto ex = ExerciseFactory::fromRecord(RecordFormat::split(QStringLiteral("1;lesson;ru;Основной ряд;1;0;фываолдж;200;95")));
        QCOMPARE(ex->type(), ExerciseType::Lesson);
        const QString text = ex->generateText(nullptr);
        QVERIFY(text.size() >= 200);
        QVERIFY(text.endsWith('.'));
        QVERIFY(text.contains(", ") || text.contains(". "));
        QCOMPARE(RecordFormat::join(ex->toRecord()), QStringLiteral("1;lesson;ru;Основной ряд;1;0;фываолдж;200;95"));

        std::unique_ptr<Exercise> copy(ex->clone());
        QCOMPARE(copy->type(), ExerciseType::Lesson);
        QVERIFY(dynamic_cast<LessonExercise*>(copy.get()) != nullptr);

        auto sprint = ExerciseFactory::fromRecord(RecordFormat::split(QStringLiteral("11;sprint;en;Sprint 60 s;4;0;;60;30")));
        QCOMPARE(sprint->timeLimitSec(), 60);
    }

    void layoutsAndDeadKeys()
    {
        FileStorage storage(dataDir());
        const KeyboardLayout fr = storage.loadLayout(Language::French);
        QCOMPARE(fr.name(), QStringLiteral("AZERTY"));
        QVERIFY(fr.findKey(16) && fr.findKey(16)->normal == QLatin1Char('a'));
        QVERIFY(fr.findKey(26)->isDead);
        QCOMPARE(fr.compose(QChar(0x5E), QLatin1Char('e')), QChar(0xEA));   // ^ + e = ê
        QCOMPARE(fr.keysFor(QChar(0xEA)).size(), std::size_t(2));           // мёртвая клавиша + e
        QCOMPARE(fr.fingerFor(QLatin1Char('m')), Finger::RightPinky);
        QVERIFY(fr.findKey(39)->isHome);

        const KeyboardLayout ru = storage.loadLayout(Language::Russian);
        QCOMPARE(ru.keysFor(QLatin1Char(',')).size(), std::size_t(2));      // запятая — с Shift
        QCOMPARE(ru.fingerFor(QChar(0x0430)), Finger::LeftIndex);           // «а»

        const Dictionary dict = storage.loadDictionary(Language::English);
        QVERIFY(Words::contains(dict, QStringLiteral("keyboard")));
        QVERIFY(!Words::contains(dict, QStringLiteral("qwzx")));
    }

    void sessionProcessing()
    {
        FileStorage storage(dataDir());
        const KeyboardLayout fr = storage.loadLayout(Language::French);
        auto ex = std::make_shared<TextExercise>();
        ex->setLanguage(Language::French);
        ex->setText(QStringLiteral("fête"));
        ExerciseSession s(ex, ex->generateText(nullptr), &fr, 1);
        s.start();
        QCOMPARE(s.processKey(QStringLiteral("f"), Qt::Key_F, 33), KeyCheck::Correct);
        QCOMPARE(s.processKey(QStringLiteral("x"), Qt::Key_X, 45), KeyCheck::Wrong);
        // Мёртвая клавиша ^, затем e (как в Linux — без объединения системой)
        QCOMPARE(s.processKey(QString(), Qt::Key_Dead_Circumflex, 26), KeyCheck::Pending);
        QCOMPARE(s.processKey(QStringLiteral("e"), Qt::Key_E, 18), KeyCheck::Correct);
        // Уже объединённый системой символ (как в Windows)
        QCOMPARE(s.processKey(QStringLiteral("t"), Qt::Key_T, 20), KeyCheck::Correct);
        QCOMPARE(s.processKey(QStringLiteral("\b"), Qt::Key_Backspace, 14), KeyCheck::Ignored);
        QCOMPARE(s.processKey(QStringLiteral("e"), Qt::Key_E, 18), KeyCheck::Correct);
        QCOMPARE(s.state(), SessionState::Finished);
        const SessionResult r = s.finish();
        QCOMPARE(r.totalKeys(), 5);
        QCOMPARE(r.correctKeys(), 4);
        QCOMPARE(r.accuracy(), 80.0);
        QCOMPARE(r.charStats().at(QChar(0xEA)).first, 2);   // «ê»: 1 ошибка + 1 верное
        QCOMPARE(r.charStats().at(QChar(0xEA)).second, 1);
    }

    void metricsFormulas()
    {
        SessionResult m;
        for (int i = 0; i < 90; ++i)
            m.registerKey(QLatin1Char('a'), QLatin1Char('a'));
        for (int i = 0; i < 10; ++i)
            m.registerKey(QLatin1Char('b'), QLatin1Char('x'));
        m.recalculate(60000);
        QCOMPARE(m.cpm(), 89.0);       // (1.1)
        QCOMPARE(m.wpm(), 17.8);       // (1.2)
        QCOMPARE(m.accuracy(), 90.0);  // (1.3)
        QCOMPARE(m.problemChars(1), QStringLiteral("b"));
    }

    void controllerRoundTrip()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        QVERIFY(copyDir(dataDir(), tmp.path()));

        TrainerController c(tmp.path());
        c.loadAll();
        QVERIFY(c.loadWarnings().isEmpty());
        QCOMPARE(c.users().size(), std::size_t(3));
        QCOMPARE(c.exercises(Language::French).size(), std::size_t(10));
        c.login(1);

        // Тренировка по первому русскому уроку
        ExerciseSession* s = c.startSession(1);
        s->start();
        const KeyboardLayout& ru = c.layout(Language::Russian);
        for (int i = 0; i < 30 && s->state() == SessionState::Running; ++i) {
            const QChar ch = s->expectedChar();
            const int sc = ru.keys()[static_cast<std::size_t>(ru.keysFor(ch).front())].scanCode;
            s->processKey(i == 3 ? QString(ch == QChar(0x043F) ? QChar(0x0430) : QChar(0x043F)) : QString(ch), 0, sc);
        }
        const SessionResult r = c.finishSession();
        QCOMPARE(r.totalKeys(), 30);
        QCOMPARE(r.correctKeys(), 29);

        // Адаптивное упражнение получает проблемные символы из статистики
        ExerciseSession* adaptive = c.startSession(20);
        QVERIFY(!adaptive->text().isEmpty());
        c.abortSession();

        auto filter = makeFilter(1);
        QCOMPARE(c.searchSessions(filter).size(), std::size_t(1));

        // Удаление профиля вместе с результатами и отмена одной командой
        c.login(2);
        c.removeUser(1);
        QVERIFY(!c.user(1));
        QCOMPARE(c.searchSessions(filter).size(), std::size_t(0));
        c.undo();
        QVERIFY(c.user(1));
        QCOMPARE(c.searchSessions(filter).size(), std::size_t(1));

        // Преподаватель меняет встроенное упражнение; ученик — не может
        auto ex = std::shared_ptr<Exercise>(c.exercise(6)->clone());
        ex->setTitle(QStringLiteral("Home row (edited)"));
        c.editExercise(ex);
        c.login(3);
        QVERIFY_THROWS_EXCEPTION(TrainerException, c.removeExercise(6));

        // Повторная загрузка из файлов
        TrainerController reloaded(tmp.path());
        reloaded.loadAll();
        QCOMPARE(reloaded.exercise(6)->title(), QStringLiteral("Home row (edited)"));
        const auto stored = reloaded.searchSessions(filter);
        QCOMPARE(stored.size(), std::size_t(1));
        QCOMPARE(stored.front()->correctKeys(), 29);
        QVERIFY(!stored.front()->charStats().empty());

        c.exportReport(tmp.filePath(QStringLiteral("report.csv")), filter);
        QFile csv(tmp.filePath(QStringLiteral("report.csv")));
        QVERIFY(csv.open(QIODevice::ReadOnly));
        QVERIFY(csv.readAll().startsWith("\xEF\xBB\xBF"));
    }

    void brokenFileReportsLine()
    {
        QTemporaryDir tmp;
        QVERIFY(copyDir(dataDir(), tmp.path()));
        QFile f(tmp.filePath(QStringLiteral("users.txt")));
        QVERIFY(f.open(QIODevice::Append | QIODevice::Text));
        f.write("4;bad;Ошибка;student;de;40;2026-10-01T18:30:00\n");
        f.close();
        TrainerController c(tmp.path());
        try {
            c.loadAll();
            QFAIL("ожидалось TrainerException");
        } catch (const TrainerException& e) {
            QCOMPARE(e.line(), 5);
            QVERIFY(e.path().endsWith(QStringLiteral("users.txt")));
        }
    }

    void allThirtyExercisesAreTypable()
    {
        QTemporaryDir tmp;
        QVERIFY(copyDir(dataDir(), tmp.path()));
        TrainerController c(tmp.path());
        c.loadAll();
        c.login(1);
        for (const auto lang : Enums::allLanguages()) {
            const auto& layout = c.layout(lang);
            const auto list = c.exercises(lang);
            QCOMPARE(list.size(), std::size_t(10));
            std::set<ExerciseType> kinds;
            for (const auto& ex : list) {
                kinds.insert(ex->type());
                auto* s = c.startSession(ex->id());
                QVERIFY(!s->text().isEmpty());
                QVERIFY(s->text().contains(' '));
                QVERIFY(s->text().contains('.') || s->text().contains('?'));
                s->start();
                for (QChar ch : s->text()) {
                    QVERIFY2(layout.contains(ch), qPrintable(ex->title() + " " + ch));
                    QCOMPARE(s->processKey(QString(ch), 0, 0), KeyCheck::Correct);
                }
                QCOMPARE(s->state(), SessionState::Finished);
                QVERIFY(s->finish().completed());
                c.abortSession();
            }
            QCOMPARE(kinds.size(), std::size_t(4));
        }
    }

    void incompleteResultDoesNotPass()
    {
        QTemporaryDir tmp;
        QVERIFY(copyDir(dataDir(), tmp.path()));
        TrainerController c(tmp.path());
        c.loadAll();
        c.login(1);
        auto* s = c.startSession(27);
        s->start();
        s->processKey("У", 0, 0);
        const auto r = c.finishSession();
        QCOMPARE(r.accuracy(), 100.0);
        QVERIFY(!r.completed() && !r.passed() && !c.hasPassed(27));
        TrainerController other(tmp.path());
        other.loadAll();
        other.login(1);
        QVERIFY(!other.hasPassed(27));
        QCOMPARE(other.searchSessions({}).size(), std::size_t(1));
    }

    void completedResultAndUndo()
    {
        QTemporaryDir tmp;
        QVERIFY(copyDir(dataDir(), tmp.path()));
        TrainerController c(tmp.path());
        c.loadAll();
        c.login(1);
        auto* s = c.startSession(29);
        s->start();
        s->processKey("x", 0, 0);
        for (QChar ch : s->text())
            s->processKey(QString(ch), 0, 0);
        auto r = c.finishSession();
        QVERIFY(r.completed() && r.passed() && c.hasPassed(29));
        QCOMPARE(r.errorKeys(), 1);
        c.undo();
        QVERIFY(!c.hasPassed(29));
        c.redo();
        QVERIFY(c.hasPassed(29));
        TrainerController other(tmp.path());
        other.loadAll();
        other.login(1);
        QVERIFY(other.hasPassed(29));
        QCOMPARE(other.searchSessions({})[0]->exerciseTitle(), "Première ligne");
    }

    void noInputDoesNotCreateRecord()
    {
        QTemporaryDir tmp;
        QVERIFY(copyDir(dataDir(), tmp.path()));
        TrainerController c(tmp.path());
        c.loadAll();
        c.login(1);
        auto* s = c.startSession(6);
        s->start();
        QCOMPARE(s->processKey({}, Qt::Key_Shift, 42), KeyCheck::Ignored);
        QCOMPARE(c.finishSession().totalKeys(), 0);
        QVERIFY(c.searchSessions({}).empty());
    }

    void pauseAndUnicode()
    {
        auto ex = std::make_shared<TextExercise>();
        const auto layout = FileStorage(dataDir()).loadLayout(Language::French);
        ExerciseSession s(ex, "êëa", &layout, 1);
        s.start();
        QCOMPARE(s.processKey(QStringLiteral("e\u0302"), 0, 0), KeyCheck::Correct);
        s.pause();
        const auto t = s.elapsedMs();
        QTest::qWait(35);
        QCOMPARE(t, s.elapsedMs());
        QCOMPARE(s.processKey("ë", 0, 0), KeyCheck::Ignored);
        s.resume();
        QCOMPARE(s.processKey("¨", 0, 26), KeyCheck::Pending);
        QCOMPARE(s.processKey("e", 0, 18), KeyCheck::Correct);
        QCOMPARE(s.processKey("^", 0, 26), KeyCheck::Pending);
        s.processKey({}, Qt::Key_Backspace, 14);
        QCOMPARE(s.processKey("a", 0, 16), KeyCheck::Correct);
        QCOMPARE(s.finish().totalKeys(), 3);
    }

    void sprintDeadline()
    {
        auto ex = std::make_shared<TextExercise>(true);
        ex->setTimeLimitSec(10);
        ExerciseSession s(ex, "abcdefghijkl", nullptr, 1);
        QSignalSpy spy(&s, &ExerciseSession::finished);
        s.start();
        QCOMPARE(s.remainingSec(), 10);
        s.processKey("a", 0, 0);
        QVERIFY(spy.wait(12000));
        QCOMPARE(s.remainingSec(), 0);
        QCOMPARE(s.elapsedMs(), qint64(10000));
        QCOMPARE(s.processKey("b", 0, 0), KeyCheck::Ignored);
        const auto r = s.finish();
        QCOMPARE(r.correctKeys(), 1);
        QVERIFY(r.completed() && !r.passed());
        QCOMPARE(spy.count(), 1);
    }

    void rankAndAdaptation()
    {
        const SessionResult::CharStats stats{
            {'a', {10, 3}}, {'b', {4, 2}}, {'c', {2, 2}}, {'d', {8, 4}},
            {'e', {4, 2}}, {' ', {10, 9}}, {'f', {5, 0}}};
        QCOMPARE(SessionResult::rankProblemChars(stats, 4, 3), "dbea");
        LessonExercise ex(true);
        ex.setProblemChars("д");
        ex.setLength(55);
        const QString t = ex.generateText(nullptr);
        QVERIFY(t.size() >= 55);
        QVERIFY(t.contains("д", Qt::CaseInsensitive));
        QVERIFY(t.endsWith('.'));
        QVERIFY(t.contains(' '));
    }

    void editExerciseAndRestoreFile()
    {
        QTemporaryDir tmp;
        QVERIFY(copyDir(dataDir(), tmp.path()));
        TrainerController c(tmp.path());
        c.loadAll();
        c.login(1);
        auto x = std::make_shared<TextExercise>();
        x->setTitle("Мой текст");
        x->setText("Печать");
        c.addExercise(x);
        const int id = x->id();
        auto y = std::shared_ptr<TextExercise>(x->clone());
        y->setText("Замена");
        c.editExercise(y);
        QCOMPARE(c.exercise(id)->generateText(nullptr), "Замена");
        c.undo();
        QCOMPARE(c.exercise(id)->generateText(nullptr), "Печать");
        c.removeExercise(id);
        QVERIFY(!c.exercise(id));
        QVERIFY(!c.undoManager().canRedo());
        c.undo();
        TrainerController other(tmp.path());
        other.loadAll();
        QCOMPARE(other.exercise(id)->generateText(nullptr), "Печать");
        y->setText("未知");
        QVERIFY_THROWS_EXCEPTION(TrainerException, c.editExercise(y));
    }

    void deleteSeveralAndRestore()
    {
        QTemporaryDir tmp;
        QVERIFY(copyDir(dataDir(), tmp.path()));
        TrainerController c(tmp.path());
        c.loadAll();
        c.login(1);
        std::set<int> ids;
        for (int id : {27, 28, 29}) {
            auto* s = c.startSession(id);
            s->start();
            s->processKey(QString(s->expectedChar()), 0, 0);
            ids.insert(c.finishSession().id());
        }
        c.removeSessions(ids);
        QVERIFY(c.searchSessions({}).empty());
        c.undo();
        QCOMPARE(c.searchSessions({}).size(), std::size_t(3));
        c.login(3);
        QVERIFY(c.searchSessions({}).empty());
        QVERIFY_THROWS_EXCEPTION(TrainerException, c.removeSessions(ids));
        QVERIFY(!c.undoManager().canUndo());
        c.login(2);
        QCOMPARE(c.searchSessions({}).size(), std::size_t(3));
    }

    void rolesAndUsers()
    {
        QTemporaryDir tmp;
        QVERIFY(copyDir(dataDir(), tmp.path()));
        TrainerController c(tmp.path());
        c.loadAll();
        c.login(1);
        auto x = std::make_shared<TextExercise>();
        x->setTitle("Тема");
        x->setText("Тест");
        c.addExercise(x);
        QVERIFY_THROWS_EXCEPTION(TrainerException, c.removeUser(3));
        QVERIFY_THROWS_EXCEPTION(TrainerException, c.editUser(c.user(2)));
        c.login(2);
        c.removeUser(1);
        QCOMPARE(c.exercise(x->id())->authorId(), 0);
        c.undo();
        QCOMPARE(c.exercise(x->id())->authorId(), 1);
        auto u = std::make_shared<UserProfile>("STUDENT", "Повтор", UserRole::Student);
        QVERIFY_THROWS_EXCEPTION(TrainerException, c.addUser(u));
    }

    void failedWriteRollsBack()
    {
        QTemporaryDir tmp;
        QVERIFY(copyDir(dataDir(), tmp.path()));
        TrainerController c(tmp.path());
        c.loadAll();
        c.login(1);
        QVERIFY(QDir().mkdir(tmp.filePath("errors.txt")));
        auto ex = std::make_shared<TextExercise>();
        ex->setTitle("Отмена");
        ex->setText("Тест");
        QVERIFY_THROWS_EXCEPTION(TrainerException, c.addExercise(ex));
        QVERIFY(!c.exercise(ex->id()));
        QVERIFY(!c.undoManager().canUndo());
        QVERIFY(QDir().rmdir(tmp.filePath("errors.txt")));
        c.addExercise(ex);
        QVERIFY(c.exercise(ex->id()));
    }

    void invalidPathsAndFiles()
    {
        QTemporaryDir tmp;
        QVERIFY(copyDir(dataDir(), tmp.path()));
        QFile f(tmp.filePath("exercises.txt"));
        QVERIFY(f.open(QIODevice::Append));
        f.write("42;text;en;Invalid;1;0;../other.txt\n");
        f.close();
        TrainerController c(tmp.path());
        QVERIFY_THROWS_EXCEPTION(TrainerException, c.loadAll());
        QVERIFY_THROWS_EXCEPTION(TrainerException, FileStorage(tmp.filePath("absent")).loadDictionary(Language::Russian));
    }

    void firstAttemptCorrection()
    {
        SessionResult m;
        m.registerKey('a', 'a');
        m.recalculate(4000);
        QCOMPARE(m.cpm(), 0.0);
        QCOMPARE(m.accuracy(), 100.0);
        m.reset();
        m.registerKey('a', 'q');
        m.registerKey('a', 'a');
        m.recalculate(2000);
        QCOMPARE(m.cpm(), 30.0);
        QCOMPARE(m.accuracy(), 50.0);
        SessionResult saved(1, 6, Language::English);
        saved.setId(1);
        saved.setMetrics(m, 2000);
        SessionResult loaded;
        loaded.fromRecord(saved.toRecord());
        QCOMPARE(loaded.cpm(), m.cpm());
    }

    void filterOnBoundaries()
    {
        SessionResult m;
        for (int i = 0; i < 10; ++i)
            m.registerKey('q', i == 9 ? 'w' : 'q');
        SessionResult r(1, 6, Language::English);
        r.setMetrics(m, 6000);
        r.setStartedAt(QDateTime(QDate(2026, 12, 1), QTime(12, 30)));
        const QDate day(2026, 12, 1);
        auto f = makeFilter(1, Language::English, day, day, 16, 90);
        QVERIFY(f(r));
        f = makeFilter(1, Language::English, day, day, 16, 91);
        QVERIFY(!f(r));
        f = makeFilter(1, Language::French, day, day, 16, 90);
        QVERIFY(!f(r));
    }

};

QTEST_GUILESS_MAIN(TrainerTests)
#include "TrainerTests.moc"
