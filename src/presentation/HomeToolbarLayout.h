#pragma once

#include <QLayout>

// Wraps whole parameter groups without squeezing their labels or controls.
class HomeToolbarLayout final : public QLayout
{
public:
    explicit HomeToolbarLayout(QWidget* parent = nullptr) : QLayout(parent) { setContentsMargins(0, 0, 0, 0); }
    ~HomeToolbarLayout() override { while (auto* item = takeAt(0)) delete item; }
    void addItem(QLayoutItem* item) override { m_items.append(item); invalidate(); }
    int count() const override { return static_cast<int>(m_items.size()); }
    QLayoutItem* itemAt(int i) const override { return m_items.value(i, nullptr); }
    QLayoutItem* takeAt(int i) override { return i >= 0 && i < count() ? m_items.takeAt(i) : nullptr; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override { return arrange(QRect(0, 0, width, 0), false); }
    QSize sizeHint() const override { return minimumSize(); }
    QSize minimumSize() const override
    {
        QSize result(0, 0);
        for (const auto* item : m_items) result = result.expandedTo(item->sizeHint());
        return result;
    }
    void setGeometry(const QRect& rect) override { QLayout::setGeometry(rect); arrange(rect, true); }

private:
    int arrange(const QRect& rect, bool place) const
    {
        constexpr int gap = 8;
        int x = 0, y = 0, rowHeight = 0;
        qsizetype first = 0;
        const auto placeRow = [&](qsizetype end) {
            if (!place) return;
            int left = 0;
            for (auto i = first; i < end; ++i)
            {
                auto* item = m_items.at(i);
                const auto size = item->sizeHint();
                item->setGeometry(QRect(rect.topLeft() + QPoint(left, y + (rowHeight - size.height()) / 2), size));
                left += size.width() + gap;
            }
        };
        for (qsizetype i = 0; i < m_items.size(); ++i)
        {
            const auto size = m_items.at(i)->sizeHint();
            if (x > 0 && x + size.width() > rect.width())
            {
                placeRow(i);
                first = i;
                x = 0;
                y += rowHeight + gap;
                rowHeight = 0;
            }
            x += size.width() + gap;
            rowHeight = qMax(rowHeight, size.height());
        }
        placeRow(m_items.size());
        return y + rowHeight;
    }
    QList<QLayoutItem*> m_items;
};
