#include "SessionResult.h"
#include "Exceptions.h"

SessionResult::SessionResult() = default;

SessionResult::SessionResult(int userId, int exerciseId, Language lang)
    : m_userId(userId), m_exerciseId(exerciseId), m_language(lang),
      m_startedAt(QDateTime::currentDateTime())
{
}

void SessionResult::setMetrics(const SessionResult& engine, qint64 durationMs)
{
    m_totalKeys = engine.totalKeys();
    m_correctKeys = engine.correctKeys();
    m_firstCorrect = engine.firstCorrect();
    m_durationMs = durationMs;
    m_charStats = engine.charStats();
}

double SessionResult::cpm() const
{
    return m_durationMs > 0 ? (m_correctKeys - m_firstCorrect) * 60000.0 / m_durationMs : 0.0;
}

double SessionResult::wpm() const
{
    return cpm() / 5.0;
}

double SessionResult::accuracy() const
{
    return m_totalKeys > 0 ? m_correctKeys * 100.0 / m_totalKeys : 0.0;
}

void SessionResult::setCharStat(QChar ch, int attempts, int errors)
{
    m_charStats[ch] = {attempts, errors};
}

std::vector<QStringList> SessionResult::statsToRecords() const
{
    std::vector<QStringList> records;
    records.reserve(m_charStats.size());
    for (const auto& [ch, st] : m_charStats)
        records.push_back({QString::number(m_id), QString(ch),
                           QString::number(st.first), QString::number(st.second)});
    return records;
}

QStringList SessionResult::toRecord() const
{
    return {QString::number(m_id), QString::number(m_userId), QString::number(m_exerciseId),
            Enums::languageToCode(m_language), m_startedAt.toString(Qt::ISODate),
            QString::number(m_durationMs), QString::number(m_totalKeys),
            QString::number(m_correctKeys), QString::number(m_completed),
            QString::number(m_passed), m_exerciseTitle, QString::number(m_firstCorrect)};
}

void SessionResult::fromRecord(const QStringList& f)
{
    requireFields(f, 8);
    m_id = parseInt(f[0], QStringLiteral("id"));
    m_userId = parseInt(f[1], QStringLiteral("userId"));
    m_exerciseId = parseInt(f[2], QStringLiteral("exerciseId"));
    m_language = Enums::languageFromCode(f[3]);
    m_startedAt = QDateTime::fromString(f[4].trimmed(), Qt::ISODate);
    if (!m_startedAt.isValid())
        throw invalidField(QStringLiteral("startedAt"),
                                  QStringLiteral("Неверный формат даты «%1»").arg(f[4]));
    m_durationMs = parseInt64(f[5], QStringLiteral("durationMs"));
    m_totalKeys = parseInt(f[6], QStringLiteral("totalKeys"));
    m_correctKeys = parseInt(f[7], QStringLiteral("correctKeys"));
    // У записей старой версии нет подтверждения завершения задания.
    if (f.size() != 8 && f.size() != 12)
        throw invalidField("session", "Ожидалось 8 или 12 полей результата");
    if (f.size() == 12) {
        const int completed = parseInt(f[8], "completed");
        const int passed = parseInt(f[9], "passed");
        if (completed < 0 || completed > 1 || passed < 0 || passed > completed)
            throw invalidField("completed", "Некорректные признаки завершения и зачёта");
        m_completed = completed;
        m_passed = passed;
        m_exerciseTitle = f[10];
        m_firstCorrect = parseInt(f[11], "firstCorrect");
        if (m_firstCorrect < 0 || m_firstCorrect > 1 || m_firstCorrect > m_correctKeys)
            throw invalidField("firstCorrect", "Неверная поправка первого символа");
    }
    if (m_id <= 0 || m_userId <= 0 || m_exerciseId <= 0)
        throw invalidField("id", "Номер записи должен быть положительным");
    if (m_durationMs < 0 || m_totalKeys < 0 || m_correctKeys < 0 || m_correctKeys > m_totalKeys)
        throw invalidField(QStringLiteral("correctKeys"),
                                  QStringLiteral("Недопустимые значения счётчиков нажатий"));
}
