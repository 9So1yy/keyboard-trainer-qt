#include "VirtualKeyboardWidget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>

namespace {
const int kColumns = 15;
const int kRows = 5;

QString specialLabel(int scanCode)
{
    switch (scanCode) {
    case 14:  return QStringLiteral("Back");
    case 15:  return QStringLiteral("Tab");
    case 28:  return QStringLiteral("Enter");
    case 29:  return QStringLiteral("Ctrl");
    case 42:
    case 54:  return QStringLiteral("Shift");
    case 56:  return QStringLiteral("Alt");
    case 57:  return QStringLiteral("Пробел");
    case 58:  return QStringLiteral("Caps");
    case 285: return QStringLiteral("Ctrl");
    case 312: return QStringLiteral("AltGr");
    default:  return QString();
    }
}
}

VirtualKeyboardWidget::VirtualKeyboardWidget(QWidget* parent)
    : QWidget(parent)
{
    // Симметричные цвета: мизинцы, безымянные, средние, указательные, большие пальцы
    const QColor pinky("#f4dce3"), ring("#fae5d1"), middle("#dce8ff"),
        index("#c4eee4"), thumb("#dfe5f0");
    m_fingerColors = {pinky, ring, middle, index, thumb, index, middle, ring, pinky};
    m_flashTimer.setSingleShot(true);
    m_flashTimer.setInterval(180);
    connect(&m_flashTimer, &QTimer::timeout, this, [this] {
        m_pressedScanCode = -1;
        update();
    });
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void VirtualKeyboardWidget::setKeyboardLayout(const KeyboardLayout* layout)
{
    m_layout = layout;
    m_shift = m_altGr = false;
    m_expected.clear();
    m_pressedScanCode = -1;
    update();
}

void VirtualKeyboardWidget::highlightNext(QChar ch)
{
    if (ch.isNull()) m_shift = m_altGr = false;
    m_expected = (m_layout && !ch.isNull()) ? m_layout->keysFor(ch) : std::vector<int>();
    update();
}

void VirtualKeyboardWidget::flashKey(int scanCode, bool correct)
{
    m_pressedScanCode = scanCode;
    m_lastCorrect = correct;
    m_flashTimer.start();
    update();
}

void VirtualKeyboardWidget::setShowFingerZones(bool on)
{
    m_showFingerZones = on;
    update();
}

QSize VirtualKeyboardWidget::sizeHint() const
{
    return QSize(kColumns * 46, kRows * 46 + 26);
}

QSize VirtualKeyboardWidget::minimumSizeHint() const
{
    return QSize(kColumns * 26, kRows * 26 + 26);
}

double VirtualKeyboardWidget::unit() const
{
    return std::min((width() - 8.0) / kColumns, (height() - 30.0) / kRows);
}

QRectF VirtualKeyboardWidget::keyRect(const KeyInfo& key) const
{
    const double u = unit();
    const double left = (width() - u * kColumns) / 2.0;
    return QRectF(left + key.x * u, 4 + key.row * u, key.width * u, u).adjusted(2, 2, -2, -2);
}

QColor VirtualKeyboardWidget::keyColor(const KeyInfo& key) const
{
    if (key.scanCode == m_pressedScanCode)
        return m_lastCorrect ? QColor(0x4C, 0xC0, 0x5A) : QColor(0xE5, 0x4B, 0x4B);
    if (!m_showFingerZones || key.normal.isNull())
        return QColor(0xEC, 0xEE, 0xF1);
    return m_fingerColors[static_cast<std::size_t>(key.finger)];
}

void VirtualKeyboardWidget::mousePressEvent(QMouseEvent* event)
{
    if (!m_layout || event->button() != Qt::LeftButton)
        return;
    for (const KeyInfo& key : m_layout->keys()) {
        if (!keyRect(key).contains(event->position()))
            continue;
        const int sc = key.scanCode;
        if (sc == KeyboardLayout::SC_LEFT_SHIFT || sc == KeyboardLayout::SC_RIGHT_SHIFT) {
            m_shift = !m_shift;
            m_altGr = false;
        } else if (sc == KeyboardLayout::SC_ALTGR) {
            m_altGr = !m_altGr;
            m_shift = false;
        } else {
            const QChar ch = key.charFor(m_shift, m_altGr);
            m_shift = m_altGr = false;
            if (sc == 14)
                emit keyClicked({}, Qt::Key_Backspace, sc);
            else if (!ch.isNull())
                emit keyClicked(QString(ch), 0, sc);
        }
        update();
        break;
    }
}

void VirtualKeyboardWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const auto bg=palette().color(QPalette::Window);
    const auto fg=palette().color(QPalette::WindowText);
    p.fillRect(rect(), bg);
    if (!m_layout) {
        p.setPen(Qt::gray);
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("Раскладка не загружена"));
        return;
    }

    const double u = unit();
    QFont mainFont = font();
    mainFont.setPixelSize(std::max(9, static_cast<int>(u * 0.36)));
    QFont smallFont = font();
    smallFont.setPixelSize(std::max(8, static_cast<int>(u * 0.24)));

    const auto& keys = m_layout->keys();
    for (std::size_t i = 0; i < keys.size(); ++i) {
        const KeyInfo& k = keys[i];
        const QRectF r = keyRect(k);
        const bool expected = std::find(m_expected.begin(), m_expected.end(), static_cast<int>(i)) != m_expected.end();

        const bool held = (m_shift && (k.scanCode == 42 || k.scanCode == 54)) ||
                          (m_altGr && k.scanCode == 312);
        const bool bright = expected || held;
        QColor fill = keyColor(k);
        if(k.scanCode!=m_pressedScanCode){
            double tone=m_showFingerZones?.30:.06;
            if(bg.lightness()<128)tone*=.46;
            fill=QColor::fromRgbF(bg.redF()*(1-tone)+fill.redF()*tone,bg.greenF()*(1-tone)+fill.greenF()*tone,bg.blueF()*(1-tone)+fill.blueF()*tone);
        }
        if (bright && k.scanCode != m_pressedScanCode)
            fill = held ? QColor("#94464a") : fg;
        p.setPen(QPen(bright ? fg : k.isHome ? QColor("#948e85") : QColor(127,120,112,45),
                      bright || k.isHome ? 1.6 : 1.0, k.isDead ? Qt::DashLine : Qt::SolidLine));
        p.setBrush(fill);
        p.drawRoundedRect(r, 2, 2);

        // Тактильные выступы на клавишах указательных пальцев основного ряда
        if (k.isHome && (k.finger == Finger::LeftIndex || k.finger == Finger::RightIndex)) {
            p.setPen(QPen(QColor(0x40, 0x40, 0x40), 2));
            p.drawLine(QPointF(r.center().x() - u * 0.15, r.bottom() - u * 0.14),
                       QPointF(r.center().x() + u * 0.15, r.bottom() - u * 0.14));
        }

        p.setPen(held ? QColor(Qt::white) : bright ? bg : fg);
        const QString special = specialLabel(k.scanCode);
        if (!special.isEmpty()) {
            p.setFont(smallFont);
            p.drawText(r, Qt::AlignCenter, special);
            continue;
        }
        if (k.normal.isNull())
            continue;
        const bool letter = k.normal.isLetter() && k.shifted == k.normal.toUpper();
        if (letter) {
            p.setFont(mainFont);
            p.drawText(r, Qt::AlignCenter, QString(m_shift ? k.shifted : k.normal));
        } else {
            const QRectF inner = r.adjusted(u * 0.12, u * 0.04, -u * 0.12, -u * 0.04);
            p.setFont(smallFont);
            if (!k.shifted.isNull())
                p.drawText(inner, Qt::AlignLeft | Qt::AlignTop, QString(k.shifted));
            p.setFont(mainFont);
            p.drawText(inner, Qt::AlignLeft | Qt::AlignBottom, QString(k.normal));
        }
        if (!k.altGr.isNull()) {
            p.setFont(smallFont);
            p.setPen(bright ? bg : fg);
            p.drawText(r.adjusted(0, 0, -u * 0.1, -u * 0.04), Qt::AlignRight | Qt::AlignBottom, QString(k.altGr));
        }
    }

    // Подпись: какой палец нажимает ожидаемую клавишу
    QString hint = QStringLiteral("Раскладка %1").arg(m_layout->name());
    if (!m_expected.empty()) {
        for (int idx : m_expected) {
            const KeyInfo& k = keys[static_cast<std::size_t>(idx)];
            if ((specialLabel(k.scanCode).isEmpty() || k.scanCode == 57) && !k.isDead) {
                hint += QStringLiteral("   •   %1").arg(Enums::fingerName(k.finger));
                break;
            }
        }
    }
    if (m_shift) hint += "   •   Shift";
    if (m_altGr) hint += "   •   AltGr";
    smallFont.setPixelSize(14);
    p.setFont(smallFont);
    p.setPen(fg);
    p.drawText(QRectF(0, 4 + u * kRows, width(), 24), Qt::AlignCenter, hint);
}

