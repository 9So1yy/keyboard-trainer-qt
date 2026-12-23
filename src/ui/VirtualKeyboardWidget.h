#pragma once

#include "KeyboardLayout.h"

#include <QColor>
#include <QTimer>
#include <QWidget>
#include <array>
#include <vector>

// Экранная клавиатура с цветовыми зонами пальцев
class VirtualKeyboardWidget : public QWidget
{
    Q_OBJECT

public:
    explicit VirtualKeyboardWidget(QWidget* parent = nullptr);

    void setKeyboardLayout(const KeyboardLayout* layout);
    void highlightNext(QChar ch);
    void flashKey(int scanCode, bool correct);
    void setShowFingerZones(bool on);
    bool showFingerZones() const { return m_showFingerZones; }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void keyClicked(const QString& text, int key, int scanCode);

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    QRectF keyRect(const KeyInfo& key) const;
    QColor keyColor(const KeyInfo& key) const;
    double unit() const;

    const KeyboardLayout* m_layout = nullptr;
    std::vector<int> m_expected;
    int m_pressedScanCode = -1;
    bool m_lastCorrect = true;
    bool m_showFingerZones = true;
    std::array<QColor, 9> m_fingerColors;
    QTimer m_flashTimer;
    bool m_shift = false;
    bool m_altGr = false;
};
