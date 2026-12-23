#include <QPushButton>
#include "TypingWidget.h"
#include "MainWindow.h"
#include "TextExercise.h"
#include "TrainerController.h"
#include "ExerciseEditorDialog.h"
#include "StatisticsDialog.h"
#include "VirtualKeyboardWidget.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QLineEdit>
#include <QListWidget>
#include <QLabel>
#include <QPushButton>
#include <QMessageBox>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QtTest>

class InterfaceTests : public QObject
{
    Q_OBJECT
    QTemporaryDir tmp;
    QString pictures;
    std::unique_ptr<TrainerController> c;
    std::unique_ptr<MainWindow> window;

    void capture(QWidget* widget, const QString& name)
    {
        if (pictures.isEmpty())
            return;
        QApplication::processEvents();
        QVERIFY(widget->grab().save(pictures + "/" + name + ".png"));
    }

    void selectLanguage(Language lang)
    {
        auto* box = window->findChild<QComboBox*>("languageCombo");
        QVERIFY(box && box->isEnabled());
        const int index = box->findData(int(lang));
        QVERIFY(index >= 0);
        box->setCurrentIndex(index);
        emit box->activated(index);
    }

    void selectExercise(int id)
    {
        auto* list = window->findChild<QListWidget*>("exerciseList");
        QVERIFY(list);
        for (int i = 0; i < list->count(); ++i) {
            if (list->item(i)->data(Qt::UserRole).toInt() == id) {
                list->setCurrentRow(i);
                return;
            }
        }
        QFAIL("Exercise not found");
    }

    void input(QChar symbol)
    {
        QKeyEvent key(QEvent::KeyPress, 0, Qt::NoModifier, QString(symbol));
        QApplication::sendEvent(window.get(), &key);
    }

    void clickKey(int scanCode)
    {
        auto* keyboard = window->findChild<VirtualKeyboardWidget*>("keyboardWidget");
        QVERIFY(keyboard);
        keyboard->show();
        QApplication::processEvents();
        const auto& layout = c->layout(Language::French);
        const auto* key = layout.findKey(scanCode);
        QVERIFY(key);
        const double unit = std::min((keyboard->width() - 8.) / 15, (keyboard->height() - 30.) / 5);
        const int x = (keyboard->width() - 15 * unit) / 2 + unit * (key->x + key->width / 2);
        const int y = 4 + unit * (key->row + 0.5);
        QTest::mouseClick(keyboard, Qt::LeftButton, {}, QPoint(x, y));
    }

private slots:
    void initTestCase()
    {
        QVERIFY(tmp.isValid());
        const QString source = QCoreApplication::applicationDirPath() + "/data";
        QDirIterator it(source, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const auto file = it.next();
            const QString relative = QDir(source).relativeFilePath(file);
            if (QStringList{"sessions.txt", "errors.txt", "settings.ini", "trainer.lock"}.contains(relative))
                continue;
            const QString path = tmp.filePath(relative);
            QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
            QVERIFY(QFile::copy(file, path));
        }
        pictures = qEnvironmentVariable("TRAINER_SCREENSHOTS");
        if (!pictures.isEmpty())
            QVERIFY(QDir().mkpath(pictures));
        QApplication::setStyle("Fusion");
        c = std::make_unique<TrainerController>(tmp.path());
        c->loadAll();
        window = std::make_unique<MainWindow>(c.get());
        QVERIFY(window->ensureProfile());
        window->resize(1130, 695);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    }

    void firstLaunch(){
        auto ink=window->findChild<TypingWidget*>();
        QVERIFY(ink->choosing);
        capture(window.get(),"welcome");
        QTest::mouseClick(ink->findChild<QPushButton*>("language0"), Qt::LeftButton);
        QVERIFY(c->session());
        QTest::qWait(1850);
        capture(window.get(),"typing");
        input(c->session()->expectedChar());
        QCOMPARE(c->session()->position(),1);
        window->findChild<QAction*>("actionStart")->trigger();
        QCOMPARE(c->session()->position(),0);
        QTest::mouseClick(ink->findChild<QPushButton*>("options"), Qt::LeftButton);
        QTest::qWait(320);
        capture(window.get(),"drawer");
        window->findChild<QAction*>("actionFinish")->trigger();
    }
    void searchAndResize()
    {
        auto* edit = window->findChild<QLineEdit*>("exerciseSearch");
        auto* list = window->findChild<QListWidget*>("exerciseList");
        QVERIFY(edit && list);
        edit->setText("первая");
        QCOMPARE(list->count(), 1);
        edit->setText("нет такого названия");
        QCOMPARE(list->count(), 0);
        QVERIFY(!window->findChild<QAction*>("actionStart")->isEnabled());
        edit->clear();
        QCOMPARE(list->count(), 10);
        selectExercise(27);
        window->resize(990, 600);
        capture(window.get(), "small");
        window->resize(1130, 695);
        capture(window.get(), "start");
    }

    void trainingAndHistory()
    {
        int step = 0;
        for (const auto lang : {Language::Russian, Language::English, Language::French}) {
            selectLanguage(lang);
            selectExercise(27 + step);
            window->findChild<QAction*>("actionStart")->trigger();
            auto* session = c->session();
            QVERIFY(session);
            QCOMPARE(session->state(), SessionState::Running);
            QTest::keyClick(window.get(), Qt::Key_Escape);
            QCOMPARE(session->state(), SessionState::Paused);
            input('x');
            QCOMPARE(session->position(), 0);
            QTest::keyClick(window.get(), Qt::Key_Escape);
            const auto text = session->text();
            for (int i = 0; i < text.size(); ++i) {
                if (qEnvironmentVariableIsSet("SLOW_INPUT") && i > 0)
                    QTest::qWait(455 - 65 * step);
                if (i == 3) {
                    input(step == 0 ? QChar(0x0439) : QChar('x'));
                    QCOMPARE(session->position(), 3);
                    capture(window.get(), "error" + QString::number(step));
                }
                if (i == 7)
                    capture(window.get(), "training" + QString::number(step));
                if (step == 2 && i == 0) {
                    clickKey(42);
                    clickKey(38);
                } else if (step == 2 && text.at(i) == QChar(0xEA)) {
                    capture(window.get(), "accent");
                    clickKey(26);
                    QCOMPARE(session->position(), i);
                    clickKey(18);
                } else {
                    input(text.at(i));
                }
                QCOMPARE(session->position(), i + 1);
            }
            QTRY_VERIFY(window->findChild<QPushButton*>("repeatLesson")->isVisible());
            QTest::qWait(1350);
            capture(window.get(),"result"+QString::number(step));
            QVERIFY(!c->session());
            QVERIFY(c->hasPassed(27 + step));
            ++step;
        }
        StatisticsDialog stats(c.get(), window.get());
        stats.resize(1080, 572);
        stats.show();
        QTest::qWait(40);
        auto* table = stats.findChild<QTableWidget*>("table");
        QVERIFY(table);
        QCOMPARE(table->rowCount(), 3);
        capture(&stats, "history");
        auto* plot = stats.findChild<QLabel*>("labelChart");
        auto* closeButton = stats.findChild<QPushButton*>("buttonClose");
        QVERIFY(plot && closeButton && plot->height() >= 150);
        QVERIFY(plot->geometry().bottom() < closeButton->geometry().top());
        stats.close();
    }

    void frenchKeyboard()
    {
        selectLanguage(Language::French);
        auto text = std::make_shared<TextExercise>();
        text->setTitle("Tréma");
        text->setLanguage(Language::French);
        text->setText("ëa");
        c->addExercise(text);
        selectExercise(text->id());
        window->findChild<QAction*>("actionStart")->trigger();
        clickKey(42);
        clickKey(26);
        clickKey(18);
        QCOMPARE(c->session()->position(), 1);
        QCOMPARE(c->session()->metrics().totalKeys(), 1);
        window->findChild<QAction*>("actionFinish")->trigger();
        QVERIFY(!c->hasPassed(text->id()));
        ExerciseEditorDialog editor(std::shared_ptr<Exercise>(c->exercise(29)->clone()), window.get());
        editor.show();
        QTest::qWait(40);
        capture(&editor, "editor");
        editor.close();
    }

    void relaunch(){
        window.reset();
        window=std::make_unique<MainWindow>(c.get());
        QVERIFY(window->ensureProfile());
        auto ink=window->findChild<TypingWidget*>();
        QVERIFY(ink->choosing);
        QVERIFY(!c->session());
        window->show();
        capture(window.get(),"again");
        QTest::mouseClick(ink->findChild<QPushButton*>("language1"), Qt::LeftButton);
        QVERIFY(c->session());
        QCOMPARE(c->session()->exercise()->language(),Language::English);
        input(c->session()->expectedChar());
        QCOMPARE(c->session()->position(),1);
        window->findChild<QAction*>("actionStart")->trigger();
        QCOMPARE(c->session()->position(),0);
        window->findChild<QAction*>("actionFinish")->trigger();
    }
    void cleanupTestCase()
    {
        window.reset();
        c.reset();
    }
};

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    InterfaceTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "InterfaceTests.moc"




