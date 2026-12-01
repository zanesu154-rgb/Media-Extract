#pragma once
#include <QPlainTextEdit>

class UrlInputEdit final : public QPlainTextEdit
{
public:
    explicit UrlInputEdit(QWidget* parent = nullptr) : QPlainTextEdit(parent)
    {
        setObjectName("urlInputEdit");
        setMinimumHeight(112);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setTabChangesFocus(true);
        setPlaceholderText(QStringLiteral("每行一个视频链接"));
        setAccessibleName(QStringLiteral("视频链接（每行一个）"));
    }
    QString text() const { return toPlainText(); }
};
