#pragma once

#include "Enums.h"

#include <QChar>
#include <QString>
#include <map>
#include <utility>
#include <vector>

// Описание одной клавиши раскладки
struct KeyInfo
{
    int scanCode = 0;
    int row = 0;
    double x = 0.0;
    double width = 1.0;
    QChar normal;
    QChar shifted;
    QChar altGr;
    Finger finger = Finger::LeftIndex;
    bool isDead = false;
    bool isHome = false;

    QChar charFor(bool shift, bool altGrPressed) const
    {
        if (altGrPressed)
            return altGr;
        return shift ? shifted : normal;
    }
};

// Раскладка клавиатуры, загружаемая из файла каталога layouts
class KeyboardLayout
{
public:
    // Скан-коды служебных клавиш (набор 1, как в QKeyEvent::nativeScanCode в Windows)
    static constexpr int SC_LEFT_SHIFT = 42;
    static constexpr int SC_RIGHT_SHIFT = 54;
    static constexpr int SC_ALTGR = 312;

    KeyboardLayout();

    void loadFromFile(const QString& path);

    const KeyInfo* findKey(int scanCode) const;
    // Индексы клавиш (в keys()), которые нужно нажать для ввода символа
    std::vector<int> keysFor(QChar ch) const;
    bool contains(QChar ch) const;
    Finger fingerFor(QChar ch) const;
    QChar compose(QChar dead, QChar base) const;
    bool isDeadChar(QChar ch) const;
    const std::vector<KeyInfo>& keys() const { return m_keys; }

    QString code() const { return m_code; }
    QString name() const { return m_name; }
    Language language() const { return m_language; }

private:
    KeyInfo parseKeyLine(const QString& line, int lineNo) const;
    void buildCharIndex();
    int keyIndex(int scanCode) const;

    QString m_code;
    QString m_name;
    Language m_language = Language::English;
    std::vector<KeyInfo> m_keys;
    std::map<QChar, std::vector<int>> m_charIndex;
    std::map<std::pair<QChar, QChar>, QChar> m_deadKeys;
    QString m_path;
};
