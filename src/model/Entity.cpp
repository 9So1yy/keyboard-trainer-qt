#include "Entity.h"
#include "Exceptions.h"

int Entity::parseInt(const QString& value, const QString& field)
{
    bool ok = false;
    const int v = value.trimmed().toInt(&ok);
    if (!ok)
        throw invalidField(field, QStringLiteral("Поле %1: ожидалось целое число, получено «%2»")
                                             .arg(field, value));
    return v;
}

qint64 Entity::parseInt64(const QString& value, const QString& field)
{
    bool ok = false;
    const qint64 v = value.trimmed().toLongLong(&ok);
    if (!ok)
        throw invalidField(field, QStringLiteral("Поле %1: ожидалось целое число, получено «%2»")
                                             .arg(field, value));
    return v;
}

double Entity::parseDouble(const QString& value, const QString& field)
{
    bool ok = false;
    const double v = value.trimmed().toDouble(&ok);
    if (!ok || !qIsFinite(v))
        throw invalidField(field, QStringLiteral("Поле %1: ожидалось число, получено «%2»")
                                             .arg(field, value));
    return v;
}

void Entity::requireFields(const QStringList& fields, int count)
{
    if (fields.size() < count)
        throw invalidField(QStringLiteral("fields"),
                                  QStringLiteral("Недостаточно полей: ожидалось %1, получено %2")
                                      .arg(count).arg(fields.size()));
}
