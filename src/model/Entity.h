#pragma once

#include <QStringList>

// Абстрактная сущность, сохраняемая в файле данных одной записью
class Entity
{
public:
    explicit Entity(int id = 0) : m_id(id) {}
    virtual ~Entity() = default;

    int id() const { return m_id; }
    void setId(int id) { m_id = id; }

    virtual QStringList toRecord() const = 0;
    virtual void fromRecord(const QStringList& fields) = 0;
    virtual Entity* clone() const = 0;
    virtual void validate() const {}

protected:
    // Вспомогательные методы разбора полей; при ошибке — TrainerException
    static int parseInt(const QString& value, const QString& field);
    static qint64 parseInt64(const QString& value, const QString& field);
    static double parseDouble(const QString& value, const QString& field);
    static void requireFields(const QStringList& fields, int count);

    int m_id;
};
