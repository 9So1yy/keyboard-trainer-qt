#include "TypingWidget.h"
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

TypingWidget::TypingWidget(QWidget* parent) : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 18, 24, 18);
    auto top = new QHBoxLayout;
    top->addWidget(new QLabel("Чернила"));
    top->addStretch();
    auto menu = new QPushButton("Настройки");
    menu->setObjectName("options");
    top->addWidget(menu);
    connect(menu, &QPushButton::clicked, this, &TypingWidget::settings);
    layout->addLayout(top);
    layout->addStretch();

    title = new QLabel;
    title->setFont(QFont("Georgia", 19));
    line = new QLabel;
    line->setTextFormat(Qt::RichText);
    line->setWordWrap(true);
    hint = new QLabel;
    hint->setWordWrap(true);
    numbers = new QLabel;
    for (auto label : {title, line, hint, numbers})
        label->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);
    layout->addSpacing(12);
    layout->addWidget(line);
    languages = new QWidget;
    auto choices = new QVBoxLayout(languages);
    QStringList names = {"Русский", "English", "Français"};
    for (int i = 0; i < names.size(); ++i) {
        auto button = new QPushButton(names[i]);
        button->setObjectName("language" + QString::number(i));
        button->setFixedSize(210, 40);
        choices->addWidget(button, 0, Qt::AlignCenter);
        connect(button, &QPushButton::clicked, this, [this, i] {
            choosing = false;
            emit chosen(i);
        });
    }
    layout->addWidget(languages);
    layout->addSpacing(16);
    layout->addWidget(hint);
    actions = new QWidget;
    auto row = new QHBoxLayout(actions);
    auto again = new QPushButton("Повторить");
    again->setObjectName("repeatLesson");
    auto more = new QPushButton("Подробнее");
    row->addStretch();
    row->addWidget(again);
    row->addWidget(more);
    row->addStretch();
    connect(again, &QPushButton::clicked, this, &TypingWidget::repeat);
    connect(more, &QPushButton::clicked, this, &TypingWidget::details);
    layout->addWidget(actions);
    layout->addStretch();
    layout->addWidget(numbers);
    welcome();
}

void TypingWidget::welcome()
{
    choosing = true;
    title->setText("Выберите язык");
    languages->show();
    actions->hide();
    line->hide();
    numbers->hide();
    hint->setText("Переключите раскладку клавиатуры перед началом");
}

void TypingWidget::setText(const QString& value)
{
    text = value;
    pos = 0;
    wrong = choosing = false;
    languages->hide();
    actions->hide();
    numbers->setVisible(!text.isEmpty());
    title->clear();
    line->show();
    showLine();
}

void TypingWidget::setPlaceholder(const QString& value)
{
    placeholder = value;
    if (text.isEmpty() && !choosing) showLine();
}

void TypingWidget::setFontPointSize(int value)
{
    fontSize = qBound(10, value, 36);
    if (!choosing && !actions->isVisible()) showLine();
}

void TypingWidget::setPaused(bool value)
{
    if (value) {
        line->setText("Пауза");
        hint->setText("Нажмите Esc, чтобы продолжить");
    } else {
        showLine();
    }
}

void TypingWidget::onCharChecked(int index, bool correct)
{
    pos = correct ? index + 1 : index;
    wrong = !correct;
    showLine();
}

void TypingWidget::showLine()
{
    line->setFont(QFont("Georgia", fontSize));
    if (text.isEmpty()) {
        line->setText(placeholder.toHtmlEscaped());
        hint->clear();
        return;
    }
    // Показываем небольшой отрывок, чтобы длинный текст помещался в окне.
    int first = qMax(0, pos - 18);
    while (first > 0 && pos - first < 28 && text[first - 1] != ' ') --first;
    QString before = text.mid(first, pos - first).toHtmlEscaped();
    if (before.endsWith(' ')) before.back() = QChar(160);
    QString current = text.mid(pos, 1);
    QString after = text.mid(pos + 1, 48);
    if (after.startsWith(' ')) after.front() = QChar(160);
    if (pos + 1 + after.size() < text.size()) {
        int end = after.lastIndexOf(' ');
        if (end > 0) after.truncate(end);
        after += "…";
    }
    const bool space = current == " ";
    if (space) current = "␣";
    QString color = wrong ? "#c74736" : "#267468";
    line->setText("<span style='color:#87847c'>" + before +
        "</span><b style='color:" + color + "'><u>" + current.toHtmlEscaped() +
        "</u></b>" + after.toHtmlEscaped());
    if (wrong) hint->setText("Ошибка. Введите выделенный знак ещё раз");
    else if (space) hint->setText("Нажмите пробел");
    else hint->setText("Esc — пауза     F8 — завершить");
}

void TypingWidget::stats(double cpm, double accuracy, qint64 ms)
{
    numbers->setText(QString("%1 зн/мин      %2 %      %3 с")
        .arg(qRound(cpm)).arg(accuracy, 0, 'f', 1).arg(ms / 1000));
}

void TypingWidget::finish(int errors, double best, bool record, QString summary)
{
    title->setText(summary);
    line->setFont(QFont("Georgia", 17));
    line->setText(QString("Ошибок — %1").arg(errors));
    hint->setText(QString("%1 — %2 WPM").arg(record ? "Новый рекорд" : "Лучший результат")
                  .arg(best, 0, 'f', 1));
    actions->show();
}
