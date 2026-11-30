#pragma once

#include <QDir>

namespace YtDlpAdapter
{
    inline QString absoluteDownloadDirectory(const QString& input)
    {
        const auto directory = input.trimmed();
        return directory.isEmpty() ? QString{} : QDir(directory).absolutePath();
    }
}
