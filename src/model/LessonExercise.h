#pragma once

#include "Exercise.h"

// Урок по отработке заданного набора клавиш
class LessonExercise : public Exercise
{
public:
    explicit LessonExercise(bool adaptive = false) : m_adaptive(adaptive) {}

    ExerciseType type() const override { return m_adaptive ? ExerciseType::Adaptive : ExerciseType::Lesson; }
    QString generateText(const Dictionary* dict) const override;
    bool isPassed(const SessionResult& r) const override;
    QString details() const override;

    QStringList toRecord() const override;
    void fromRecord(const QStringList& fields) override;
    LessonExercise* clone() const override { return new LessonExercise(*this); }
    void validate() const override;

    QString charSet() const { return m_charSet; }
    void setCharSet(const QString& chars) { m_charSet = chars; }
    int length() const { return m_length; }
    void setLength(int length) { m_length = length; }
    double minAccuracy() const { return m_minAccuracy; }
    void setMinAccuracy(double value) { m_minAccuracy = value; }

    void setProblemChars(const QString& chars) { m_problemChars = chars; }
    QString problemChars() const { return m_problemChars; }
    int topN() const { return m_topN; }
    void setTopN(int n) { m_topN = n; }

    // Наиболее частые буквы языка — используются, пока статистики ошибок нет
    static QString defaultChars(Language lang);

private:
    bool m_adaptive;
    int m_topN = 5;
    QString m_problemChars;

    QString m_charSet;
    int m_length = 200;
    double m_minAccuracy = 95.0;
};
