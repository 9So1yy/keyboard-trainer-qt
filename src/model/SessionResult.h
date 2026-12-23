#pragma once

#include "Entity.h"
#include "Enums.h"

#include <QChar>
#include <QDateTime>
#include <map>
#include <utility>
#include <vector>



// Результат одной тренировки
class SessionResult : public Entity
{
public:
    // символ -> (количество попыток, количество ошибок)
    using CharStats = std::map<QChar, std::pair<int, int>>;

    SessionResult();
    SessionResult(int userId, int exerciseId, Language lang);

    bool registerKey(QChar expected, QChar typed);
    void recalculate(qint64 ms) { m_durationMs = ms; }
    void addSpeedSample() { m_speedSamples.push_back(cpm()); }
    const std::vector<double>& speedSamples() const { return m_speedSamples; }
    QString problemChars(int n) const;
    static QString rankProblemChars(const CharStats& stats, int n, int minAttempts = 1);
    void reset();
    int firstCorrect() const { return m_firstCorrect; }
    void setMetrics(const SessionResult& engine, qint64 durationMs);

    double cpm() const;        // формула (1.1)
    double wpm() const;        // формула (1.2)
    double accuracy() const;   // формула (1.3)

    const CharStats& charStats() const { return m_charStats; }
    void setCharStat(QChar ch, int attempts, int errors);
    std::vector<QStringList> statsToRecords() const;

    bool completed() const { return m_completed; }
    bool passed() const { return m_passed; }
    QString exerciseTitle() const { return m_exerciseTitle; }
    void setCompleted(bool value) { m_completed = value; }
    void setPassed(bool value) { m_passed = value; }
    void setExerciseTitle(const QString& value) { m_exerciseTitle = value; }

    int userId() const { return m_userId; }
    int exerciseId() const { return m_exerciseId; }
    Language language() const { return m_language; }
    QDateTime startedAt() const { return m_startedAt; }
    void setStartedAt(const QDateTime& dt) { m_startedAt = dt; }
    qint64 durationMs() const { return m_durationMs; }
    int totalKeys() const { return m_totalKeys; }
    int correctKeys() const { return m_correctKeys; }
    int errorKeys() const { return m_totalKeys - m_correctKeys; }

    QStringList toRecord() const override;
    void fromRecord(const QStringList& fields) override;
    SessionResult* clone() const override { return new SessionResult(*this); }

private:
    int m_userId = 0;
    int m_exerciseId = 0;
    Language m_language = Language::Russian;
    QDateTime m_startedAt;
    qint64 m_durationMs = 0;
    int m_totalKeys = 0;
    int m_correctKeys = 0;
    int m_firstCorrect = 0;
    CharStats m_charStats;
    std::vector<double> m_speedSamples;
    bool m_completed = false;
    bool m_passed = false;
    QString m_exerciseTitle;
};
