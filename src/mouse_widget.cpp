#include "mouse_widget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <cmath>

namespace TwoE {

// Точні координати центрів маркерів 1..6 на оригінальному зображенні mouse.png (280×440)
static constexpr std::array<QPointF, 6> BADGE_IMG_COORDS = {
    QPointF(91.0, 127.0),  // 1: Ліва кнопка
    QPointF(194.0, 125.0), // 2: Права кнопка
    QPointF(142.0, 85.0),  // 3: Коліщатко
    QPointF(112.0, 211.0), // 4: Кнопка DPI
    QPointF(28.0, 205.0),  // 5: Вперед
    QPointF(28.0, 269.0)   // 6: Назад
};

MouseWidget::MouseWidget(QWidget* parent)
    : QWidget(parent),
      m_mousePixmap(QStringLiteral(":/assets/mouse.png")) {
    setMouseTracking(true);
    setMinimumSize(270, 430);
    setCursor(Qt::ArrowCursor);

    connect(&m_animTimer, &QTimer::timeout, this, [this]() {
        m_animPhase += 0.04;
        if (m_animPhase > 6.2831853) m_animPhase -= 6.2831853;
        update();
    });
    m_animTimer.start(45);
}

void MouseWidget::setPreviewColors(const QColor& dpiColor, const LedSettings& led) {
    m_dpiColor = dpiColor;
    m_led = led;
    update();
}

void MouseWidget::setSelectedButton(int btnIndex) {
    if (m_selectedBtn != btnIndex) {
        m_selectedBtn = btnIndex;
        update();
    }
}

QRectF MouseWidget::targetImageRect() const {
    if (m_mousePixmap.isNull()) return QRectF(0, 0, width(), height());
    const double padTop = 8.0;
    const double padBottom = 36.0;
    const double availW = std::max(100.0, width() - 16.0);
    const double availH = std::max(160.0, height() - padTop - padBottom);
    const double scale = std::min(availW / m_mousePixmap.width(), availH / m_mousePixmap.height());
    const double w = m_mousePixmap.width() * scale;
    const double h = m_mousePixmap.height() * scale;
    const double x = (width() - w) * 0.5;
    const double y = padTop + (availH - h) * 0.5;
    return QRectF(x, y, w, h);
}

QPointF MouseWidget::badgeWidgetPos(int btnIndex, const QRectF& imgRect) const {
    if (btnIndex >= 0 && btnIndex < 6) {
        const double sx = imgRect.width() / 280.0;
        const double sy = imgRect.height() / 440.0;
        return QPointF(imgRect.left() + BADGE_IMG_COORDS[btnIndex].x() * sx,
                       imgRect.top() + BADGE_IMG_COORDS[btnIndex].y() * sy);
    }
    // Кнопка 7 (нижній перемикач підсвічування)
    return QPointF(imgRect.center().x(), imgRect.bottom() + 16.0);
}

int MouseWidget::hitTestBadge(const QPointF& pos) const {
    const QRectF imgRect = targetImageRect();
    for (int i = 0; i < PHYSICAL_BUTTONS; ++i) {
        QPointF c = badgeWidgetPos(i, imgRect);
        double r = (i == 6) ? 20.0 : 18.0;
        double dx = pos.x() - c.x();
        double dy = pos.y() - c.y();
        if (dx * dx + dy * dy <= r * r) {
            return i;
        }
    }
    return -1;
}

void MouseWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const QRectF imgRect = targetImageRect();

    // Підсвічування-ореол знизу миші відповідно до активного ефекту LED
    if (m_led.effect != LedEffect::Off && m_led.brightness > 0) {
        QColor glowColor = QColor::fromHsv(static_cast<int>((m_animPhase / 6.2831853) * 359.0) % 360, 230, 255);
        double pulse = 1.0;

        if (m_led.effect == LedEffect::Steady) {
            glowColor = m_led.steadyColor;
        } else if (m_led.effect == LedEffect::Breathing) {
            int cnt = std::clamp(m_led.breathingColorCount, 1, 7);
            int idx = static_cast<int>(m_animPhase / (6.2831853 / cnt)) % cnt;
            glowColor = m_led.breathingColors[idx];
            pulse = 0.45 + 0.55 * (0.5 + 0.5 * std::sin(m_animPhase * 2.0));
        } else if (m_led.effect == LedEffect::ColorfulSteady) {
            glowColor = m_led.zoneColors[0];
        } else if (m_led.effect == LedEffect::Flicker) {
            glowColor = (std::sin(m_animPhase * 3.0) >= 0.0) ? m_led.flickerColors[0] : m_led.flickerColors[1];
        }

        int alpha = static_cast<int>((m_led.brightness / 4.0) * 115.0 * pulse);
        QPointF glowCenter(imgRect.center().x(), imgRect.top() + imgRect.height() * 0.80);
        QRadialGradient grad(glowCenter, imgRect.width() * 0.62);
        QColor cCenter = glowColor;
        cCenter.setAlpha(alpha);
        QColor cEdge = glowColor;
        cEdge.setAlpha(0);
        grad.setColorAt(0.0, cCenter);
        grad.setColorAt(1.0, cEdge);
        p.setBrush(grad);
        p.setPen(Qt::NoPen);
        p.drawEllipse(glowCenter, imgRect.width() * 0.58, imgRect.height() * 0.32);
    }

    // Ореол індикатора поточного рівня DPI біля коліщатка
    {
        QPointF wheelCenter(imgRect.left() + imgRect.width() * 0.505,
                            imgRect.top() + imgRect.height() * 0.30);
        QRadialGradient wGrad(wheelCenter, imgRect.width() * 0.18);
        QColor wc = m_dpiColor;
        wc.setAlpha(95);
        QColor we = m_dpiColor;
        we.setAlpha(0);
        wGrad.setColorAt(0.0, wc);
        wGrad.setColorAt(1.0, we);
        p.setBrush(wGrad);
        p.setPen(Qt::NoPen);
        p.drawEllipse(wheelCenter, imgRect.width() * 0.18, imgRect.width() * 0.22);
    }

    // Саме зображення миші
    if (!m_mousePixmap.isNull()) {
        p.drawPixmap(imgRect.toRect(), m_mousePixmap);
    }

    // Інтерактивні маркери 1..6 + нижня кнопка 7
    QFont f = font();
    f.setBold(true);
    f.setPixelSize(12);
    p.setFont(f);

    for (int i = 0; i < PHYSICAL_BUTTONS; ++i) {
        const QPointF c = badgeWidgetPos(i, imgRect);
        const bool hovered = (m_hoveredBtn == i);
        const bool selected = (m_selectedBtn == i);

        if (i < 6) {
            if (hovered || selected) {
                const double r = hovered ? 16.5 : 15.0;
                QColor ring = hovered ? QColor(255, 210, 0) : QColor(230, 0, 18);
                QColor fill = ring;
                fill.setAlpha(65);
                p.setBrush(fill);
                p.setPen(QPen(ring, 2.2));
                p.drawEllipse(c, r, r);
            }
        } else {
            // Кнопка 7 (знизу корпусу — LED перемикач)
            QRectF pill(c.x() - 62, c.y() - 12, 124, 24);
            QColor border = hovered ? QColor(255, 210, 0)
                                    : (selected ? QColor(230, 0, 18) : QColor(90, 95, 108));
            QColor bg = hovered ? QColor(42, 38, 16) : QColor(22, 24, 30);
            p.setBrush(bg);
            p.setPen(QPen(border, 1.5));
            p.drawRoundedRect(pill, 12, 12);

            p.setPen(hovered ? QColor(255, 210, 0) : QColor(210, 214, 222));
            p.drawText(pill, Qt::AlignCenter, QStringLiteral("⑦ Кнопка LED"));
        }
    }
}

void MouseWidget::mouseMoveEvent(QMouseEvent* event) {
    int hit = hitTestBadge(event->position());
    if (hit != m_hoveredBtn) {
        m_hoveredBtn = hit;
        setCursor(hit >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        emit buttonHovered(hit);
        update();
    }
}

void MouseWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        int hit = hitTestBadge(event->position());
        if (hit >= 0) {
            emit buttonClicked(hit);
        }
    }
}

void MouseWidget::leaveEvent(QEvent*) {
    if (m_hoveredBtn != -1) {
        m_hoveredBtn = -1;
        setCursor(Qt::ArrowCursor);
        emit buttonHovered(-1);
        update();
    }
}

} // namespace TwoE
