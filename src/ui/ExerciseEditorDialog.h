#pragma once

#include "Exercise.h"

#include <QDialog>
#include <memory>

namespace Ui { class ExerciseEditorDialog; }

// Диалог создания и редактирования упражнения
class ExerciseEditorDialog : public QDialog
{
    Q_OBJECT

public:
    // ex — копия редактируемого упражнения (или новое упражнение)
    explicit ExerciseEditorDialog(std::shared_ptr<Exercise> ex, QWidget* parent = nullptr);
    ~ExerciseEditorDialog() override;

    std::shared_ptr<Exercise> result() const { return m_exercise; }

protected:
    void accept() override;

private slots:
    void onTypeChanged(int index);
    void onLoadTextFromFile();

private:
    void fillForm();
    ExerciseType selectedType() const;
    void updateTextInfo();

    Ui::ExerciseEditorDialog* ui;
    std::shared_ptr<Exercise> m_exercise;
};
