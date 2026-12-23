#include "ExerciseSession.h"
#include "Exercise.h"
#include "KeyboardLayout.h"

ExerciseSession::ExerciseSession(std::shared_ptr<Exercise> ex, const QString& text,
                                 const KeyboardLayout* layout, int userId, QObject* parent)
    : QObject(parent), m_exercise(std::move(ex)), m_layout(layout), m_userId(userId), m_text(text)
{
    m_tickTimer.setInterval(200);
    connect(&m_tickTimer, &QTimer::timeout, this, &ExerciseSession::onTick);
}

void ExerciseSession::start()
{
    if (m_state != SessionState::Idle)
        return;
    m_state = SessionState::Running;
    m_metrics.reset();
    m_position = 0;
    // Отсчёт времени начинается с первого нажатия
    emit expectedChanged(expectedChar());
    emit statsUpdated(0.0, 100.0);
}

void ExerciseSession::pause()
{
    if (m_state != SessionState::Running)
        return;
    if (m_timer.isValid()) {
        m_accumulatedMs += m_timer.elapsed();
        m_timer.invalidate();
    }
    m_tickTimer.stop();
    m_pendingDead = {};
    m_state = SessionState::Paused;
}

void ExerciseSession::resume()
{
    if (m_state != SessionState::Paused)
        return;
    m_state = SessionState::Running;
    if (m_startedAt.isValid()) {
        m_timer.start();
        m_tickTimer.start();
    }
    emit expectedChanged(expectedChar());
}

QChar ExerciseSession::deadCharForKey(int key)
{
    switch (key) {
    case Qt::Key_Dead_Circumflex: return QChar(0x005E);   // ^
    case Qt::Key_Dead_Diaeresis:  return QChar(0x00A8);   // ¨
    case Qt::Key_Dead_Grave:      return QChar(0x0060);   // `
    case Qt::Key_Dead_Acute:      return QChar(0x00B4);   // ´
    case Qt::Key_Dead_Tilde:      return QChar(0x007E);   // ~
    default:                      return QChar();
    }
}

KeyCheck ExerciseSession::processKey(const QString& text, int key, int scanCode)
{
    if (m_state != SessionState::Running || m_position >= m_text.size())
        return KeyCheck::Ignored;

    if (m_exercise && m_exercise->timeLimitSec() > 0 && remainingSec() == 0) {
        complete();
        return KeyCheck::Ignored;
    }
    if (key == Qt::Key_Backspace) {
        m_pendingDead = {};
        return KeyCheck::Ignored;
    }
    const QChar expected = m_text.at(m_position);
    const KeyInfo* info = m_layout ? m_layout->findKey(scanCode) : nullptr;

    // Мёртвая клавиша: символ не вводится, ожидается вторая часть
    QChar dead = deadCharForKey(key);
    if (dead.isNull() && info && info->isDead) {
        if (text.isEmpty())
            dead = info->normal;
        else if (text.size() == 1 && m_layout->isDeadChar(text.at(0)))
            dead = text.at(0);
    }
    if (!dead.isNull() && expected != dead) {
        m_pendingDead = dead;
        return KeyCheck::Pending;
    }

    QString input = text.normalized(QString::NormalizationForm_C);
    if (input.isEmpty() && !dead.isNull() && expected == dead)
        input = QString(dead);
    if (input.size() != 1)
        return KeyCheck::Ignored;
    QChar typed = input.at(0);
    if (typed.category() == QChar::Other_Control)
        return KeyCheck::Ignored;   // Backspace, Enter, Tab, Esc

    if (!m_pendingDead.isNull()) {
        // Система могла передать букву без объединения со знаком
        const QChar composed = m_layout ? m_layout->compose(m_pendingDead, typed) : QChar();
        if (!composed.isNull())
            typed = composed;
        m_pendingDead = QChar();
    }

    if (!m_startedAt.isValid()) {
        m_startedAt = QDateTime::currentDateTime();
        m_timer.start();
        m_tickTimer.start();
    }

    const bool ok = m_metrics.registerKey(expected, typed);
    emit charChecked(m_position, ok);
    if (ok) {
        ++m_position;
        if (m_position >= m_text.size()) {
            complete();
            return KeyCheck::Correct;
        }
        emit expectedChanged(expectedChar());
    }
    m_metrics.recalculate(elapsedMs());
    emit statsUpdated(m_metrics.cpm(), m_metrics.accuracy());
    return ok ? KeyCheck::Correct : KeyCheck::Wrong;
}

void ExerciseSession::complete()
{
    if (m_state == SessionState::Finished)
        return;
    if (m_timer.isValid()) {
        m_accumulatedMs += m_timer.elapsed();
        m_timer.invalidate();
    }
    m_tickTimer.stop();
    m_state = SessionState::Finished;
    m_metrics.recalculate(elapsedMs());
    emit statsUpdated(m_metrics.cpm(), m_metrics.accuracy());
    emit finished();
}

SessionResult ExerciseSession::finish()
{
    if (m_state != SessionState::Finished) {
        if (m_timer.isValid()) {
            m_accumulatedMs += m_timer.elapsed();
            m_timer.invalidate();
        }
        m_tickTimer.stop();
        m_state = SessionState::Finished;
        m_metrics.recalculate(elapsedMs());
    }
    SessionResult r(m_userId, m_exercise ? m_exercise->id() : 0,
                    m_exercise ? m_exercise->language() : Language::English);
    if (m_startedAt.isValid())
        r.setStartedAt(m_startedAt);
    r.setMetrics(m_metrics, elapsedMs());
    const bool timedOut = m_exercise && m_exercise->timeLimitSec() > 0 && remainingSec() == 0;
    r.setCompleted(m_position == m_text.size() || timedOut);
    if (m_exercise) {
        r.setExerciseTitle(m_exercise->title());
        r.setPassed(m_exercise->isPassed(r));
    }
    return r;
}

QChar ExerciseSession::expectedChar() const
{
    return m_position < m_text.size() ? m_text.at(m_position) : QChar();
}

qint64 ExerciseSession::elapsedMs() const
{
    const qint64 active = m_accumulatedMs + (m_timer.isValid() ? m_timer.elapsed() : 0);
    const int limit = m_exercise ? m_exercise->timeLimitSec() : 0;
    return limit > 0 ? qMin(active, qint64(limit) * 1000) : active;
}

int ExerciseSession::remainingSec() const
{
    const int limit = m_exercise ? m_exercise->timeLimitSec() : 0;
    if (limit <= 0)
        return 0;
    return qMax(0, limit - static_cast<int>(elapsedMs() / 1000));
}

void ExerciseSession::onTick()
{
    if (m_state != SessionState::Running)
        return;
    const qint64 ms = elapsedMs();
    m_metrics.recalculate(ms);
    if (ms - m_lastSampleMs >= 5000) {
        m_metrics.addSpeedSample();
        m_lastSampleMs = ms;
    }
    emit statsUpdated(m_metrics.cpm(), m_metrics.accuracy());
    const int limit = m_exercise ? m_exercise->timeLimitSec() : 0;
    if (limit > 0 && ms >= limit * 1000LL)
        complete();
}
