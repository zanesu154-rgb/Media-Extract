#pragma once
#include "CollapsibleSection.h"
#include <QFrame>
#include <QLabel>
#include <QVBoxLayout>

// Presentation only: the caller keeps the original panels and their data paths.
class HomeProjectSection final : public QFrame
{
public:
    HomeProjectSection(QWidget* pending, QWidget* execution, QWidget* parent = nullptr, bool collapsibleExecution = false, QLabel* summary = nullptr)
        : QFrame(parent)
    {
        setObjectName("contentCard");
        setFrameShape(QFrame::NoFrame);
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(collapsibleExecution ? 0 : 12, collapsibleExecution ? 0 : 8,
            collapsibleExecution ? 0 : 12, collapsibleExecution ? 0 : 8);
        layout->setSpacing(collapsibleExecution ? 4 : 6);
        setAccessibleName(QStringLiteral("项目工作区"));
        if (!collapsibleExecution)
            layout->addWidget(label(QStringLiteral("项目工作区"), "sectionTitle"));
        if (!collapsibleExecution)
            layout->addWidget(label(QStringLiteral("待执行链接"), "sectionTitle"));
        else
            setObjectName("homeProjectSection");
        layout->addWidget(pending);
        auto* divider = new QFrame(this);
        divider->setFrameShape(QFrame::HLine);
        divider->setFrameShadow(QFrame::Plain);
        layout->addWidget(divider);
        if (collapsibleExecution)
        {
            divider->setFixedHeight(1);
            divider->setStyleSheet(QStringLiteral("background: #DFE6EF; border: none;"));
        }
        if (collapsibleExecution)
        {
            auto* overview = new CollapsibleSection(QStringLiteral("当前输入项目（执行概览）"), this);
            auto* body = new QVBoxLayout(overview->content());
            body->setContentsMargins(0, 0, 0, 0);
            body->addWidget(execution);
            auto* row = new QHBoxLayout;
            overview->addInlineHeader(row);
            if (summary) row->addWidget(summary, 1);
            else row->addStretch();
            layout->addLayout(row);
            layout->addWidget(overview);
        }
        else
        {
            layout->addWidget(label(QStringLiteral("当前输入项目（执行概览）"), "sectionTitle"));
            layout->addWidget(execution);
        }
    }

private:
    QLabel* label(const QString& text, const char* name)
    {
        auto* result = new QLabel(text, this);
        result->setObjectName(name);
        result->setTextFormat(Qt::PlainText);
        result->setWordWrap(true);
        return result;
    }
};
