#include "StatisticsDialog.h"
#include "ui_StatisticsDialog.h"

#include "Exceptions.h"
#include "TrainerController.h"

#include <QFileDialog>
#include <QHeaderView>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <set>

namespace {
enum Column { ColDate, ColUser, ColLanguage, ColExercise, ColTime, ColCpm, ColWpm, ColAccuracy, ColPassed, ColCount };
}

StatisticsDialog::StatisticsDialog(TrainerController* controller, QWidget* parent)
    : QDialog(parent), ui(new Ui::StatisticsDialog), m_controller(controller)
{
    ui->setupUi(this);
    ui->table->setAlternatingRowColors(true);
    const auto me = m_controller->currentUser();

    // Преподаватель видит результаты всех пользователей, ученик — только свои
    if (me && me->isTeacher()) {
        ui->comboUser->addItem(QStringLiteral("Все пользователи"), 0);
        for (const auto& u : m_controller->users())
            ui->comboUser->addItem(u->displayName(), u->id());
        ui->comboUser->setCurrentIndex(ui->comboUser->findData(me->id()));
    } else if (me) {
        ui->comboUser->addItem(me->displayName(), me->id());
        ui->comboUser->setEnabled(false);
    }
    ui->comboLanguage->addItem(QStringLiteral("Все языки"), -1);
    for (Language lang : Enums::allLanguages())
        ui->comboLanguage->addItem(Enums::languageName(lang), static_cast<int>(lang));
    ui->dateFrom->setDate(QDate::currentDate().addMonths(-3));
    ui->dateTo->setDate(QDate::currentDate());

    ui->table->setColumnCount(ColCount);
    ui->table->setHorizontalHeaderLabels({QStringLiteral("Дата"), QStringLiteral("Пользователь"),
                                          QStringLiteral("Язык"), QStringLiteral("Упражнение"),
                                          QStringLiteral("Время"), QStringLiteral("CPM"), QStringLiteral("WPM"),
                                          QStringLiteral("Точность, %"), QStringLiteral("Зачёт")});
    ui->table->horizontalHeader()->setSectionResizeMode(ColExercise, QHeaderView::Stretch);
    ui->table->horizontalHeader()->setSectionsClickable(true);
    ui->table->verticalHeader()->setVisible(false);
    ui->labelChart->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    ui->labelChart->setFixedHeight(170);
    ui->mainLayout->setStretch(1, 1);
    ui->labelSummary->setWordWrap(true);
    ui->table->setMinimumHeight(125);

    connect(ui->buttonSearch, &QPushButton::clicked, this, &StatisticsDialog::onSearch);
    connect(ui->table->horizontalHeader(), &QHeaderView::sectionClicked, this, &StatisticsDialog::onSortByColumn);
    connect(ui->buttonDelete, &QPushButton::clicked, this, &StatisticsDialog::onDeleteSelected);
    connect(ui->buttonExport, &QPushButton::clicked, this, &StatisticsDialog::onExportCsv);
    connect(ui->buttonUndo, &QPushButton::clicked, this, [this] {
        try {
            m_controller->undo();
        } catch (const TrainerException& e) {
            QMessageBox::warning(this, "Отмена", e.message());
        }
    });
    connect(m_controller, &TrainerController::dataChanged, this, &StatisticsDialog::onSearch);
    auto updateUndo = [this] {
        ui->buttonUndo->setEnabled(m_controller->undoManager().canUndo());
        ui->buttonUndo->setToolTip(m_controller->undoManager().undoText());
    };
    connect(&m_controller->undoManager(), &UndoManager::stateChanged, this, updateUndo);
    updateUndo();

    onSearch();
}

StatisticsDialog::~StatisticsDialog()
{
    delete ui;
}

void StatisticsDialog::onSearch()
{
    const int lang = ui->comboLanguage->currentData().toInt();
    m_filter = makeFilter(ui->comboUser->currentData().toInt(),
        lang < 0 ? std::nullopt : std::optional<Language>(static_cast<Language>(lang)),
        ui->dateFrom->date(), ui->dateTo->date(),
        ui->spinMinWpm->value(), ui->spinMinAccuracy->value());
    if (ui->dateFrom->date() > ui->dateTo->date()) {
        QMessageBox::warning(this, QStringLiteral("Поиск"), QStringLiteral("Начало периода позже его окончания."));
        return;
    }
    m_results = m_controller->searchSessions(m_filter);
    onSortByColumn(-1);
}

void StatisticsDialog::onSortByColumn(int column)
{
    if (column >= 0) {
        m_sortAscending = column == m_sortColumn ? !m_sortAscending : true;
        m_sortColumn = column;
    }
    auto exerciseTitle = [this](const std::shared_ptr<SessionResult>& r) {
        auto ex = m_controller->exercise(r->exerciseId());
        return !r->exerciseTitle().isEmpty() ? r->exerciseTitle() : ex ? ex->title() : QString();
    };
    auto userName = [this](const std::shared_ptr<SessionResult>& r) {
        auto u = m_controller->user(r->userId());
        return u ? u->displayName() : QString();
    };
    auto less = [&](const std::shared_ptr<SessionResult>& a, const std::shared_ptr<SessionResult>& b) {
        switch (m_sortColumn) {
        case ColUser:     return QString::localeAwareCompare(userName(a), userName(b)) < 0;
        case ColLanguage: return a->language() < b->language();
        case ColExercise: return QString::localeAwareCompare(exerciseTitle(a), exerciseTitle(b)) < 0;
        case ColTime:     return a->durationMs() < b->durationMs();
        case ColCpm:
        case ColWpm:      return a->cpm() < b->cpm();
        case ColAccuracy: return a->accuracy() < b->accuracy();
        default:          return a->startedAt() < b->startedAt();
        }
    };
    std::stable_sort(m_results.begin(), m_results.end(), [&](const auto& a, const auto& b) {
        return m_sortAscending ? less(a, b) : less(b, a);
    });
    ui->table->horizontalHeader()->setSortIndicatorShown(true);
    ui->table->horizontalHeader()->setSortIndicator(m_sortColumn, m_sortAscending ? Qt::AscendingOrder : Qt::DescendingOrder);
    fillTable();
    updateSummary();
    updateChart();
}

void StatisticsDialog::fillTable()
{
    ui->table->setRowCount(static_cast<int>(m_results.size()));
    for (int row = 0; row < static_cast<int>(m_results.size()); ++row) {
        const auto& r = m_results[static_cast<std::size_t>(row)];
        const auto ex = m_controller->exercise(r->exerciseId());
        const auto user = m_controller->user(r->userId());
        const qint64 sec = r->durationMs() / 1000;
        const QStringList cells{
            r->startedAt().toString(QStringLiteral("dd.MM.yyyy HH:mm:ss")),
            user ? user->displayName() : QStringLiteral("—"),
            Enums::languageName(r->language()),
            (!r->exerciseTitle().isEmpty() ? r->exerciseTitle() : ex ? ex->title() : QString("Задание"))
                + (ex ? "" : " (удалено)"),
            QStringLiteral("%1:%2").arg(sec / 60).arg(sec % 60, 2, 10, QLatin1Char('0')),
            QString::number(r->cpm(), 'f', 0),
            QString::number(r->wpm(), 'f', 1),
            QString::number(r->accuracy(), 'f', 1),
            r->passed() ? "да" : r->completed() ? "нет" : "прервано"};
        for (int c = 0; c < ColCount; ++c) {
            auto* item = new QTableWidgetItem(cells[c]);
            if (c == ColDate)
                item->setData(Qt::UserRole, r->id());
            if (c >= ColTime)
                item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            if (c == ColExercise && !ex)
                item->setForeground(Qt::gray);
            ui->table->setItem(row, c, item);
        }
    }
    ui->table->resizeColumnsToContents();
    for (int i = 0; i < ColCount; ++i) {
        if (i != ColExercise)
            ui->table->setColumnWidth(i, ui->table->columnWidth(i) + 10);
    }
    ui->table->horizontalHeader()->setSectionResizeMode(ColExercise, QHeaderView::Stretch);
}

void StatisticsDialog::updateSummary()
{
    if (m_results.empty()) {
        ui->labelSummary->setText(QStringLiteral("Результатов не найдено."));
        return;
    }
    double sumWpm = 0, sumAcc = 0, best = 0;
    qint64 totalMs = 0;
    for (const auto& r : m_results) {
        sumWpm += r->wpm();
        sumAcc += r->accuracy();
        best = std::max(best, r->wpm());
        totalMs += r->durationMs();
    }
    const double n = static_cast<double>(m_results.size());
    ui->labelSummary->setText(QStringLiteral("Найдено: %1 · средняя скорость: %2 WPM · лучшая: %3 WPM · "
                                             "средняя точность: %4 % · общее время: %5 мин")
                                  .arg(m_results.size())
                                  .arg(sumWpm / n, 0, 'f', 1)
                                  .arg(best, 0, 'f', 1)
                                  .arg(sumAcc / n, 0, 'f', 1)
                                  .arg(totalMs / 60000.0, 0, 'f', 1));
}

void StatisticsDialog::resizeEvent(QResizeEvent* event)
{
    QDialog::resizeEvent(event);
    updateChart();
}

void StatisticsDialog::updateChart()
{
    const QSize size = ui->labelChart->size() - QSize(4, 4);
    if (size.width() < 50 || size.height() < 50)
        return;
    QPixmap pix(size);
    pix.fill(Qt::white);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);

    // График строится в хронологическом порядке независимо от сортировки таблицы
    auto results = m_results;
    std::sort(results.begin(), results.end(), [](const auto& a, const auto& b) { return a->startedAt() < b->startedAt(); });
    if (results.size() < 2) {
        p.setPen(Qt::gray);
        p.drawText(pix.rect(), Qt::AlignCenter, QStringLiteral("Для графика скорости нужно не менее двух результатов"));
        ui->labelChart->setPixmap(pix);
        return;
    }

    const QRectF area(48, 23, size.width() - 64, size.height() - 50);
    p.setPen(QColor("#3a5075"));
    p.drawText(12, 16, "Скорость, слов в минуту");
    p.drawText(pix.rect().adjusted(0, 0, -12, -5), Qt::AlignRight | Qt::AlignBottom,
               "Тренировки в порядке выполнения");
    double maxWpm = 10;
    for (const auto& r : results)
        maxWpm = std::max(maxWpm, r->wpm());
    const auto me = m_controller->user(ui->comboUser->currentData().toInt());
    const int goal = me ? me->goalWpm() : 0;
    maxWpm = std::max(maxWpm, static_cast<double>(goal)) * 1.15;

    p.setPen(QColor(0xDD, 0xE1, 0xE6));
    QFont small = font();
    small.setPointSize(8);
    p.setFont(small);
    for (int i = 0; i <= 4; ++i) {
        const double y = area.bottom() - area.height() * i / 4.0;
        p.setPen(QColor(0xE4, 0xE7, 0xEB));
        p.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
        p.setPen(QColor(0x66, 0x6C, 0x75));
        p.drawText(QRectF(0, y - 8, area.left() - 6, 16), Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(maxWpm * i / 4.0, 'f', 0));
    }

    auto pointAt = [&](std::size_t i) {
        const double x = area.left() + area.width() * i / (results.size() - 1.0);
        const double y = area.bottom() - area.height() * results[i]->wpm() / maxWpm;
        return QPointF(x, y);
    };
    if (goal > 0 && ui->comboUser->currentData().toInt() != 0) {
        const double gy = area.bottom() - area.height() * goal / maxWpm;
        p.setPen(QPen(QColor(0xE0, 0x8A, 0x1E), 1.5, Qt::DashLine));
        p.drawLine(QPointF(area.left(), gy), QPointF(area.right(), gy));
        p.drawText(QRectF(area.right() - 120, gy - 18, 120, 16), Qt::AlignRight, QStringLiteral("цель %1").arg(goal));
    }
    QPainterPath path(pointAt(0));
    for (std::size_t i = 1; i < results.size(); ++i)
        path.lineTo(pointAt(i));
    p.setPen(QPen(QColor(0x1F, 0x6F, 0xD1), 2));
    p.setBrush(Qt::NoBrush);
    p.drawPath(path);
    p.setBrush(QColor(0x1F, 0x6F, 0xD1));
    for (std::size_t i = 0; i < results.size(); ++i)
        p.drawEllipse(pointAt(i), 3, 3);
    ui->labelChart->setPixmap(pix);
}

void StatisticsDialog::onDeleteSelected()
{
    std::set<int> ids;
    for (const QModelIndex& idx : ui->table->selectionModel()->selectedRows(ColDate))
        ids.insert(idx.data(Qt::UserRole).toInt());
    if (ids.empty()) {
        QMessageBox::information(this, QStringLiteral("Удаление"), QStringLiteral("Выберите строки для удаления."));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("Удаление"),
                              QStringLiteral("Удалить выбранные результаты (%1)? Операцию можно отменить.").arg(ids.size()))
        != QMessageBox::Yes)
        return;
    try {
        m_controller->removeSessions(ids);
    } catch (const TrainerException& e) {
        QMessageBox::warning(this, QStringLiteral("Ошибка"), e.message());
    }
}

void StatisticsDialog::onExportCsv()
{
    const auto me = m_controller->currentUser();
    const QString name = QStringLiteral("report_%1_%2.csv")
                             .arg(me ? me->login() : QStringLiteral("all"),
                                  QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")));
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Экспорт в CSV"), name,
                                                      QStringLiteral("CSV (*.csv)"));
    if (path.isEmpty())
        return;
    try {
        m_controller->exportReport(path, m_filter);
        QMessageBox::information(this, QStringLiteral("Экспорт"), QStringLiteral("Отчёт сохранён:\n%1").arg(path));
    } catch (const TrainerException& e) {
        QMessageBox::warning(this, QStringLiteral("Ошибка экспорта"), e.message());
    }
}
