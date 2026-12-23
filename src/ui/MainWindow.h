#pragma once

#include "Enums.h"

#include <QMainWindow>
#include <QSettings>

namespace Ui { class MainWindow; }
class ExerciseSession;
class QActionGroup;
class QComboBox;
class QLineEdit;
class QLabel;
class TrainerController;
class TypingWidget;
class VirtualKeyboardWidget;

// Главное окно программы
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(TrainerController* controller, QWidget* parent = nullptr);
    ~MainWindow() override;

    // Выбор профиля при запуске; false — пользователь отказался
    bool ensureProfile();

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private slots:
    void onStartExercise();
    void onPauseResume();
    void onSessionFinished();
    void onLanguageChanged(Language lang);
    void onAddExercise();
    void onEditExercise();
    void onRemoveExercise();
    void onUndo();
    void onRedo();
    void onOpenStatistics();
    void onShowProblemChars();
    void onSwitchProfile();
    void onExportCsv();
    void updateStatus(double cpm, double accuracy);

private:
    void setupActions();
    void installPanel();
    void togglePanel();
    void startSaved();
    class QScrollArea* panel=nullptr;
    QString reportText;
    void refreshExercises();
    void updateExerciseInfo();
    void updateActions();
    void updateUndoActions();
    void stopSession();
    void showError(const QString& title, const QString& message);
    int selectedExerciseId() const;
    void enterSymbol(const QString& text, int key, int scanCode);
    void selectExercise(int id);
    QLineEdit* m_search;

    Ui::MainWindow* ui;
    TrainerController* m_controller;
    VirtualKeyboardWidget* m_keyboard;
    TypingWidget* m_typing;
    ExerciseSession* m_session = nullptr;
    Language m_language = Language::Russian;
    QLabel* m_statusLabel;
    QComboBox* m_languageCombo;
    QActionGroup* m_languageGroup;
    QSettings m_settings;
};

