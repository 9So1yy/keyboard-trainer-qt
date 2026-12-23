#include "ExerciseEditorDialog.h"
#include "ui_ExerciseEditorDialog.h"

#include "LessonExercise.h"
#include "Exceptions.h"
#include "ExerciseFactory.h"
#include "TextExercise.h"

#include <QFile>
#include <QFileDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QTextStream>

ExerciseEditorDialog::ExerciseEditorDialog(std::shared_ptr<Exercise> ex, QWidget* parent)
    : QDialog(parent), ui(new Ui::ExerciseEditorDialog), m_exercise(std::move(ex))
{
    ui->setupUi(this);
    setMinimumWidth(485);
    ui->labelTitle->setObjectName("editTitleLabel");
    ui->buttonBox->button(QDialogButtonBox::Ok)->setMinimumWidth(126);
    ui->buttonBox->button(QDialogButtonBox::Cancel)->setMinimumWidth(108);
    ui->buttonBox->button(QDialogButtonBox::Ok)->setText("Сохранить");
    ui->buttonBox->button(QDialogButtonBox::Cancel)->setText("Отмена");
    ui->editTitle->setMaxLength(80);
    ui->comboType->addItem(QStringLiteral("Урок (набор клавиш)"), static_cast<int>(ExerciseType::Lesson));
    ui->comboType->addItem(QStringLiteral("Связный текст"), static_cast<int>(ExerciseType::Text));
    ui->comboType->addItem(QStringLiteral("Спринт на время"), static_cast<int>(ExerciseType::Sprint));
    ui->comboType->addItem(QStringLiteral("Адаптивное (проблемные символы)"), static_cast<int>(ExerciseType::Adaptive));
    for (Language lang : Enums::allLanguages())
        ui->comboLanguage->addItem(Enums::languageName(lang), static_cast<int>(lang));

    // Значения по умолчанию для полей, которых нет у исходного типа
    ui->spinLength->setValue(200);
    ui->spinMinAccuracy->setValue(95);
    ui->spinTopN->setValue(5);
    ui->spinTimeLimit->setValue(60);
    ui->spinTargetWpm->setValue(30);

    fillForm();
    connect(ui->comboType, qOverload<int>(&QComboBox::currentIndexChanged), this, &ExerciseEditorDialog::onTypeChanged);
    connect(ui->buttonLoadFile, &QPushButton::clicked, this, &ExerciseEditorDialog::onLoadTextFromFile);
    connect(ui->editText, &QPlainTextEdit::textChanged, this, &ExerciseEditorDialog::updateTextInfo);
    onTypeChanged(ui->comboType->currentIndex());
    setWindowTitle(m_exercise->id() == 0 ? QStringLiteral("Новое упражнение") : QStringLiteral("Изменение упражнения"));
}

ExerciseEditorDialog::~ExerciseEditorDialog()
{
    delete ui;
}

void ExerciseEditorDialog::fillForm()
{
    ui->comboType->setCurrentIndex(ui->comboType->findData(static_cast<int>(m_exercise->type())));
    ui->comboLanguage->setCurrentIndex(ui->comboLanguage->findData(static_cast<int>(m_exercise->language())));
    ui->editTitle->setText(m_exercise->title());
    ui->spinLevel->setValue(m_exercise->level());

    if (auto* lesson = dynamic_cast<LessonExercise*>(m_exercise.get())) {
        ui->editCharSet->setText(lesson->charSet());
        ui->spinLength->setValue(lesson->length());
        ui->spinMinAccuracy->setValue(lesson->minAccuracy());
    }
    if (auto* adaptive = dynamic_cast<LessonExercise*>(m_exercise.get()); adaptive && adaptive->type() == ExerciseType::Adaptive)
        ui->spinTopN->setValue(adaptive->topN());
    if (auto* text = dynamic_cast<TextExercise*>(m_exercise.get()))
        ui->editText->setPlainText(text->text());
    if (auto* sprint = dynamic_cast<TextExercise*>(m_exercise.get()); sprint && sprint->type() == ExerciseType::Sprint) {
        ui->spinTimeLimit->setValue(sprint->timeLimitSec());
        ui->spinTargetWpm->setValue(sprint->targetWpm());
    }
    updateTextInfo();
}

ExerciseType ExerciseEditorDialog::selectedType() const
{
    return static_cast<ExerciseType>(ui->comboType->currentData().toInt());
}

void ExerciseEditorDialog::onTypeChanged(int)
{
    const ExerciseType t = selectedType();
    const bool lessonLike = t == ExerciseType::Lesson || t == ExerciseType::Adaptive;
    ui->groupLesson->setVisible(lessonLike);
    ui->labelTopN->setVisible(t == ExerciseType::Adaptive);
    ui->spinTopN->setVisible(t == ExerciseType::Adaptive);
    ui->labelCharSet->setText(t == ExerciseType::Adaptive ? QStringLiteral("Символы при отсутствии статистики:")
                                                          : QStringLiteral("Набор символов:"));
    ui->groupSprint->setVisible(t == ExerciseType::Sprint);
    ui->groupText->setVisible(t == ExerciseType::Text || t == ExerciseType::Sprint);
    ui->groupText->setTitle(t == ExerciseType::Sprint ? QStringLiteral("Текст (пусто — готовые предложения)")
                                                      : QStringLiteral("Текст"));
    adjustSize();
}

void ExerciseEditorDialog::onLoadTextFromFile()
{
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Загрузить текст"), QString(),
                                                      QStringLiteral("Текстовые файлы (*.txt);;Все файлы (*)"));
    if (path.isEmpty())
        return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QStringLiteral("Ошибка"),
                             QStringLiteral("Не удалось открыть файл %1").arg(path));
        return;
    }
    QTextStream in(&file);
    const QString text = in.readAll().simplified();
    if (text.size() > Exercise::MAX_TEXT_LENGTH)
        QMessageBox::information(this, QStringLiteral("Текст обрезан"),
                                 QStringLiteral("Длина текста ограничена %1 символами.").arg(Exercise::MAX_TEXT_LENGTH));
    ui->editText->setPlainText(text.left(Exercise::MAX_TEXT_LENGTH));
}

void ExerciseEditorDialog::updateTextInfo()
{
    ui->labelTextInfo->setText(QStringLiteral("Символов: %1 из %2")
                                   .arg(ui->editText->toPlainText().size())
                                   .arg(Exercise::MAX_TEXT_LENGTH));
}

void ExerciseEditorDialog::accept()
{
    // Новый объект нужного типа сохраняет идентификатор, автора и путь к файлу текста
    std::shared_ptr<Exercise> ex = ExerciseFactory::create(selectedType());
    ex->setId(m_exercise->id());
    ex->setAuthorId(m_exercise->authorId());
    ex->setTitle(ui->editTitle->text().trimmed());
    ex->setLanguage(static_cast<Language>(ui->comboLanguage->currentData().toInt()));
    ex->setLevel(ui->spinLevel->value());

    if (auto* lesson = dynamic_cast<LessonExercise*>(ex.get())) {
        lesson->setCharSet(ui->editCharSet->text().normalized(QString::NormalizationForm_C).remove(QLatin1Char(' ')));
        lesson->setLength(ui->spinLength->value());
        lesson->setMinAccuracy(ui->spinMinAccuracy->value());
    }
    if (auto* adaptive = dynamic_cast<LessonExercise*>(ex.get()); adaptive && adaptive->type() == ExerciseType::Adaptive)
        adaptive->setTopN(ui->spinTopN->value());
    if (auto* text = dynamic_cast<TextExercise*>(ex.get())) {
        text->setText(ui->editText->toPlainText().simplified().normalized(QString::NormalizationForm_C));
        if (auto* old = dynamic_cast<TextExercise*>(m_exercise.get()))
            text->setTextFile(old->textFile());
    }
    if (auto* sprint = dynamic_cast<TextExercise*>(ex.get()); sprint && sprint->type() == ExerciseType::Sprint) {
        sprint->setTimeLimitSec(ui->spinTimeLimit->value());
        sprint->setTargetWpm(ui->spinTargetWpm->value());
    }

    try {
        ex->validate();
    } catch (const TrainerException& e) {
        QMessageBox::warning(this, QStringLiteral("Проверка данных"), e.message());
        return;
    }
    m_exercise = ex;
    QDialog::accept();
}
