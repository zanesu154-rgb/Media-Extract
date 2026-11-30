#pragma once
#include <QPlainTextEdit>
#include <QKeyEvent>
#include <functional>

// Plain Enter inserts a newline. Ctrl+Enter requests single-link inspection.
class UrlInputEdit final : public QPlainTextEdit
{
public:
    explicit UrlInputEdit(QWidget* parent = nullptr) : QPlainTextEdit(parent)
    {
        setObjectName("urlInputEdit");
        setFixedHeight(112);
        setTabChangesFocus(true);
        setPlaceholderText(QStringLiteral("每行一个视频链接；单链接可解析，多个链接请点“添加待执行”"));
        setAccessibleName(QStringLiteral("视频链接（每行一个）"));
        setToolTip(QStringLiteral("Enter换行；Ctrl+Enter解析一个链接；添加待执行后另行确认开始"));
    }
    QString text() const { return toPlainText(); }
    std::function<void()> inspectRequested;
protected:
    void keyPressEvent(QKeyEvent* event) override
    {
        if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) &&
            event->modifiers() == Qt::ControlModifier)
        {
            if (isEnabled() && hasFocus() && !event->isAutoRepeat() && inspectRequested) inspectRequested();
            event->accept();
            return;
        }
        QPlainTextEdit::keyPressEvent(event);
    }
};
