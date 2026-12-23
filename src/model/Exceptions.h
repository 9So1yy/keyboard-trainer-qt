#pragma once
#include <QString>
#include <stdexcept>

// У ошибки есть пояснение, а при чтении файла ещё и место сбоя.
class TrainerException : public std::runtime_error
{
public:
    explicit TrainerException(const QString& message, QString path = {}, int line = 0)
        : std::runtime_error(message.toStdString()), m_path(path), m_line(line) {}

    QString message() const { return QString::fromUtf8(what()); }
    QString path() const { return m_path; }
    int line() const { return m_line; }

private:
    QString m_path;
    int m_line;
};

inline TrainerException fileError(const QString& path, const QString& message)
{
    return TrainerException(message, path);
}

inline TrainerException formatError(const QString& path, int line, const QString& message)
{
    return TrainerException(message, path, line);
}

inline TrainerException invalidField(const QString& field, const QString& message)
{
    return TrainerException(field + " — " + message);
}
