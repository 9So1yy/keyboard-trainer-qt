#pragma once

#include "Enums.h"
#include "SessionResult.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <memory>

class Exercise;
class KeyboardLayout;

// Одна тренировка: целевой текст, проверка нажатий, отсчёт времени
class ExerciseSession : public QObject
{
    Q_OBJECT

public:
    ExerciseSession(std::shared_ptr<Exercise> ex, const QString& text, const KeyboardLayout* layout,
                    int userId, QObject* parent = nullptr);

    void start();
    void pause();
    void resume();
    KeyCheck processKey(const QString& text, int key, int scanCode);
    SessionResult finish();

    QChar expectedChar() const;
    qint64 elapsedMs() const;
    SessionState state() const { return m_state; }
    const SessionResult& metrics() const { return m_metrics; }
    const QString& text() const { return m_text; }
    int position() const { return m_position; }
    std::shared_ptr<Exercise> exercise() const { return m_exercise; }
    // Оставшееся время спринта, с (0 — без ограничения)
    int remainingSec() const;

signals:
    void charChecked(int pos, bool correct);
    void expectedChanged(QChar ch);
    void statsUpdated(double cpm, double accuracy);
    void finished();

private slots:
    void onTick();

private:
    void complete();
    static QChar deadCharForKey(int key);

    std::shared_ptr<Exercise> m_exercise;
    const KeyboardLayout* m_layout;
    int m_userId;
    QString m_text;
    int m_position = 0;
    SessionState m_state = SessionState::Idle;
    QElapsedTimer m_timer;
    qint64 m_accumulatedMs = 0;
    QTimer m_tickTimer;
    SessionResult m_metrics;
    QDateTime m_startedAt;
    QChar m_pendingDead;
    qint64 m_lastSampleMs = 0;
};
