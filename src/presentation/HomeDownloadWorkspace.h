#pragma once
#include <QWidget>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QResizeEvent>

class HomeSetupRow final : public QWidget
{
public:
    HomeSetupRow(QWidget* input, QWidget* options, QWidget* parent = nullptr, int wideThreshold = 960)
        : QWidget(parent), m_wideThreshold(wideThreshold)
    {
        m_layout = new QBoxLayout(QBoxLayout::TopToBottom, this);
        m_layout->setContentsMargins(0, 0, 0, 0);
        m_layout->setSpacing(10);
        m_layout->addWidget(input, 0, Qt::AlignTop);
        m_layout->addWidget(options, 0, Qt::AlignTop);
    }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QWidget::resizeEvent(event);
        const auto direction = event->size().width() >= m_wideThreshold ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
        if (m_layout->direction() == direction) return;
        m_layout->setDirection(direction);
        const bool wide = direction == QBoxLayout::LeftToRight;
        m_layout->setStretch(0, wide ? 11 : 0);
        m_layout->setStretch(1, wide ? 10 : 0);
        updateGeometry();
    }

private:
    QBoxLayout* m_layout;
    const int m_wideThreshold;
};

// Home-only layout: reuse the caller's actual controls without changing their state.
class HomeDownloadWorkspace final : public QWidget
{
public:
    HomeDownloadWorkspace(QWidget* content, QWidget* controls, QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        scroll = new QScrollArea(this);
        scroll->setObjectName("homeScrollArea");
        scroll->setWidget(content);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        layout->addWidget(scroll, 1);
        controls->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        layout->addWidget(controls);
    }
    // Keep the task block viewport-sized. Optional content below it increases
    // scrollable length rather than taking height away from the task list.
    void keepTaskBlockHeight(QWidget* block, int lowerSpace)
    {
        m_taskBlock = block;
        m_taskBlock->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_lowerSpace = lowerSpace;
        scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
        scroll->viewport()->installEventFilter(this);
        block->installEventFilter(this);
        updateTaskHeight();
    }
    QScrollArea* scroll = nullptr;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (m_taskBlock && ((watched == scroll->viewport() && event->type() == QEvent::Resize) ||
            (watched == m_taskBlock && event->type() == QEvent::LayoutRequest))) updateTaskHeight();
        return QWidget::eventFilter(watched, event);
    }

private:
    void updateTaskHeight()
    {
        const auto* layout = m_taskBlock->layout();
        const int width = m_taskBlock->width();
        const int required = layout && width > 0 && layout->hasHeightForWidth()
            ? qMax(layout->totalMinimumSize().height(), layout->minimumHeightForWidth(width))
            : m_taskBlock->minimumSizeHint().height();
        m_taskBlock->setFixedHeight(qMax(required, scroll->viewport()->height() - m_lowerSpace));
    }
    QWidget* m_taskBlock = nullptr;
    int m_lowerSpace = 0;
};
