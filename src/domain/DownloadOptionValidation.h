#pragma once

#include <QString>
#include <QRegularExpression>

namespace DownloadOptionValidation
{
    // Preserve the existing GUI language-tag allowlist, including empty input.
    // Caller trims control text; this is not a general yt-dlp regex validator.
    inline bool isValidSubtitleLanguages(const QString& languages)
    {
        static const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9_.*,-]*$"));
        return pattern.match(languages).hasMatch();
    }
}
