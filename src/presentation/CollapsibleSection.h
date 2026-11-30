#pragma once
#include <QWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <QKeyEvent>
#include <QPainter>
#include <QPixmap>

// Visibility-only section: content and its selection survive every toggle.
class CollapsibleSection final : public QWidget
{
    class ToggleButton final : public QToolButton
    {
    public:
        using QToolButton::QToolButton;
    protected:
        void keyPressEvent(QKeyEvent* event) override
        {
            if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
            {
                if (!event->isAutoRepeat()) click();
                event->accept();
                return;
            }
            QToolButton::keyPressEvent(event);
        }
    };
public:
    explicit CollapsibleSection(const QString& title, QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(12);
        m_toggle = new ToggleButton(this);
        m_toggle->setText(title);
        m_toggle->setCheckable(true);
        m_toggle->setChecked(false);
        m_toggle->setIconSize(QSize(10, 10));
        m_toggle->setIcon(disclosureIcon(false));
        m_toggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        m_toggle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_toggle->setMinimumHeight(40);
        m_toggle->setAccessibleName(title);
        m_toggle->setToolTip(QStringLiteral("点击或按空格/Enter展开、收起；不重置已有参数或选择"));
        layout->addWidget(m_toggle);
        m_content = new QWidget(this);
        m_content->setVisible(false);
        layout->addWidget(m_content);
        connect(m_toggle, &QToolButton::toggled, this, [this](bool expanded) {
            m_toggle->setIcon(disclosureIcon(expanded));
            m_content->setVisible(expanded);
            updateGeometry();
        });
    }
    void addInlineHeader(QHBoxLayout* row)
    {
        layout()->removeWidget(m_toggle);
        m_toggle->setLayoutDirection(Qt::RightToLeft);
        m_toggle->setMinimumHeight(28);
        row->addWidget(m_toggle);
    }
    void placeToggleIn(QBoxLayout* row, Qt::Alignment alignment)
    {
        layout()->removeWidget(m_toggle);
        row->addWidget(m_toggle, 0, alignment);
    }
    QWidget* content() const { return m_content; }
    QToolButton* toggleButton() const { return m_toggle; }
private:
    static QIcon disclosureIcon(bool expanded)
    {
        const QPolygonF points = expanded
            ? QPolygonF{{1, 3}, {9, 3}, {5, 8}}
            : QPolygonF{{3, 1}, {8, 5}, {3, 9}};
        QPixmap image(20, 20);
        image.setDevicePixelRatio(2);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(70, 86, 107));
        painter.drawPolygon(points);
        painter.end();
        return QIcon(image);
    }

    QToolButton* m_toggle = nullptr;
    QWidget* m_content = nullptr;
};
