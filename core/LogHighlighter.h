#pragma once

#include <QSyntaxHighlighter>
#include <QTextDocument>
#include <QTextCharFormat>
#include <QColor>
#include <QFont>

// Presentation only: the document contains plain, already-redacted text.
class LogHighlighter final : public QSyntaxHighlighter
{
public:
    explicit LogHighlighter(QTextDocument* document)
        : QSyntaxHighlighter(document) {}

protected:
    void highlightBlock(const QString& text) override
    {
        QTextCharFormat body;
        body.setForeground(QColor("#d6deeb"));
        if (text.contains("[ERROR]"))
            body.setForeground(QColor("#ff7b72"));
        else if (text.contains("[WARN]"))
            body.setForeground(QColor("#e3b341"));
        else if (text.contains("[COMMAND]"))
            body.setForeground(QColor("#79c0ff"));
        else if (text.contains("[RESULT]"))
            body.setForeground(QColor("#7ee787"));
        else if (text.contains("[DEBUG]"))
            body.setForeground(QColor("#a5aebd"));
        setFormat(0, text.size(), body);

        const int timeEnd = text.indexOf(']');
        if (timeEnd >= 0)
        {
            QTextCharFormat time;
            time.setForeground(QColor("#8b949e"));
            setFormat(0, timeEnd + 1, time);
        }
        const int levelStart = timeEnd + 2;
        const int levelEnd = text.indexOf(']', levelStart);
        if (levelStart > 1 && levelEnd >= levelStart)
        {
            body.setFontWeight(QFont::Bold);
            setFormat(levelStart, levelEnd - levelStart + 1, body);
        }
    }
};
