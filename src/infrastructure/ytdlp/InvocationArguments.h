#pragma once

#include <QProcessEnvironment>
#include <QStringList>

namespace YtDlpAdapter
{
    // Preserve the inherited environment (including proxy and PATH), but
    // standardize Python's output encoding for the app's UTF-8 readers.
    inline QProcessEnvironment utf8OutputEnvironment(QProcessEnvironment inherited)
    {
        inherited.insert(QStringLiteral("PYTHONIOENCODING"), QStringLiteral("utf-8"));
        inherited.insert(QStringLiteral("PYTHONUTF8"), QStringLiteral("1"));
        return inherited;
    }

    inline QProcessEnvironment childEnvironment()
    {
        return utf8OutputEnvironment(QProcessEnvironment::systemEnvironment());
    }

    // Apply to both app-owned invocations: do not pick up yt-dlp config files.
    // This does not isolate the process environment or supply credentials.
    inline void appendConfigIsolation(QStringList& arguments)
    {
        arguments << QStringLiteral("--ignore-config");
    }

    inline QStringList inspectionArguments(const QString& targetUrl, const QString& temporaryCookieFile = {})
    {
        QStringList arguments;
        appendConfigIsolation(arguments);
        arguments << QStringLiteral("--dump-single-json")
                  << QStringLiteral("--no-warnings")
                  << QStringLiteral("--no-progress")
                  << QStringLiteral("--skip-download")
                  << QStringLiteral("--no-playlist");
        if (!temporaryCookieFile.isEmpty())
            arguments << QStringLiteral("--cookies") << temporaryCookieFile;
        arguments << QStringLiteral("--") << targetUrl;
        return arguments;
    }
}
