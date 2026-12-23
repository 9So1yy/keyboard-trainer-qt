#include "KeyboardLayout.h"
#include "Exceptions.h"
#include "RecordFormat.h"

#include <QFile>
#include <QTextStream>
#include <algorithm>

KeyboardLayout::KeyboardLayout() = default;

void KeyboardLayout::loadFromFile(const QString& path)
{
    m_path = path;
    m_code.clear();
    m_name.clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        throw fileError(path, QStringLiteral("Не удалось открыть файл раскладки"));

    QTextStream in(&file);
    m_keys.clear();
    m_deadKeys.clear();
    enum class Section { None, Info, Keys, DeadKeys } section = Section::None;
    int lineNo = 0;
    bool hasLanguage = false;

    while (!in.atEnd()) {
        const QString line = in.readLine();
        ++lineNo;
        if (RecordFormat::isSkipped(line))
            continue;
        const QString t = line.trimmed();
        if (t == QLatin1String("[info]")) { section = Section::Info; continue; }
        if (t == QLatin1String("[keys]")) { section = Section::Keys; continue; }
        if (t == QLatin1String("[deadkeys]")) { section = Section::DeadKeys; continue; }

        switch (section) {
        case Section::Info: {
            const int eq = t.indexOf(QLatin1Char('='));
            if (eq <= 0)
                throw formatError(path, lineNo, QStringLiteral("Ожидалась пара «ключ=значение»"));
            const QString key = t.left(eq).trimmed();
            const QString value = t.mid(eq + 1).trimmed();
            if (key == QLatin1String("code")) {
                m_code = value;
            } else if (key == QLatin1String("name")) {
                m_name = value;
            } else if (key == QLatin1String("language")) {
                try {
                    m_language = Enums::languageFromCode(value);
                } catch (const TrainerException& e) {
                    throw formatError(path, lineNo, e.message());
                }
                hasLanguage = true;
            }
            break;
        }
        case Section::Keys:
            m_keys.push_back(parseKeyLine(line, lineNo));
            if (keyIndex(m_keys.back().scanCode) != int(m_keys.size()) - 1)
                throw formatError(path, lineNo, "Повторяется код клавиши");
            break;
        case Section::DeadKeys: {
            const QStringList f = RecordFormat::split(line);
            if (f.size() < 3 || f[0].size() != 1 || f[1].size() != 1 || f[2].size() != 1)
                throw formatError(path, lineNo,
                                          QStringLiteral("Ожидалась запись «мёртвая клавиша;буква;результат»"));
            m_deadKeys[{f[0].at(0), f[1].at(0)}] = f[2].at(0);
            break;
        }
        case Section::None:
            throw formatError(path, lineNo, QStringLiteral("Строка вне секции"));
        }
    }
    if (!hasLanguage || m_name.isEmpty() || m_code != Enums::languageToCode(m_language) || m_keys.empty())
        throw formatError(path, lineNo, QStringLiteral("В файле нет секции [info] с языком или секции [keys]"));
    buildCharIndex();
}

KeyInfo KeyboardLayout::parseKeyLine(const QString& line, int lineNo) const
{
    const QStringList f = RecordFormat::split(line);
    if (f.size() != 9)
        throw formatError(m_path, lineNo,
                                  QStringLiteral("Описание клавиши должно содержать 9 полей, получено %1").arg(f.size()));
    KeyInfo k;
    bool ok1 = false, ok2 = false, ok3 = false, ok4 = false;
    k.scanCode = f[0].toInt(&ok1);
    k.row = f[1].toInt(&ok2);
    k.x = f[2].toDouble(&ok3);
    k.width = f[3].toDouble(&ok4);
    if (!ok1 || !ok2 || !ok3 || !ok4 || k.row < 0 || k.row > 4 || k.width <= 0 ||
        !qIsFinite(k.width) || !qIsFinite(k.x) || k.x < 0 || k.x + k.width > 15 || k.scanCode <= 0)
        throw formatError(m_path, lineNo, QStringLiteral("Неверные числовые поля клавиши"));
    for (int i = 4; i <= 6; ++i) {
        if (f[i].size() > 1)
            throw formatError(m_path, lineNo,
                                      QStringLiteral("Поле символа должно содержать не более одного знака"));
    }
    k.normal = f[4].isEmpty() ? QChar() : f[4].at(0);
    k.shifted = f[5].isEmpty() ? QChar() : f[5].at(0);
    k.altGr = f[6].isEmpty() ? QChar() : f[6].at(0);
    try {
        k.finger = Enums::fingerFromCode(f[7]);
    } catch (const TrainerException& e) {
        throw formatError(m_path, lineNo, e.message());
    }
    const QString flags = f[8].trimmed();
    k.isHome = flags.contains(QLatin1Char('H'));
    k.isDead = flags.contains(QLatin1Char('D'));
    return k;
}

int KeyboardLayout::keyIndex(int scanCode) const
{
    for (std::size_t i = 0; i < m_keys.size(); ++i) {
        if (m_keys[i].scanCode == scanCode)
            return static_cast<int>(i);
    }
    return -1;
}

void KeyboardLayout::buildCharIndex()
{
    m_charIndex.clear();
    const int lshift = keyIndex(SC_LEFT_SHIFT);
    const int rshift = keyIndex(SC_RIGHT_SHIFT);
    const int altgr = keyIndex(SC_ALTGR);

    auto put = [this](QChar ch, std::vector<int> keys) {
        if (!ch.isNull() && m_charIndex.find(ch) == m_charIndex.end())
            m_charIndex[ch] = std::move(keys);
    };

    // Сначала символы без модификаторов, затем с Shift и AltGr
    for (std::size_t i = 0; i < m_keys.size(); ++i)
        put(m_keys[i].normal, {static_cast<int>(i)});
    for (std::size_t i = 0; i < m_keys.size(); ++i) {
        // Shift нажимается рукой, противоположной руке, нажимающей клавишу
        const int shift = Enums::isLeftHand(m_keys[i].finger) ? rshift : lshift;
        std::vector<int> v{static_cast<int>(i)};
        if (shift >= 0)
            v.push_back(shift);
        put(m_keys[i].shifted, v);
    }
    for (std::size_t i = 0; i < m_keys.size(); ++i) {
        std::vector<int> v{static_cast<int>(i)};
        if (altgr >= 0)
            v.push_back(altgr);
        put(m_keys[i].altGr, v);
    }
    // Составные символы: мёртвая клавиша, затем буква
    for (const auto& [pair, result] : m_deadKeys) {
        auto d = m_charIndex.find(pair.first);
        auto b = m_charIndex.find(pair.second);
        if (d == m_charIndex.end() || b == m_charIndex.end())
            continue;
        std::vector<int> v = d->second;
        for (int k : b->second) {
            if (std::find(v.begin(), v.end(), k) == v.end())
                v.push_back(k);
        }
        put(result, v);
    }
}

const KeyInfo* KeyboardLayout::findKey(int scanCode) const
{
    const int i = keyIndex(scanCode);
    return i >= 0 ? &m_keys[static_cast<std::size_t>(i)] : nullptr;
}

std::vector<int> KeyboardLayout::keysFor(QChar ch) const
{
    auto it = m_charIndex.find(ch);
    return it == m_charIndex.end() ? std::vector<int>() : it->second;
}

bool KeyboardLayout::contains(QChar ch) const
{
    return m_charIndex.find(ch) != m_charIndex.end();
}

Finger KeyboardLayout::fingerFor(QChar ch) const
{
    const std::vector<int> keys = keysFor(ch);
    if (keys.empty())
        throw invalidField(QStringLiteral("char"),
                                  QStringLiteral("Символ «%1» отсутствует в раскладке %2").arg(ch).arg(m_name));
    // Для составного символа палец определяется буквой (последней основной клавишей)
    for (auto it = keys.rbegin(); it != keys.rend(); ++it) {
        const KeyInfo& k = m_keys[static_cast<std::size_t>(*it)];
        if (k.scanCode != SC_LEFT_SHIFT && k.scanCode != SC_RIGHT_SHIFT && k.scanCode != SC_ALTGR)
            return k.finger;
    }
    return m_keys[static_cast<std::size_t>(keys.front())].finger;
}

QChar KeyboardLayout::compose(QChar dead, QChar base) const
{
    auto it = m_deadKeys.find({dead, base});
    return it == m_deadKeys.end() ? QChar() : it->second;
}

bool KeyboardLayout::isDeadChar(QChar ch) const
{
    for (const KeyInfo& k : m_keys) {
        if (k.isDead && (k.normal == ch || k.shifted == ch))
            return true;
    }
    return false;
}
