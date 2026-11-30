#pragma once

#include <QComboBox>
#include <QPainter>
#include <QStyleOptionComboBox>

class HomeParameterCombo final : public QComboBox
{
protected:
    void paintEvent(QPaintEvent* event) override
    {
        QComboBox::paintEvent(event);
        QStyleOptionComboBox option;
        initStyleOption(&option);
        const auto arrow = style()->subControlRect(QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxArrow, this);
        const auto center = arrow.center();
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::ButtonText));
        painter.drawPolygon(QPolygon{center + QPoint(-3, -1), center + QPoint(3, -1), center + QPoint(0, 3)});
    }
};
