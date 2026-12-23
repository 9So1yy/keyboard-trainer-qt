#include "Exceptions.h"
#include "MainWindow.h"
#include "TrainerController.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QLockFile>
#include <QMessageBox>

namespace {

// Каталог data ищется рядом с исполняемым файлом и выше (для запуска из каталога сборки)
QString findDataDir()
{
    QDir dir(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 5; ++i) {
        if (QFileInfo::exists(dir.absoluteFilePath(QStringLiteral("data/layouts"))))
            return dir.absoluteFilePath(QStringLiteral("data"));
        if (!dir.cdUp())
            break;
    }
    return QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("data"));
}

} // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("KeyboardTrainer"));
    QApplication::setApplicationDisplayName(QStringLiteral("Чернила"));

    const QString dir = findDataDir();
    QApplication::setStyle("Fusion");
    QLockFile lock(dir + "/trainer.lock");
    lock.setStaleLockTime(0);
    if (!lock.tryLock()) {
        QMessageBox::warning(nullptr, "Тренажёр", lock.error() == QLockFile::LockFailedError
            ? "Тренажёр с этими данными уже запущен."
            : "Проверьте доступ к папке data. Распакуйте всю программу в доступную для записи папку.");
        return 1;
    }
    TrainerController controller(dir);
    try {
        controller.loadAll();
    } catch (const TrainerException& e) {
        QString location = e.path();
        if (e.line() > 0)
            location += QString(", строка %1").arg(e.line());
        QMessageBox::critical(nullptr, "Ошибка загрузки данных", location + "\n" + e.message());
        return 1;
    }

    MainWindow window(&controller);
    window.show();

    const QStringList warnings = controller.loadWarnings();
    if (!warnings.isEmpty())
        QMessageBox::warning(&window, QStringLiteral("Предупреждения при загрузке"), warnings.join(QStringLiteral("\n")));

    if (!window.ensureProfile())
        return 0;
    return app.exec();
}

