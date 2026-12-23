#pragma once

#include "Exercise.h"

// Набор связного текста
class TextExercise : public Exercise
{
public:
    explicit TextExercise(bool sprint = false) : m_sprint(sprint) {}

    ExerciseType type() const override { return m_sprint ? ExerciseType::Sprint : ExerciseType::Text; }
    int wordCount() const;
    QString generateText(const Dictionary* dict) const override;
    QString details() const override;

    QStringList toRecord() const override;
    void fromRecord(const QStringList& fields) override;
    TextExercise* clone() const override { return new TextExercise(*this); }
    void validate() const override;

    QString textFile() const { return m_textFile; }
    void setTextFile(const QString& path) { m_textFile = path; }
    QString text() const { return m_text; }
    void setText(const QString& text) { m_text = text; }

    bool isPassed(const SessionResult& r) const override;
    int timeLimitSec() const override { return m_sprint ? m_timeLimitSec : 0; }
    void setTimeLimitSec(int sec) { m_timeLimitSec = sec; }
    int targetWpm() const { return m_targetWpm; }
    void setTargetWpm(int wpm) { m_targetWpm = wpm; }

private:
    bool m_sprint;
    int m_timeLimitSec = 60;
    int m_targetWpm = 30;
    QString specialText(const Dictionary* dict) const;

    QString m_textFile;
    QString m_text;
};
