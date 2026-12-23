#include "LessonExercise.h"
#include "TextExercise.h"
#include "Exceptions.h"

#include "Dictionary.h"
#include "SessionResult.h"

int TextExercise::wordCount() const
{
    return m_text.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts).size();
}

QString TextExercise::generateText(const Dictionary* dict) const
{
    if (m_sprint) return specialText(dict);
    return m_text.simplified().normalized(QString::NormalizationForm_C);
}

QString TextExercise::details() const
{
    if (m_sprint) {
        return QStringLiteral("Время: %1 с\nИсточник: %2\nЗачёт: скорость ≥ %3 WPM")
            .arg(m_timeLimitSec)
            .arg(m_text.isEmpty() ? QStringLiteral("готовые предложения") : QStringLiteral("текст"))
            .arg(m_targetWpm);
    }
    return QStringLiteral("Слов: %1, знаков: %2").arg(wordCount()).arg(m_text.simplified().size());
}

QStringList TextExercise::toRecord() const
{
    QStringList r = Exercise::toRecord();
    r << m_textFile;
    if (m_sprint) r << QString::number(m_timeLimitSec) << QString::number(m_targetWpm);
    return r;
}

void TextExercise::fromRecord(const QStringList& f)
{
    requireFields(f, BASE_FIELDS + 1);
    Exercise::fromRecord(f);
    if (m_sprint) {
        requireFields(f, BASE_FIELDS + 3);
        m_timeLimitSec = parseInt(f[7], QStringLiteral("timeLimitSec"));
        m_targetWpm = parseInt(f[8], QStringLiteral("targetWpm"));
    }
    m_textFile = f[6].trimmed();
}

void TextExercise::validate() const
{
    Exercise::validate();
    if (m_sprint) {
        if (m_timeLimitSec < 10 || m_timeLimitSec > 600)
            throw invalidField(QStringLiteral("timeLimitSec"),
                                      QStringLiteral("Лимит времени должен быть от 10 до 600 секунд"));
        if (m_targetWpm < 1 || m_targetWpm > 200)
            throw invalidField(QStringLiteral("targetWpm"),
                                      QStringLiteral("Целевая скорость должна быть от 1 до 200 WPM"));
    }
    if (!m_sprint && m_text.trimmed().isEmpty())
        throw invalidField(QStringLiteral("text"), QStringLiteral("Текст упражнения пуст"));
    if (m_text.size() > MAX_TEXT_LENGTH)
        throw invalidField(QStringLiteral("text"),
                                  QStringLiteral("Длина текста превышает %1 символов").arg(MAX_TEXT_LENGTH));
}

QString TextExercise::specialText(const Dictionary* dict) const
{
    // Запас текста из расчёта скорости 1200 знаков в минуту
    const int needed = qMax(200, m_timeLimitSec * 20);
    QString text;
    const QString base = m_text.simplified();
    if (!base.isEmpty()) {
        while (text.size() < needed) {
            if (!text.isEmpty())
                text += QLatin1Char(' ');
            text += base;
        }
        return text;
    }
    LessonExercise lesson;
    lesson.setLanguage(m_language);
    lesson.setLength(qMin(needed, 5000));
    const QString passage = lesson.generateText(dict);
    text = passage;
    while (text.size() < needed)
        text += " " + passage;
    return text;
}

bool TextExercise::isPassed(const SessionResult& r) const
{
    if (!m_sprint) return Exercise::isPassed(r);
    return r.completed() && r.wpm() >= m_targetWpm;
}

