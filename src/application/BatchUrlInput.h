#pragma once
#include <QStringList>

struct BatchUrlInput
{
    QStringList urls;
    qsizetype ignoredNonemptyLines = 0;
};

// Preserve the legacy dialog's prefix-only admission. Not full URL validation.
inline BatchUrlInput parseBatchUrlInput(const QString& text)
{
    BatchUrlInput result;
    for (const auto& line : text.split('\n', Qt::SkipEmptyParts))
    {
        const auto candidate = line.trimmed();
        if (candidate.startsWith("http://", Qt::CaseInsensitive) ||
            candidate.startsWith("https://", Qt::CaseInsensitive))
            result.urls.append(candidate);
        else if (!candidate.isEmpty())
            ++result.ignoredNonemptyLines;
    }
    return result;
}
