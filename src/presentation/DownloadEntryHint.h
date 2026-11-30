#pragma once
#include <QLabel>

// Shared by the production fixed bar and its offline preview; no state or callbacks.
inline QLabel* createDirectDownloadHint(QWidget* parent = nullptr)
{
    auto* hint = new QLabel(QStringLiteral("「开始下载」仅处理当前解析选择；不处理待执行列表。"), parent);
    hint->setObjectName("mutedText");
    hint->setTextFormat(Qt::PlainText);
    hint->setWordWrap(true);
    return hint;
}
