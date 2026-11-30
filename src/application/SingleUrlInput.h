#pragma once
#include <QString>
#include <QRegularExpression>

// Cardinality only. No site/URL validity claim and no logging of private input.
inline QString singleUrlInput(const QString& text)
{
    const auto trimmed = text.trimmed();
    if (trimmed.isEmpty() || trimmed.contains(QRegularExpression(QStringLiteral("\\s")))) return {};
    return trimmed;
}

// The fallback belongs to the completed inspection, never later input edits.
inline QString inspectedDownloadUrl(const QString& webpageUrl, const QString& inspectionInput)
{
    const auto canonical = webpageUrl.trimmed();
    return canonical.isEmpty() ? singleUrlInput(inspectionInput) : canonical;
}
