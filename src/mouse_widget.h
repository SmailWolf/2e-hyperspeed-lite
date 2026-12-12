#pragma once

#include "protocol.h"

#include <QPixmap>
#include <QPointF>
#include <QTimer>
#include <QWidget>

namespace TwoE {

class MouseWidget : public QWidget {
    Q_OBJECT
public:
    explicit MouseWidget(QWidget* parent = nullptr);

    void setPreviewColors(const QColor& dpiColor, const LedSettings& led);
    void setSelectedButton(int btnIndex); // -1 = none, 0..6

signals:
    void buttonClicked(int btnIndex);
    void buttonHovered(int btnIndex);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    QRectF targetImageRect() const;
    QPointF badgeWidgetPos(int btnIndex, const QRectF& imgRect) const;
    int hitTestBadge(const QPointF& pos) const;

    QPixmap m_mousePixmap;
    QColor m_dpiColor = QColor(255, 255, 0);
    LedSettings m_led;
    int m_hoveredBtn = -1;
    int m_selectedBtn = -1;
    double m_animPhase = 0.0;
    QTimer m_animTimer;
};

} // namespace TwoE
