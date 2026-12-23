#pragma once
#include <QWidget>
class QLabel;

class TypingWidget : public QWidget
{
    Q_OBJECT
public:
    explicit TypingWidget(QWidget* parent = nullptr);
    void setText(const QString& value);
    void setPlaceholder(const QString& value);
    void setFontPointSize(int value);
    int fontPointSize() const { return fontSize; }
    void welcome();
    void setPaused(bool value);
    void onCharChecked(int index, bool correct);
    void stats(double cpm, double accuracy, qint64 ms);
    void finish(int errors, double best, bool record, QString summary);
    bool choosing = false;

signals:
    void chosen(int index);
    void settings();
    void repeat();
    void details();

private:
    void showLine();
    QLabel *title, *line, *hint, *numbers;
    QWidget *languages, *actions;
    QString text, placeholder;
    int pos = 0, fontSize = 18;
    bool wrong = false;
};
