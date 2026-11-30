#pragma once

#include <QLabel>
#include <QPainter>

// Keep the full text available to accessibility and tooltips, even at narrow widths.
class HomeElidedLabel final : public QLabel
{
public:
    explicit HomeElidedLabel(const QString& text) : QLabel(text)
    {
        setTextFormat(Qt::PlainText);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setPen(palette().color(foregroundRole()));
        painter.drawText(contentsRect(), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
            fontMetrics().elidedText(text(), Qt::ElideRight, contentsRect().width()));
    }
};
