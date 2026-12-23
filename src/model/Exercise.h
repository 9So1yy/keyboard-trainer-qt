#pragma once

#include "Entity.h"
#include "Enums.h"

#include "Dictionary.h"
class SessionResult;

// Абстрактное тренировочное упражнение
class Exercise : public Entity
{
public:
    static constexpr int BASE_FIELDS = 6;
    static constexpr int MAX_TEXT_LENGTH = 5000;

    Exercise();

    virtual ExerciseType type() const = 0;
    QString typeName() const;

    // Формирует целевой текст тренировки; dict может быть nullptr
    virtual QString generateText(const Dictionary* dict) const = 0;
    virtual int timeLimitSec() const { return 0; }
    virtual bool isPassed(const SessionResult& r) const;

    QStringList toRecord() const override;
    void fromRecord(const QStringList& fields) override;
    Exercise* clone() const override = 0;
    void validate() const override;

    // Краткое описание параметров для интерфейса
    virtual QString details() const { return QString(); }

    QString title() const { return m_title; }
    void setTitle(const QString& title) { m_title = title; }
    Language language() const { return m_language; }
    void setLanguage(Language lang) { m_language = lang; }
    int level() const { return m_level; }
    void setLevel(int level) { m_level = level; }
    int authorId() const { return m_authorId; }
    void setAuthorId(int id) { m_authorId = id; }

protected:
    QString m_title;
    Language m_language = Language::Russian;
    int m_level = 1;
    int m_authorId = 0;
};
