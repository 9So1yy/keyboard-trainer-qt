#pragma once

#include <QStringList>

// Разбор и формирование строк записей «поле;поле;...» с экранированием «\;», «\\», «\n»
namespace RecordFormat {

inline QStringList split(const QString& line)
{
    QStringList fields;
    QString cur;
    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (c == QLatin1Char('\\') && i + 1 < line.size()) {
            const QChar n = line.at(++i);
            if (n == QLatin1Char('n'))
                cur += QLatin1Char('\n');
            else
                cur += n;   // «\;» и «\\»
        } else if (c == QLatin1Char(';')) {
            fields << cur;
            cur.clear();
        } else {
            cur += c;
        }
    }
    fields << cur;
    return fields;
}

inline QString escape(const QString& value)
{
    QString out;
    out.reserve(value.size());
    for (const QChar c : value) {
        if (c == QLatin1Char('\\'))
            out += QLatin1String("\\\\");
        else if (c == QLatin1Char(';'))
            out += QLatin1String("\\;");
        else if (c == QLatin1Char('\n'))
            out += QLatin1String("\\n");
        else if (c != QLatin1Char('\r'))
            out += c;
    }
    return out;
}

inline QString join(const QStringList& fields)
{
    QStringList escaped;
    escaped.reserve(fields.size());
    for (const QString& f : fields)
        escaped << escape(f);
    return escaped.join(QLatin1Char(';'));
}

// Строка является комментарием или пустой
inline bool isSkipped(const QString& line)
{
    const QString t = line.trimmed();
    return t.isEmpty() || t.startsWith(QLatin1Char('#'));
}

} // namespace RecordFormat
