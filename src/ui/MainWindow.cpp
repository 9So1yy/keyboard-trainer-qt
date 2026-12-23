#include <QScrollArea>

#include <QToolButton>
#include <QCheckBox>
#include <QApplication>
#include "MainWindow.h"
#include "ui_MainWindow.h"

#include "Exceptions.h"
#include "ExerciseEditorDialog.h"
#include "ExerciseSession.h"
#include "LessonExercise.h"
#include "StatisticsDialog.h"
#include "TrainerController.h"
#include "TypingWidget.h"
#include "VirtualKeyboardWidget.h"

#include <QActionGroup>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>
#include <QScreen>
#include <QGuiApplication>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {

// Диалог ввода данных профиля; возвращает true, если данные приняты и корректны
bool editProfileDialog(QWidget* parent, UserProfile& user, bool isNew, bool canChooseRole)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(isNew ? QStringLiteral("Новый профиль") : QStringLiteral("Изменение профиля"));
    auto* form = new QFormLayout;
    auto* login = new QLineEdit(user.login());
    login->setPlaceholderText(QStringLiteral("латинские буквы и цифры, 3–20 символов"));
    auto* name = new QLineEdit(user.displayName());
    auto* role = new QComboBox;
    role->addItem(Enums::roleName(UserRole::Student), static_cast<int>(UserRole::Student));
    role->addItem(Enums::roleName(UserRole::Teacher), static_cast<int>(UserRole::Teacher));
    role->setCurrentIndex(role->findData(static_cast<int>(user.role())));
    role->setEnabled(canChooseRole);
    auto* lang = new QComboBox;
    for (Language l : Enums::allLanguages())
        lang->addItem(Enums::languageName(l), static_cast<int>(l));
    lang->setCurrentIndex(lang->findData(static_cast<int>(user.language())));
    auto* goal = new QSpinBox;
    goal->setRange(1, 200);
    goal->setValue(user.goalWpm());
    goal->setSuffix(QStringLiteral(" WPM"));
    form->addRow(QStringLiteral("Логин:"), login);
    form->addRow(QStringLiteral("Имя:"), name);
    form->addRow(QStringLiteral("Роль:"), role);
    form->addRow(QStringLiteral("Язык по умолчанию:"), lang);
    form->addRow(QStringLiteral("Целевая скорость:"), goal);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText("Сохранить");
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    auto* layout = new QVBoxLayout(&dlg);
    layout->addLayout(form);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, [&] {
        UserProfile probe = user;
        probe.setLogin(login->text().trimmed());
        probe.setDisplayName(name->text().trimmed());
        probe.setRole(static_cast<UserRole>(role->currentData().toInt()));
        probe.setLanguage(static_cast<Language>(lang->currentData().toInt()));
        probe.setGoalWpm(goal->value());
        try {
            probe.validate();
        } catch (const TrainerException& e) {
            QMessageBox::warning(&dlg, QStringLiteral("Проверка данных"), e.message());
            return;
        }
        user = probe;
        dlg.accept();
    });
    return dlg.exec() == QDialog::Accepted;
}

int normalizedScanCode(const QKeyEvent* e)
{
    int sc = static_cast<int>(e->nativeScanCode());
#if defined(Q_OS_LINUX)
    // В X11 код клавиши больше скан-кода на 8; правые Alt и Ctrl имеют отдельные коды
    sc -= 8;
    if (sc == 100) sc = KeyboardLayout::SC_ALTGR;
    else if (sc == 97) sc = 285;
#endif
    return sc;
}

QString formatTime(qint64 ms)
{
    const qint64 sec = ms / 1000;
    return QStringLiteral("%1:%2").arg(sec / 60).arg(sec % 60, 2, 10, QLatin1Char('0'));
}

} // namespace

MainWindow::MainWindow(TrainerController* controller, QWidget* parent)
    : QMainWindow(parent),
      ui(new Ui::MainWindow),
      m_controller(controller),
      m_settings(controller->dataDir() + QStringLiteral("/settings.ini"), QSettings::IniFormat)
{
    ui->setupUi(this);
    const QSize screen = QGuiApplication::primaryScreen()->availableGeometry().size();
    resize(qMin(1180, screen.width() - 30), qMin(750, screen.height() - 45));
    ui->centralLayout->setContentsMargins(18, 14, 18, 14);
    ui->centralLayout->setSpacing(22);
    ui->leftLayout->setSpacing(9);
    ui->rightLayout->setSpacing(10);
    ui->centralLayout->setStretch(0, 3);
    ui->centralLayout->setStretch(1, 8);
    ui->labelTitle->setStyleSheet({});
    ui->labelTitle->setTextFormat(Qt::PlainText);
    ui->labelTitle->setWordWrap(true);
    ui->labelHint->setStyleSheet({});
    ui->labelHint->setWordWrap(true);
    ui->labelHint->setMinimumHeight(35);
    ui->progressBar->setTextVisible(false);
    ui->metricsLayout->removeWidget(ui->progressBar);
    ui->rightLayout->insertWidget(2, ui->progressBar);
    ui->mainToolBar->setMovable(false);
    ui->mainToolBar->widgetForAction(ui->actionStart)->setObjectName("beginTraining");
    ui->actionSwitchProfile->setIconText("Профили");
    ui->actionStatistics->setIconText("История");
    ui->actionExportCsv->setIconText("Экспорт CSV");
    ui->actionProblemChars->setIconText("Ошибки");
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText("Поиск по названию и типу");
    m_search->setClearButtonEnabled(true);
    m_search->setObjectName("exerciseSearch");
    ui->leftLayout->insertWidget(1, m_search);
    connect(m_search, &QLineEdit::textChanged, this, &MainWindow::refreshExercises);
    m_keyboard = ui->keyboardWidget;
    m_typing = ui->typingWidget;
    m_statusLabel = new QLabel(this);
    m_statusLabel->setTextFormat(Qt::PlainText);
    connect(m_keyboard, &VirtualKeyboardWidget::keyClicked, this, &MainWindow::enterSymbol);
    

    ui->mainToolBar->addWidget(new QLabel(QStringLiteral(" Язык: "), this));
    m_languageCombo = new QComboBox(this);
    m_languageCombo->setObjectName("languageCombo");
    m_languageCombo->setFocusPolicy(Qt::NoFocus);
    for (Language lang : Enums::allLanguages())
        m_languageCombo->addItem(Enums::languageName(lang), static_cast<int>(lang));
    
    ui->mainToolBar->addAction(ui->actionAddExercise);
    ui->actionAddExercise->setIconText("+ Задание");

    m_languageGroup = new QActionGroup(this);
    m_languageGroup->addAction(ui->actionLangEn)->setData(static_cast<int>(Language::English));
    m_languageGroup->addAction(ui->actionLangRu)->setData(static_cast<int>(Language::Russian));
    m_languageGroup->addAction(ui->actionLangFr)->setData(static_cast<int>(Language::French));

    setupActions();
    installPanel();

    // Настройки: язык, цветовые зоны, размер шрифта области набора
    m_keyboard->setShowFingerZones(m_settings.value(QStringLiteral("showFingerZones"), true).toBool());
    ui->actionFingerZones->setChecked(m_keyboard->showFingerZones());
    m_typing->setFontPointSize(m_settings.value(QStringLiteral("fontSize"), 18).toInt());
    Language lang = Language::Russian;
    try {
        lang = Enums::languageFromCode(m_settings.value(QStringLiteral("language"), QStringLiteral("ru")).toString());
    } catch (const TrainerException&) {
    }
    onLanguageChanged(lang);
    updateUndoActions();
    updateStatus(0, 100);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::setupActions()
{
    connect(ui->actionSwitchProfile, &QAction::triggered, this, &MainWindow::onSwitchProfile);
    connect(ui->actionExportCsv, &QAction::triggered, this, &MainWindow::onExportCsv);
    connect(ui->actionExit, &QAction::triggered, this, &QWidget::close);
    connect(ui->actionUndo, &QAction::triggered, this, &MainWindow::onUndo);
    connect(ui->actionRedo, &QAction::triggered, this, &MainWindow::onRedo);
    connect(ui->actionStart, &QAction::triggered, this, &MainWindow::onStartExercise);
    connect(ui->actionPause, &QAction::triggered, this, &MainWindow::onPauseResume);
    connect(ui->actionFinish, &QAction::triggered, this, &MainWindow::onSessionFinished);
    connect(ui->actionAddExercise, &QAction::triggered, this, &MainWindow::onAddExercise);
    connect(ui->actionEditExercise, &QAction::triggered, this, &MainWindow::onEditExercise);
    connect(ui->actionRemoveExercise, &QAction::triggered, this, &MainWindow::onRemoveExercise);
    connect(ui->actionStatistics, &QAction::triggered, this, &MainWindow::onOpenStatistics);
    connect(ui->actionProblemChars, &QAction::triggered, this, &MainWindow::onShowProblemChars);
    connect(ui->actionFingerZones, &QAction::toggled, this, [this](bool on) {
        m_keyboard->setShowFingerZones(on);
        m_settings.setValue(QStringLiteral("showFingerZones"), on);
    });
    connect(ui->actionFontBigger, &QAction::triggered, this, [this] {
        m_typing->setFontPointSize(m_typing->fontPointSize() + 2);
        m_settings.setValue(QStringLiteral("fontSize"), m_typing->fontPointSize());
    });
    connect(ui->actionFontSmaller, &QAction::triggered, this, [this] {
        m_typing->setFontPointSize(m_typing->fontPointSize() - 2);
        m_settings.setValue(QStringLiteral("fontSize"), m_typing->fontPointSize());
    });
    connect(m_languageGroup, &QActionGroup::triggered, this, [this](QAction* a) {
        onLanguageChanged(static_cast<Language>(a->data().toInt()));
    });
    connect(m_languageCombo, qOverload<int>(&QComboBox::activated), this, [this](int index) {
        onLanguageChanged(static_cast<Language>(m_languageCombo->itemData(index).toInt()));
    });
    connect(ui->actionMethod, &QAction::triggered, this, [this] {
        QMessageBox::information(this, QStringLiteral("Методика и формулы"), QStringLiteral(
            "<h3>Слепая десятипальцевая печать</h3>"
            "<p>Пальцы располагаются на клавишах основного ряда (на экранной клавиатуре они выделены "
            "утолщённой рамкой), ориентиры — клавиши с выступами под указательными пальцами. "
            "Цвет клавиши показывает палец, которым она нажимается. После каждого нажатия палец "
            "возвращается в исходную позицию. Не смотрите на клавиатуру: ожидаемая клавиша подсвечена на экране.</p>"
            "<p>При ошибке курсор не сдвигается — введите правильный символ. Символы ê, â, ë и т. п. "
            "во французской раскладке вводятся мёртвой клавишей (рамка из штрихов), а затем буквой.</p>"
            "<h3>Показатели</h3>"
            "<p>Скорость, знаков в минуту: <b>CPM = (N<sub>c</sub> − b) · 60 / t</b>, где N<sub>c</sub> — число "
            "правильно набранных символов, t — время набора без пауз, с. Поправка b равна 1, если первая попытка верна, и 0 в остальных случаях.</p>"
            "<p>Скорость, слов в минуту: <b>WPM = CPM / 5</b> (стандартное слово — 5 символов).</p>"
            "<p>Точность: <b>A = N<sub>c</sub> / N · 100 %</b>, N — число проверенных символов.</p>"
            "<p>Доля ошибок символа: <b>E<sub>s</sub> = e<sub>s</sub> / n<sub>s</sub> · 100 %</b>. "
            "Символы с наибольшей долей ошибок используются в адаптивных упражнениях.</p>"
            "<h3>Режимы</h3><p><b>Урок</b> — предложения с выбранными буквами; <b>текст</b> — связный текст; "
            "<b>спринт</b> — набор на время; <b>адаптивное</b> — ваши проблемные символы.</p>"));
    });
    connect(ui->actionAbout, &QAction::triggered, this, [this] {
        QMessageBox::about(this, QStringLiteral("О программе"), QStringLiteral(
            "<h3>Клавиатурный тренажёр</h3>"
            "<p>Обучение слепой печати на английском (QWERTY), русском (ЙЦУКЕН) и французском (AZERTY) языках.</p>"
            "<p>Курсовой проект. C++17, Qt %1.</p>").arg(QString::fromLatin1(qVersion())));
    });

    connect(ui->exerciseList, &QListWidget::currentRowChanged, this, [this] { updateExerciseInfo(); });
    connect(ui->exerciseList, &QListWidget::itemDoubleClicked, this, [this] { onStartExercise(); });
    connect(m_controller, &TrainerController::dataChanged, this, [this] {
        refreshExercises();
        updateStatus(0, 100);
    });
    connect(&m_controller->undoManager(), &UndoManager::stateChanged, this, &MainWindow::updateUndoActions);
}

bool MainWindow::ensureProfile()
{
    const int lastId = m_settings.value(QStringLiteral("lastUserId"), 1).toInt();
    if (lastId > 0 && m_controller->user(lastId)) {
        m_controller->login(lastId);
        onLanguageChanged(m_language);
    } else {
        onSwitchProfile();
    }
    if(m_controller->currentUser()){
        m_typing->welcome();
    }
    return m_controller->currentUser() != nullptr;
}

void MainWindow::showError(const QString& title, const QString& message)
{
    QMessageBox::warning(this, title, message);
}

// ---------------- упражнения

int MainWindow::selectedExerciseId() const
{
    const QListWidgetItem* item = ui->exerciseList->currentItem();
    return item ? item->data(Qt::UserRole).toInt() : 0;
}

void MainWindow::refreshExercises()
{
    const int selected = selectedExerciseId();
    ui->exerciseList->clear();
    int restoreRow = 0;
    for (const auto& ex : m_controller->exercises(m_language)) {
        const QString query = m_search->text().trimmed();
        if (!query.isEmpty() && !(ex->title() + " " + ex->typeName()).contains(query, Qt::CaseInsensitive))
            continue;
        const bool passed = m_controller->hasPassed(ex->id());
        const QString prefix = passed ? "✓  " : QString("Ур. %1   ").arg(ex->level());
        auto* item = new QListWidgetItem(prefix + ex->title());
        item->setData(Qt::UserRole, ex->id());
        item->setToolTip(ex->typeName() + " · " + ex->title() + "\n" + ex->details());
        if (passed)
            item->setForeground(QColor(0x2E, 0x8B, 0x3E));
        ui->exerciseList->addItem(item);
        if (ex->id() == selected)
            restoreRow = ui->exerciseList->count() - 1;
    }
    if (ui->exerciseList->count() > 0)
        ui->exerciseList->setCurrentRow(restoreRow);
    ui->labelExercises->setText(QString("Упражнения · %1").arg(ui->exerciseList->count()));
    updateExerciseInfo();
}

void MainWindow::selectExercise(int id)
{
    auto ex = m_controller->exercise(id);
    if (!ex)
        return;
    if (ex->language() != m_language)
        onLanguageChanged(ex->language());
    m_search->clear();
    for (int i = 0; i < ui->exerciseList->count(); ++i)
        if (ui->exerciseList->item(i)->data(Qt::UserRole).toInt() == id)
            ui->exerciseList->setCurrentRow(i);
}

void MainWindow::updateExerciseInfo()
{
    const auto ex = m_controller->exercise(selectedExerciseId());
    if (!m_session) {
        m_typing->setText({});
        ui->labelTitle->setText(ex ? ex->title() : "Упражнение не выбрано");
        m_typing->setPlaceholder(ex ? "Нажмите «Начать» или F5" : "Измените запрос или добавьте задание");
        ui->labelHint->setText(ex ? "Печатайте на клавиатуре или нажимайте клавиши на экране. "
                                   "Время начнёт отсчитываться с первого символа." : "");
    }
    if (!ex) {
        ui->labelExerciseInfo->setText(QStringLiteral("Подходящих упражнений нет."));
    } else {
        QString author = QStringLiteral("встроенное");
        if (ex->authorId() != 0) {
            const auto u = m_controller->user(ex->authorId());
            author = u ? u->displayName() : QStringLiteral("—");
        }
        ui->labelExerciseInfo->setText(QStringLiteral("<b>%1</b><br>Тип: %2 · уровень %3<br>Автор: %4<br>%5")
                                           .arg(ex->title().toHtmlEscaped(), ex->typeName())
                                           .arg(ex->level())
                                           .arg(author.toHtmlEscaped(),
                                                ex->details().toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"))));
    }
    updateActions();
}

void MainWindow::updateActions()
{
    const bool active = m_session != nullptr;
    const auto ex = m_controller->exercise(selectedExerciseId());
    const bool canModify = ex && m_controller->canModify(*ex);
    ui->actionStart->setEnabled(ex != nullptr);
    ui->actionStart->setText(active ? QStringLiteral("Заново") : QStringLiteral("Начать"));
    ui->actionPause->setEnabled(active);
    ui->actionPause->setText(active && m_session->state() == SessionState::Paused ? QStringLiteral("Продолжить")
                                                                                   : QStringLiteral("Пауза"));
    ui->actionFinish->setEnabled(active);
    ui->actionEditExercise->setEnabled(canModify && !active);
    ui->actionRemoveExercise->setEnabled(canModify && !active);
    ui->actionAddExercise->setEnabled(!active && m_controller->currentUser());
    ui->exerciseList->setEnabled(!active);
    m_search->setEnabled(!active);
    m_languageCombo->setEnabled(!active);
    ui->menuLanguage->setEnabled(!active);
    updateUndoActions();
}

void MainWindow::onAddExercise()
{
    auto ex = std::make_shared<LessonExercise>();
    ex->setLanguage(m_language);
    ExerciseEditorDialog dlg(ex, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    try {
        m_controller->addExercise(dlg.result());
        selectExercise(dlg.result()->id());
    } catch (const TrainerException& e) {
        showError(QStringLiteral("Добавление упражнения"), e.message());
    }
}

void MainWindow::onEditExercise()
{
    const auto ex = m_controller->exercise(selectedExerciseId());
    if (!ex)
        return;
    if (!m_controller->canModify(*ex)) {
        showError(QStringLiteral("Изменение упражнения"),
                  QStringLiteral("Изменять это упражнение может только его автор или преподаватель."));
        return;
    }
    // Диалог работает с копией, чтобы снимок «до» для отмены остался неизменным
    ExerciseEditorDialog dlg(std::shared_ptr<Exercise>(ex->clone()), this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    try {
        m_controller->editExercise(dlg.result());
        selectExercise(dlg.result()->id());
    } catch (const TrainerException& e) {
        showError(QStringLiteral("Изменение упражнения"), e.message());
    }
}

void MainWindow::onRemoveExercise()
{
    const auto ex = m_controller->exercise(selectedExerciseId());
    if (!ex)
        return;
    if (QMessageBox::question(this, QStringLiteral("Удаление упражнения"),
                              QStringLiteral("Удалить упражнение «%1»?\nРезультаты тренировок сохранятся. "
                                             "Операцию можно отменить (Ctrl+Z).").arg(ex->title()))
        != QMessageBox::Yes)
        return;
    try {
        m_controller->removeExercise(ex->id());
    } catch (const TrainerException& e) {
        showError(QStringLiteral("Удаление упражнения"), e.message());
    }
}

// ---------------- тренировка

void MainWindow::onStartExercise()
{
    const int id = selectedExerciseId();
    if (id == 0) {
        showError(QStringLiteral("Тренировка"), QStringLiteral("Выберите упражнение в списке."));
        return;
    }
    stopSession();
    try {
        if(m_typing->choosing)return;
        m_session = m_controller->startSession(id);
    } catch (const TrainerException& e) {
        showError(QStringLiteral("Не удалось начать тренировку"), e.message());
        return;
    }
    connect(m_session, &ExerciseSession::charChecked, m_typing, &TypingWidget::onCharChecked);
    connect(m_session, &ExerciseSession::expectedChanged, m_keyboard, &VirtualKeyboardWidget::highlightNext);
    connect(m_session, &ExerciseSession::statsUpdated, this, &MainWindow::updateStatus);
    connect(m_session, &ExerciseSession::finished, this, [this, current = m_session] {
        if (m_session == current)
            onSessionFinished();
    }, Qt::QueuedConnection);

    const auto ex = m_session->exercise();
    ui->labelTitle->setText(QStringLiteral("%1: %2").arg(ex->typeName(), ex->title()));
    panel->hide();
    m_settings.setValue("ink/id/"+Enums::languageToCode(m_language),id);
    m_typing->setText(m_session->text());
    m_session->start();
    ui->labelHint->setText(QString("Раскладка %1. Выделенная клавиша подсказывает следующий знак. "
                                   "Esc — пауза, F8 — завершить.")
                                   .arg(m_controller->layout(m_language).name()));
    m_typing->setFocus();
    updateActions();
}

void MainWindow::onPauseResume()
{
    if (!m_session)
        return;
    if (m_session->state() == SessionState::Running) {
        m_session->pause();m_typing->setPaused(true);
        ui->labelHint->setText(QStringLiteral("Пауза. Нажмите Esc или «Продолжить», чтобы вернуться к тренировке."));
    } else if (m_session->state() == SessionState::Paused) {
        m_session->resume();m_typing->setPaused(false);panel->hide();
        ui->labelHint->setText("Продолжайте набор. Esc — пауза, F8 — завершить.");
        m_typing->setFocus();
    }
    updateActions();
}

void MainWindow::onSessionFinished()
{
    if (!m_session)
        return;
    const QString problems = m_session->metrics().problemChars(3);
    double high=0;
    for(const auto& past:m_controller->searchSessions(makeFilter(m_controller->currentUser()->id(),m_language)))
        if(past->completed()&&past->exerciseId()==m_session->exercise()->id())high=qMax(high,past->wpm());
    SessionResult r;
    try {
        r = m_controller->finishSession();
    } catch (const TrainerException& e) {
        m_session = nullptr;
        stopSession();
        showError(QStringLiteral("Сохранение результата"), e.message());
        return;
    }
    m_session = nullptr;
    stopSession();
    ui->labelTitle->setText("Тренировка завершена");
    ui->labelHint->setText("Для повтора нажмите F5. Для просмотра результатов откройте «История».");

    if (r.totalKeys() == 0) {
        updateExerciseInfo();
        statusBar()->showMessage(QStringLiteral("Тренировка прервана: нажатий не было, результат не сохранён."), 6000);
        return;
    }
    const auto user = m_controller->currentUser();
    const bool passed = r.passed();
    updateStatus(r.cpm(), r.accuracy());
    ui->labelTime->setText("Время: " + formatTime(r.durationMs()));
    ui->progressBar->setValue(r.completed() ? 100 : 0);
    QString text = QStringLiteral("<h3>%1</h3>"
                                  "<table cellpadding='3'>"
                                  "<tr><td>Скорость:</td><td><b>%2 CPM</b> (%3 WPM)</td></tr>"
                                  "<tr><td>Точность:</td><td><b>%4 %</b></td></tr>"
                                  "<tr><td>Время:</td><td>%5</td></tr>"
                                  "<tr><td>Нажатий / ошибок:</td><td>%6 / %7</td></tr>"
                                  "</table>")
                       .arg(!r.completed() ? "Завершено досрочно" : passed ? "Упражнение зачтено" : "Упражнение не зачтено")
                       .arg(r.cpm(), 0, 'f', 0)
                       .arg(r.wpm(), 0, 'f', 1)
                       .arg(r.accuracy(), 0, 'f', 1)
                       .arg(formatTime(r.durationMs()))
                       .arg(r.totalKeys())
                       .arg(r.errorKeys());
    if (user && r.completed())
        text += QStringLiteral("<p>Цель профиля: %1 WPM — %2.</p>")
                    .arg(user->goalWpm())
                    .arg(r.wpm() >= user->goalWpm() ? QStringLiteral("достигнута") : QStringLiteral("пока не достигнута"));
    if (!problems.isEmpty())
        text += QStringLiteral("<p>Больше всего ошибок в символах: <b>%1</b>. "
                               "Отработайте их в адаптивном упражнении.</p>")
                    .arg(problems.toHtmlEscaped());
    reportText=text;
    panel->hide();
    m_typing->stats(r.cpm(), r.accuracy(), r.durationMs());
    m_typing->finish(r.errorKeys(),r.completed()?qMax(high,r.wpm()):high,r.completed()&&r.wpm()>high,
        !r.completed()?"Завершено досрочно":passed?"Упражнение зачтено":"Упражнение не зачтено");
}

void MainWindow::stopSession()
{
    if (m_session) {
        m_controller->abortSession();
        m_session = nullptr;
    }
    m_keyboard->highlightNext(QChar());
    ui->labelHint->clear();
    updateActions();
}

void MainWindow::onLanguageChanged(Language lang)
{
    if (m_session) {
        stopSession();
        m_typing->setText(QString());
        ui->labelTitle->setText(QStringLiteral("Тренировка прервана"));
    }
    m_language = lang;
    m_search->clear();
    m_settings.setValue(QStringLiteral("language"), Enums::languageToCode(lang));
    try {
        m_keyboard->setKeyboardLayout(&m_controller->layout(lang));
    } catch (const TrainerException& e) {
        m_keyboard->setKeyboardLayout(nullptr);
        statusBar()->showMessage(e.message(), 8000);
    }
    m_languageCombo->setCurrentIndex(m_languageCombo->findData(static_cast<int>(lang)));
    for (QAction* a : m_languageGroup->actions())
        a->setChecked(a->data().toInt() == static_cast<int>(lang));
    refreshExercises();
    updateStatus(0, 100);
}

void MainWindow::keyPressEvent(QKeyEvent* event)
{
    if (!m_session) {
        QMainWindow::keyPressEvent(event);
        return;
    }
    if (event->key() == Qt::Key_Escape && panel->isVisible()){togglePanel();return;}
    if (event->key() == Qt::Key_Escape) {
        onPauseResume();
        return;
    }
    if (m_session->state() != SessionState::Running) {
        QMainWindow::keyPressEvent(event);
        return;
    }

    if (!event->isAutoRepeat())
        enterSymbol(event->text(), event->key(), normalizedScanCode(event));
}

void MainWindow::enterSymbol(const QString& input, int key, int scanCode)
{
    if (!m_session || m_session->state() != SessionState::Running)
        return;
    const QString text = input.normalized(QString::NormalizationForm_C);
    const KeyboardLayout& layout = m_controller->layout(m_language);
    // Буква не из выбранной раскладки — в системе включена другая раскладка
    if (!text.isEmpty() && text.at(0).isLetter() && !layout.contains(text.at(0))) {
        statusBar()->showMessage(QStringLiteral("Введён символ «%1», которого нет в раскладке %2. "
                                                "Переключите раскладку клавиатуры в системе.")
                                     .arg(text.at(0)).arg(layout.name()),
                                 6000);
        return;
    }

    const QChar expected = m_session->expectedChar();
    const KeyCheck check = m_session->processKey(text, key, scanCode);
    switch (check) {
    case KeyCheck::Correct:
        statusBar()->clearMessage();
        m_keyboard->flashKey(scanCode, true);
        break;
    case KeyCheck::Wrong:
        m_keyboard->flashKey(scanCode, false);
        statusBar()->showMessage(QStringLiteral("Ожидался символ «%1»")
                                     .arg(expected == QLatin1Char(' ') ? QStringLiteral("пробел") : QString(expected)),
                                 2000);
        break;
    case KeyCheck::Pending:
        statusBar()->showMessage("Знак ударения выбран. Теперь введите букву.", 3000);
        m_keyboard->flashKey(scanCode, true);
        break;
    case KeyCheck::Ignored:
        break;
    }
}

void MainWindow::updateStatus(double cpm, double accuracy)
{
    m_typing->stats(cpm,accuracy,m_session?m_session->elapsedMs():0);
    ui->labelCpm->setText(QStringLiteral("CPM: <b>%1</b>").arg(cpm, 0, 'f', 0));
    ui->labelWpm->setText(QStringLiteral("WPM: <b>%1</b>").arg(cpm / 5.0, 0, 'f', 1));
    ui->labelAccuracy->setText(QStringLiteral("Точность: <b>%1 %</b>").arg(accuracy, 0, 'f', 1));
    if (m_session) {
        const int limit = m_session->exercise()->timeLimitSec();
        if (limit > 0) {
            ui->labelTime->setText(QStringLiteral("Осталось: <b>%1</b>").arg(formatTime(m_session->remainingSec() * 1000LL)));
            ui->progressBar->setValue(static_cast<int>(m_session->elapsedMs() * 100 / (limit * 1000LL)));
        } else {
            ui->labelTime->setText(QStringLiteral("Время: <b>%1</b>").arg(formatTime(m_session->elapsedMs())));
            ui->progressBar->setValue(m_session->position() * 100 / qMax(1, static_cast<int>(m_session->text().size())));
        }
    } else {
        ui->labelTime->setText(QStringLiteral("Время: 0:00"));
        ui->progressBar->setValue(0);
    }

    const auto user = m_controller->currentUser();
    QString status = user ? QStringLiteral("Профиль: %1 (%2)").arg(user->displayName(), Enums::roleName(user->role()))
                          : QStringLiteral("Профиль не выбран");
    status += QStringLiteral("  ·  %1").arg(Enums::languageName(m_language));
    m_statusLabel->setText(status);
    setWindowTitle(user ? QStringLiteral("Чернила   /   %1").arg(user->displayName())
                        : QStringLiteral("Клавиатурный тренажёр"));
}

// ---------------- правка

void MainWindow::onUndo()
{
    try {
        m_controller->undo();
    } catch (const TrainerException& e) {
        showError(QStringLiteral("Отмена"), e.message());
    }
}

void MainWindow::onRedo()
{
    try {
        m_controller->redo();
    } catch (const TrainerException& e) {
        showError(QStringLiteral("Повтор"), e.message());
    }
}

void MainWindow::updateUndoActions()
{
    UndoManager& um = m_controller->undoManager();
    ui->actionUndo->setEnabled(!m_session && um.canUndo());
    ui->actionRedo->setEnabled(!m_session && um.canRedo());
    ui->actionUndo->setText(um.canUndo() ? QStringLiteral("Отменить: %1").arg(um.undoText()) : QStringLiteral("Отменить"));
    ui->actionRedo->setText(um.canRedo() ? QStringLiteral("Повторить: %1").arg(um.redoText()) : QStringLiteral("Повторить"));
    ui->actionUndo->setIconText(QStringLiteral("Отменить"));
    ui->actionRedo->setIconText(QStringLiteral("Повторить"));
}

// ---------------- статистика

void MainWindow::onOpenStatistics()
{
    if (m_session && m_session->state() == SessionState::Running)
        onPauseResume();
    StatisticsDialog dlg(m_controller, this);
    dlg.exec();
}

void MainWindow::onShowProblemChars()
{
    const auto stats = m_controller->charStatistics(m_language);
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Проблемные символы — %1").arg(Enums::languageName(m_language)));
    dlg.resize(680, 500);
    auto* layout = new QVBoxLayout(&dlg);
    const QString top = m_controller->problemChars(m_language, 5);
    layout->addWidget(new QLabel(top.isEmpty()
                                     ? QStringLiteral("Недостаточно данных: выполните несколько тренировок.")
                                     : QStringLiteral("Символы с наибольшей долей ошибок: <b>%1</b>").arg(top.toHtmlEscaped())));
    auto* table = new QTableWidget(static_cast<int>(stats.size()), 5);
    table->setHorizontalHeaderLabels({QStringLiteral("Символ"), QStringLiteral("Попыток"), QStringLiteral("Ошибок"),
                                      QStringLiteral("Доля ошибок, %"), QStringLiteral("Палец")});
    table->verticalHeader()->setVisible(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->horizontalHeader()->setStretchLastSection(true);
    const KeyboardLayout& kl = m_controller->layout(m_language);
    int row = 0;
    for (const auto& [ch, attempts, errors] : stats) {
        QString finger = QStringLiteral("—");
        if (kl.contains(ch))
            finger = Enums::fingerName(kl.fingerFor(ch));
        const QStringList cells{ch == QLatin1Char(' ') ? QStringLiteral("пробел") : QString(ch),
                                QString::number(attempts), QString::number(errors),
                                QString::number(attempts ? errors * 100.0 / attempts : 0.0, 'f', 1), finger};
        for (int c = 0; c < cells.size(); ++c)
            table->setItem(row, c, new QTableWidgetItem(cells[c]));
        ++row;
    }
    layout->addWidget(table);
    table->resizeColumnsToContents();
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    buttons->button(QDialogButtonBox::Close)->setText("Закрыть");
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(buttons);
    dlg.exec();
}

void MainWindow::onExportCsv()
{
    const auto user = m_controller->currentUser();
    if (!user)
        return;
    const QString name = QStringLiteral("report_%1_%2.csv")
                             .arg(user->login(), QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")));
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Экспорт результатов"), name,
                                                      QStringLiteral("CSV (*.csv)"));
    if (path.isEmpty())
        return;
    auto filter = makeFilter(user->id());
    try {
        m_controller->exportReport(path, filter);
        statusBar()->showMessage(QStringLiteral("Отчёт сохранён: %1").arg(path), 6000);
    } catch (const TrainerException& e) {
        showError(QStringLiteral("Экспорт"), e.message());
    }
}

// ---------------- профили

void MainWindow::onSwitchProfile()
{
    if (m_session) {
        if (QMessageBox::question(this, QStringLiteral("Смена профиля"),
                                  QStringLiteral("Текущая тренировка будет прервана. Продолжить?"))
            != QMessageBox::Yes)
            return;
        stopSession();
    }

    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Профили пользователей"));
    dlg.resize(460, 360);
    auto* list = new QListWidget;
    auto* btnSelect = new QPushButton(QStringLiteral("Выбрать"));
    auto* btnAdd = new QPushButton(QStringLiteral("Создать…"));
    auto* btnEdit = new QPushButton(QStringLiteral("Изменить…"));
    auto* btnRemove = new QPushButton(QStringLiteral("Удалить"));
    auto* btnClose = new QPushButton(QStringLiteral("Закрыть"));
    btnSelect->setDefault(true);
    auto* buttons = new QVBoxLayout;
    for (QPushButton* b : {btnSelect, btnAdd, btnEdit, btnRemove})
        buttons->addWidget(b);
    buttons->addStretch();
    buttons->addWidget(btnClose);
    auto* layout = new QHBoxLayout(&dlg);
    layout->addWidget(list);
    layout->addLayout(buttons);

    auto fill = [this, list](int selectId) {
        list->clear();
        for (const auto& u : m_controller->users()) {
            auto* item = new QListWidgetItem(QStringLiteral("%1  (%2, %3)")
                                                 .arg(u->displayName(), u->login(), Enums::roleName(u->role())));
            item->setData(Qt::UserRole, u->id());
            const auto cur = m_controller->currentUser();
            if (cur && cur->id() == u->id()) {
                QFont f = item->font();
                f.setBold(true);
                item->setFont(f);
            }
            list->addItem(item);
            if (u->id() == selectId)
                list->setCurrentItem(item);
        }
        if (!list->currentItem() && list->count() > 0)
            list->setCurrentRow(0);
    };
    auto currentId = [list] { return list->currentItem() ? list->currentItem()->data(Qt::UserRole).toInt() : 0; };
    auto canChooseRole = [this] {
        const auto cur = m_controller->currentUser();
        return m_controller->users().empty() || (cur && cur->isTeacher());
    };
    fill(m_controller->currentUser() ? m_controller->currentUser()->id() : 0);

    auto setRights = [&] {
        const auto me = m_controller->currentUser();
        btnRemove->setEnabled(me && me->isTeacher() && currentId() && me->id() != currentId());
        btnEdit->setEnabled(me && currentId() && (me->isTeacher() || me->id() == currentId()));
    };
    connect(list, &QListWidget::currentRowChanged, &dlg, setRights);
    setRights();
    auto select = [&] {
        const int id = currentId();
        if (id == 0)
            return;
        try {
            m_controller->login(id);
            m_settings.setValue(QStringLiteral("lastUserId"), id);
            onLanguageChanged(m_controller->currentUser()->language());
            dlg.accept();
        } catch (const TrainerException& e) {
            QMessageBox::warning(&dlg, QStringLiteral("Профиль"), e.message());
        }
    };
    connect(btnSelect, &QPushButton::clicked, &dlg, select);
    connect(list, &QListWidget::itemDoubleClicked, &dlg, select);
    connect(btnClose, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(btnAdd, &QPushButton::clicked, &dlg, [&] {
        auto u = std::make_shared<UserProfile>();
        u->setLanguage(m_language);
        if (!editProfileDialog(&dlg, *u, true, canChooseRole()))
            return;
        try {
            m_controller->addUser(u);
            fill(u->id());
        } catch (const TrainerException& e) {
            QMessageBox::warning(&dlg, QStringLiteral("Новый профиль"), e.message());
        }
    });
    connect(btnEdit, &QPushButton::clicked, &dlg, [&] {
        const auto u = m_controller->user(currentId());
        if (!u)
            return;
        auto copy = std::shared_ptr<UserProfile>(u->clone());
        if (!editProfileDialog(&dlg, *copy, false, canChooseRole()))
            return;
        try {
            m_controller->editUser(copy);
            fill(copy->id());
        } catch (const TrainerException& e) {
            QMessageBox::warning(&dlg, QStringLiteral("Изменение профиля"), e.message());
        }
    });
    connect(btnRemove, &QPushButton::clicked, &dlg, [&] {
        const auto u = m_controller->user(currentId());
        if (!u)
            return;
        if (QMessageBox::question(&dlg, QStringLiteral("Удаление профиля"),
                                  QStringLiteral("Удалить профиль «%1» вместе со всеми его результатами?\n"
                                                 "Операцию можно отменить (Ctrl+Z).").arg(u->displayName()))
            != QMessageBox::Yes)
            return;
        try {
            m_controller->removeUser(u->id());
            fill(0);
        } catch (const TrainerException& e) {
            QMessageBox::warning(&dlg, QStringLiteral("Удаление профиля"), e.message());
        }
    });
    dlg.exec();
    updateStatus(0, 100);
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (m_session && m_session->metrics().totalKeys() && m_session->state() != SessionState::Finished) {
        if (QMessageBox::question(this, QStringLiteral("Выход"),
                                  QStringLiteral("Тренировка не завершена, её результат не будет сохранён. Выйти?"))
            != QMessageBox::Yes) {
            event->ignore();
            return;
        }
        stopSession();
    }
    m_settings.sync();
    event->accept();
}


// Installed after setupActions so all shortcuts retain their original handlers.
void MainWindow::installPanel(){
    menuBar()->hide();ui->mainToolBar->hide();statusBar()->hide();
    ui->centralLayout->setContentsMargins(0,0,0,0);
    ui->centralLayout->setSpacing(0);ui->rightLayout->setSpacing(0);
    ui->centralLayout->removeItem(ui->leftLayout);
    panel=new QScrollArea(this);
    panel->setWidgetResizable(true);
    panel->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    panel->setFrameShape(QFrame::NoFrame);
    auto page=new QWidget;
    panel->setWidget(page);
    auto col=new QVBoxLayout(page);
    col->setContentsMargins(19,18,19,24);col->setSpacing(9);
    ui->centralLayout->addWidget(panel);
    ui->centralLayout->setStretch(0,1);ui->centralLayout->setStretch(1,0);
    panel->hide();
    auto close=new QPushButton("Закрыть настройки");
    col->addWidget(close);
    connect(close,&QPushButton::clicked,this,&MainWindow::togglePanel);
    connect(m_typing,&TypingWidget::settings,this,&MainWindow::togglePanel);
    connect(m_typing,&TypingWidget::repeat,this,&MainWindow::onStartExercise);
    connect(m_typing,&TypingWidget::details,this,[this]{QMessageBox::information(this,"Результат тренировки",reportText);});
    connect(m_typing,&TypingWidget::chosen,this,[this](int i){
        panel->hide();
        onLanguageChanged(i==0?Language::Russian:i==1?Language::English:Language::French);

        startSaved();
    });
    col->addWidget(m_statusLabel);m_statusLabel->setWordWrap(true);
    auto buttons=[&](std::initializer_list<QAction*> actions){
        auto row=new QHBoxLayout;col->addLayout(row);
        for(auto a:actions){
            addAction(a);
            auto button=new QToolButton;button->setDefaultAction(a);
            button->setToolButtonStyle(Qt::ToolButtonTextOnly);
            button->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
            row->addWidget(button);
        }
    };
    buttons({ui->actionStart,ui->actionPause,ui->actionFinish});
    auto change=new QPushButton("Сменить упражнение или язык");
    col->addWidget(change);
    connect(change,&QPushButton::clicked,this,[this]{
        if(m_session&&m_session->metrics().totalKeys()&&QMessageBox::question(this,"Тренировка","Прервать текущую попытку без сохранения?")!=QMessageBox::Yes)return;
        stopSession();updateExerciseInfo();updateStatus(0,100);
    });
    col->addWidget(m_languageCombo);
    ui->exerciseList->setFixedHeight(155);
    col->addLayout(ui->leftLayout);
    buttons({ui->actionAddExercise,ui->actionEditExercise,ui->actionRemoveExercise});
    buttons({ui->actionStatistics,ui->actionSwitchProfile});
    buttons({ui->actionProblemChars,ui->actionExportCsv});
    qApp->setStyleSheet(
        "QWidget {background:#faf8f1; color:#282621; font-family:'Segoe UI';}"
        "QPushButton,QToolButton,QComboBox,QLineEdit,QListWidget {"
        "background:#f1eee4; border:1px solid #d7d2c5; border-radius:4px; padding:6px;}"
        "QPushButton:hover,QToolButton:hover,QListWidget::item:selected {background:#d6e7df; color:#153f38;}"
        "QWidget:disabled {color:#888580;} QListWidget::item {padding:4px;}");
    auto keys=new QCheckBox("Экранная клавиатура");
    col->addWidget(keys);m_keyboard->hide();
    connect(keys,&QCheckBox::toggled,m_keyboard,&QWidget::setVisible);
    buttons({ui->actionFingerZones});
    buttons({ui->actionFontBigger,ui->actionFontSmaller});
    buttons({ui->actionUndo,ui->actionRedo});
    buttons({ui->actionMethod,ui->actionAbout,ui->actionExit});
    for(auto w:{ui->labelTitle,ui->labelTime,ui->labelCpm,ui->labelHint})col->addWidget(w);
    col->addWidget(ui->progressBar);
    ui->labelWpm->hide();ui->labelAccuracy->hide();
    connect(statusBar(),&QStatusBar::messageChanged,this,[this](QString msg){
        if(!msg.isEmpty()&&!msg.startsWith("Ожидался"))ui->labelHint->setText(msg);
    });
}
void MainWindow::togglePanel(){
    if(panel->isVisible()){panel->hide();m_typing->setFocus();return;}
    panel->setFixedWidth(354);
    panel->show();
}
void MainWindow::startSaved(){
    int fallback=m_language==Language::Russian?27:m_language==Language::English?28:29;
    selectExercise(m_settings.value("ink/id/"+Enums::languageToCode(m_language),fallback).toInt());
    if(selectedExerciseId())onStartExercise();else togglePanel();
}





