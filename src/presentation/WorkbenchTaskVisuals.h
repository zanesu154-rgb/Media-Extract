#pragma once

#include <QAbstractItemView>
#include <QApplication>
#include <QFrame>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QVBoxLayout>
#include <QStyleOptionHeader>
#include <functional>
#include <utility>

namespace WorkbenchTaskVisuals
{
    // Relative card widths from the reference drawing (870 and 402 px).
    inline constexpr int ListStretch = 145;
    inline constexpr int DetailStretch = 67;
    inline constexpr int CardGap = 16;

    struct Cell
    {
        QString title;
        QString meta;
        QColor color;
        int progress = -1;
        QColor dot;
    };

    class RowDelegate final : public QStyledItemDelegate
    {
    public:
        using Presentation = std::function<Cell(const QModelIndex&)>;

        RowDelegate(QAbstractItemView* view, int accentColumn, Presentation presentation)
            : QStyledItemDelegate(view), m_accentColumn(accentColumn), m_presentation(std::move(presentation)) {}

        void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
        {
            const auto cell = m_presentation(index);
            const bool selected = option.state.testFlag(QStyle::State_Selected);
            const bool enabled = option.state.testFlag(QStyle::State_Enabled);
            QStyleOptionViewItem decorated(option);
            initStyleOption(&decorated, index);
            const auto* style = option.widget ? option.widget->style() : QApplication::style();

            painter->save();
            painter->setClipRect(option.rect, Qt::IntersectClip);
            painter->fillRect(option.rect, selected ? QColor("#eef4ff") : QColor(Qt::white));
            if (decorated.features.testFlag(QStyleOptionViewItem::HasCheckIndicator))
            {
                QStyleOptionButton indicator;
                indicator.rect = checkRect(decorated, style);
                if (enabled) indicator.state |= QStyle::State_Enabled;
                indicator.state |= decorated.checkState == Qt::Checked ? QStyle::State_On : QStyle::State_Off;
                style->drawPrimitive(QStyle::PE_IndicatorItemViewItemCheck, &indicator, painter, option.widget);
            }
            if (!cell.title.isEmpty())
            {
                if (cell.dot.isValid())
                {
                    painter->setPen(Qt::NoPen);
                    painter->setBrush(cell.dot);
                    painter->drawEllipse(QPoint(option.rect.left() + 19, option.rect.center().y()), 4, 4);
                }
                const QRect textRect = option.rect.adjusted(cell.dot.isValid() ? 31 : 16, 0, -16, 0);
                if (!textRect.isEmpty())
                {
                    QFont font = option.font;
                    font.setPixelSize(14);
                    font.setBold(!cell.meta.isEmpty());
                    painter->setFont(font);
                    painter->setPen(!enabled ? QColor("#5d6e83") : cell.color.isValid() ? cell.color
                        : selected && !cell.meta.isEmpty() ? QColor("#185abc") : QColor("#27374e"));
                    const auto drawLine = [painter, textRect](const QString& text, int y, int height) {
                        const auto elided = painter->fontMetrics().elidedText(text, Qt::ElideRight, textRect.width());
                        painter->drawText(QRect(textRect.x(), y, textRect.width(), height), Qt::AlignLeft | Qt::AlignVCenter, elided);
                    };
                    if (cell.progress >= 0)
                    {
                        drawLine(cell.title, textRect.top() + 14, 23);
                        const auto width = qMin(textRect.width(), 243);
                        const QRect bar(textRect.left(), textRect.top() + 44, width, 4);
                        painter->setPen(Qt::NoPen);
                        painter->setBrush(QColor("#dce7fc"));
                        painter->drawRoundedRect(bar, 2, 2);
                        painter->setBrush(QColor("#2563eb"));
                        if (cell.progress > 0)
                            painter->drawRoundedRect(QRect(bar.topLeft(), QSize(width * cell.progress / 100, 4)), 2, 2);
                    }
                    else if (cell.meta.isEmpty())
                        drawLine(cell.title, textRect.top(), textRect.height());
                    else
                    {
                        drawLine(cell.title, textRect.top() + 14, 23);
                        font.setPixelSize(12);
                        font.setBold(false);
                        painter->setFont(font);
                        painter->setPen(QColor("#5d6e83"));
                        drawLine(cell.meta, textRect.top() + 38, 21);
                    }
                }
            }
            painter->fillRect(QRect(option.rect.left(), option.rect.bottom(), option.rect.width(), 1), QColor("#e5ebf3"));
            if (selected && index.column() == m_accentColumn)
                painter->fillRect(QRect(option.rect.topLeft(), QSize(3, option.rect.height())), QColor("#2563eb"));
            painter->restore();
        }

        bool editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option,
            const QModelIndex& index) override
        {
            const auto type = event->type();
            if (!index.flags().testFlag(Qt::ItemIsUserCheckable) ||
                (type != QEvent::MouseButtonPress && type != QEvent::MouseButtonRelease && type != QEvent::MouseButtonDblClick))
                return QStyledItemDelegate::editorEvent(event, model, option, index);
            const auto* mouse = static_cast<QMouseEvent*>(event);
            const auto* style = option.widget ? option.widget->style() : QApplication::style();
            if (!option.state.testFlag(QStyle::State_Enabled) || mouse->button() != Qt::LeftButton ||
                !checkRect(option, style).contains(mouse->position().toPoint())) return false;
            if (type == QEvent::MouseButtonRelease)
                return model->setData(index, index.data(Qt::CheckStateRole).toInt() == Qt::Checked
                    ? Qt::Unchecked : Qt::Checked, Qt::CheckStateRole);
            return true;
        }

    private:
        static QRect checkRect(const QStyleOptionViewItem& option, const QStyle* style)
        {
            return QStyle::alignedRect(option.direction, Qt::AlignCenter,
                QSize(style->pixelMetric(QStyle::PM_IndicatorWidth, &option, option.widget),
                    style->pixelMetric(QStyle::PM_IndicatorHeight, &option, option.widget)), option.rect);
        }
        const int m_accentColumn;
        const Presentation m_presentation;
    };

    class Header final : public QHeaderView
    {
    public:
        Header(QWidget* parent, QHash<int, QString> labels)
            : QHeaderView(Qt::Horizontal, parent), m_labels(std::move(labels)) {}

    protected:
        void initStyleOptionForIndex(QStyleOptionHeader* option, int logicalIndex) const override
        {
            QHeaderView::initStyleOptionForIndex(option, logicalIndex);
            const auto label = m_labels.constFind(logicalIndex);
            if (label != m_labels.cend()) option->text = *label;
        }

    private:
        const QHash<int, QString> m_labels;
    };

    inline void styleTable(QAbstractItemView* table, QHeaderView* header, QHeaderView* rows)
    {
        table->setFrameShape(QFrame::NoFrame);
        table->setStyleSheet(QStringLiteral(
            "QAbstractItemView { background: white; border: 0; selection-background-color: #eef4ff; selection-color: #27374e; }"
            "QHeaderView { background: #f8fafd; }"
            "QHeaderView::section { background: #f8fafd; color: #53657d; border: 0; border-bottom: 1px solid #e5ebf3;"
            " padding: 0 16px; font-size: 12px; font-weight: 600; }"));
        header->setFixedHeight(39);
        header->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        rows->setSectionResizeMode(QHeaderView::Fixed);
        rows->setDefaultSectionSize(74);
    }

    inline void styleCard(QWidget* card)
    {
        card->setAttribute(Qt::WA_StyledBackground);
        card->setStyleSheet(QStringLiteral("QWidget#%1 { background: white; border: 1px solid #e2e9f3; border-radius: 10px; }")
            .arg(card->objectName()));
    }

    inline QLabel* addEmptyHint(QAbstractItemView* table, const char* name)
    {
        auto* hint = new QLabel(table->viewport());
        hint->setObjectName(QString::fromLatin1(name));
        hint->setTextFormat(Qt::PlainText);
        hint->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
        hint->setWordWrap(true);
        hint->setAttribute(Qt::WA_TransparentForMouseEvents);
        hint->setStyleSheet(QStringLiteral("color: #5d6e83; background: transparent; font-size: 14px;"));
        auto* layout = new QVBoxLayout(table->viewport());
        layout->setSizeConstraint(QLayout::SetNoConstraint);
        layout->setContentsMargins(20, 36, 20, 12);
        layout->addWidget(hint);
        return hint;
    }

    struct DetailLead
    {
        QLabel* title = nullptr;
        QLabel* meta = nullptr;

        void set(const QString& heading, const QString& description) const
        {
            title->setText(heading);
            meta->setText(description);
            meta->setVisible(!description.isEmpty());
        }
    };

    inline DetailLead addDetailLead(QVBoxLayout* layout, int index)
    {
        const auto addLabel = [layout, &index](const QString& style) {
            auto* label = new QLabel;
            label->setTextFormat(Qt::PlainText);
            label->setWordWrap(true);
            label->setStyleSheet(style);
            layout->insertWidget(index++, label);
            return label;
        };
        DetailLead lead{addLabel(QStringLiteral("color: #27374e; font-size: 18px; font-weight: 700;")),
            addLabel(QStringLiteral("color: #5d6e83; font-size: 12px;"))};
        auto* divider = new QFrame;
        divider->setFixedHeight(1);
        divider->setStyleSheet(QStringLiteral("background: #e5ebf3; border: none;"));
        layout->insertWidget(index, divider);
        return lead;
    }
}
