#pragma once

#include "SessionFilter.h"
#include "SessionResult.h"

#include <QDialog>
#include <memory>
#include <vector>

namespace Ui { class StatisticsDialog; }
class TrainerController;

// История результатов: поиск, сортировка, удаление, график и экспорт
class StatisticsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit StatisticsDialog(TrainerController* controller, QWidget* parent = nullptr);
    ~StatisticsDialog() override;

protected:
    void resizeEvent(QResizeEvent* event) override;

private slots:
    void onSearch();
    void onSortByColumn(int column);
    void onDeleteSelected();
    void onExportCsv();

private:
    void fillTable();
    void updateChart();
    void updateSummary();

    Ui::StatisticsDialog* ui;
    TrainerController* m_controller;
    SessionFilter m_filter;
    std::vector<std::shared_ptr<SessionResult>> m_results;
    int m_sortColumn = 0;
    bool m_sortAscending = false;
};
