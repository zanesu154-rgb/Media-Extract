#pragma once
#include "CollapsibleSection.h"
#include <QLabel>

// Presentation only. The caller still owns format selection and its actions.
class ParsedFormatSection final : public QWidget
{
public:
    explicit ParsedFormatSection(QLabel* summary, QWidget* parent = nullptr, bool inlineSummary = false) : QWidget(parent)
    {
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(12);
        auto* scope = new QLabel(QStringLiteral("下方摘要与展开后的格式表仅对应当前解析的视频，不随待执行列表的高亮变化。"
            "「添加当前精确格式」会新增一条快照，不修改已暂存的项目。"), this);
        scope->setObjectName("mutedText");
        scope->setTextFormat(Qt::PlainText);
        scope->setWordWrap(true);
        summary->setTextFormat(Qt::PlainText);
        summary->setWordWrap(true);
        m_section = new CollapsibleSection(QStringLiteral("当前解析的专业格式"), this);
        if (inlineSummary)
        {
            auto* row = new QHBoxLayout;
            m_section->addInlineHeader(row);
            row->addWidget(summary, 1);
            layout->addLayout(row);
            m_section->toggleButton()->setToolTip(scope->text());
            scope->hide();
        }
        else
        {
            layout->addWidget(scope);
            layout->addWidget(summary);
        }
        layout->addWidget(m_section);
    }

    QWidget* content() const { return m_section->content(); }
    QToolButton* toggleButton() const { return m_section->toggleButton(); }

private:
    CollapsibleSection* m_section = nullptr;
};
