#pragma once
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QFile>
#include <QUuid>

namespace YtDlpAdapter
{
    inline constexpr auto OfflineBatchTransferMarker = "r08-offline-batch-transfer";
    inline bool isOfflineBatchTransferUrl(const QString& url)
    {
        return url == "https://example.invalid/r08-transfer-list" ||
            url == "https://example.invalid/r08-transfer-abort" ||
            url == "https://example.invalid/r08-transfer-next";
    }
    inline constexpr auto OfflinePlaylistMarker = "r08-offline-interactive-list";
    inline constexpr auto PublicPlaylistPreviewMarker = "r08-public-playlist-preview";
    inline constexpr auto PublicPlaylistDownloadMarker = "r08-public-playlist-download";
    inline constexpr auto PublicBatchTransferMarker = "r08-public-batch-transfer:";
    inline constexpr auto PlaylistTitleTemplate = "%(title).180B [%(id)s].%(ext)s";
    inline int publicBatchHeight(const QString& marker)
    {
        const auto value = marker.mid(QLatin1StringView(PublicBatchTransferMarker).size());
        bool ok = false;
        const auto height = value.toInt(&ok);
        return ok && value == QString::number(height) &&
            (height == 0 || height == 480 || height == 720 || height == 1080 || height == 1440 || height == 2160)
            ? height : -1;
    }
    inline bool isPublicBatchOutput(const QString& root, const QString& output, bool shared = false)
    {
        const QFileInfo parent(root), child(output);
        const QFileInfo marker(QDir(root).filePath("public-batch-test.permission"));
        return !root.isEmpty() && parent.isDir() && !parent.isSymLink() && !parent.isJunction() &&
            parent.canonicalFilePath() == root && marker.isFile() && !marker.isSymLink() &&
            child.isDir() && !child.isSymLink() && !child.isJunction() &&
            (shared ? child.absoluteFilePath() == root && child.canonicalFilePath() == root : child.canonicalPath() == root);
    }
    // Inspect only the output directory and its direct children; the writer does
    // not descend into ordinary subdirectories. The caller supplies the path
    // captured at admission, never a fresh canonicalization used as authority.
    inline bool scanPlaylistOutput(const QString& output, const QString& admittedPath,
        QStringList* existingNames = nullptr)
    {
        const QFileInfo root(output);
        if (admittedPath.isEmpty() || !root.isDir() || !root.isReadable() || !root.isWritable() ||
            root.isSymLink() || root.isJunction() || root.canonicalFilePath() != admittedPath)
            return false;
        QStringList names;
        for (const auto& entry : QDir(output).entryInfoList(
            QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot))
        {
            if (entry.isSymLink() || entry.isJunction() || (!entry.isFile() && !entry.isDir()))
                return false;
            // A directory that happens to have a media filename is not an old file.
            if (existingNames && entry.isFile()) names.append(entry.fileName().toCaseFolded());
        }
        if (existingNames) *existingNames = names;
        return true;
    }

    // The launcher supplies a fresh, staged parent. Never reuse a directory or
    // clean it on failure: a once-created trial path is intentionally retained.
    inline QString createPublicBatchTrialDirectory(const QString& parent)
    {
        if (!scanPlaylistOutput(parent, parent)) return {};
        const QDir directory(parent);
        const auto name = QStringLiteral("batch-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
        if (!directory.mkdir(name)) return {};
        const auto path = directory.filePath(name);
        const QFileInfo output(path);
        if (!output.isDir() || output.isSymLink() || output.isJunction() || output.canonicalPath() != parent)
            return {};
        QFile marker(QDir(path).filePath("public-batch-test.permission"));
        if (!marker.open(QIODevice::WriteOnly | QIODevice::NewOnly)) return {};
        marker.close();
        return isPublicBatchOutput(path, path, true) ? path : QString{};
    }

    inline bool isPlaylistTransferResidue(const QString& name)
    {
        return name.endsWith(".part", Qt::CaseInsensitive) || name.endsWith(".ytdl", Qt::CaseInsensitive) ||
            name.contains(".part-Frag", Qt::CaseInsensitive);
    }

    // The isolated writer uses the title + [id] template. Refuse to guess how
    // unusual IDs would be sanitized when residue is present.
    inline bool hasUnverifiedPlaylistResidue(const QDir& output, const QString& videoId)
    {
        static const QRegularExpression literalId(QStringLiteral(R"(\A[A-Za-z0-9_-]+\z)"));
        const bool comparable = literalId.match(videoId).hasMatch();
        const auto marker = QStringLiteral(" [%1].").arg(videoId);
        for (const auto& name : output.entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot))
        {
            if (isPlaylistTransferResidue(name) && (!comparable || name.contains(marker, Qt::CaseInsensitive)))
                return true;
        }
        return false;
    }

    inline bool isPublicPlaylistPreviewUrl(const QString& value)
    {
        const QUrl url(value, QUrl::StrictMode);
        if (value.size() > 4096 || !url.isValid() || url.scheme() != "https" ||
            url.authority().contains(u'@') || url.port() != -1 || url.hasFragment()) return false;
        // This is input validation, not a DNS or redirect isolation boundary.
        static const QRegularExpression hostname(QStringLiteral(
            R"(\A(?:[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\.)+[a-z]{2,63}\z)"));
        const auto host = url.host().toLower();
        return hostname.match(host).hasMatch() && !host.endsWith(".local") &&
            !host.endsWith(".localhost") && !host.endsWith(".internal") && !host.endsWith(".invalid");
    }
    inline bool isEmptyPlaylistTestDirectory(const QString& path)
    {
        const QFileInfo info(path);
        return !path.trimmed().isEmpty() && info.isDir() && info.isWritable() && !info.isSymLink() &&
            QDir(path).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System).isEmpty();
    }
    inline bool isOfflineInteractivePlaylistUrl(const QString& url)
    {
        return url == "https://example.invalid/r08-interactive-list" ||
            url == "https://example.invalid/r08-interactive-abort" ||
            url == "https://example.invalid/r08-interactive-next";
    }
}
