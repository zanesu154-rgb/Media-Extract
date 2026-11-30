#pragma once

#include "OfflinePlaylistEngineGate.h"
#include "DownloadRequestMapper.h"
#include "../../application/PendingDownloadItem.h"
#include <QTemporaryDir>
#include <algorithm>

namespace YtDlpAdapter
{
    // A reserved pathname does not indicate a saved login. Anything currently
    // occupying it (including a dangling link) or a pending cleanup blocks trial use.
    inline bool hasTrialCredentialEvidence(const QString& saved, const QString& temporaryFile, const QString& temporaryDirectory)
    {
        const QFileInfo file(saved);
        return !temporaryFile.isEmpty() || !temporaryDirectory.isEmpty() ||
            (!saved.isEmpty() && (file.exists() || file.isSymLink() || file.isJunction()));
    }

    inline bool isLocalTrialTool(const QString& appDirectory, const QString& executablePath)
    {
        const auto expected = QDir(appDirectory).filePath("yt-dlp.exe");
        const QFileInfo tool(expected);
        return executablePath == expected && tool.isFile() && tool.isExecutable() && !tool.isSymLink() &&
            tool.canonicalPath() == QFileInfo(appDirectory).canonicalFilePath();
    }

    inline QString regularHomePublishParent(const QString& tempRoot, const QString& regularOutput)
    {
        const QFileInfo parent(tempRoot), output(regularOutput);
        const auto root = parent.canonicalFilePath(), original = output.canonicalFilePath();
        if (root.isEmpty() || parent.isSymLink() || parent.isJunction() || !parent.isDir() || !parent.isWritable() ||
            regularOutput.isEmpty() || original.isEmpty() || !output.isDir()) return {};
        const auto prefix = original.endsWith(u'/') ? original : original + u'/';
        return root.compare(original, Qt::CaseInsensitive) != 0 && !root.startsWith(prefix, Qt::CaseInsensitive) ? root : QString{};
    }

    // Logical output separation only; not an OS sandbox. Never clean a directory once
    // handed to the queue, including on failure, stop or a successful batch.
    inline QString createRegularHomePublishDirectory(const QString& tempRoot, const QString& regularOutput)
    {
        const auto root = regularHomePublishParent(tempRoot, regularOutput);
        if (root.isEmpty()) return {};
        QTemporaryDir trial(QDir(root).filePath(QStringLiteral("MediaDownloader-R08-XXXXXX")));
        if (!trial.isValid()) return {};
        trial.setAutoRemove(false);
        const auto path = QFileInfo(trial.path()).canonicalFilePath();
        if (path.isEmpty() || QFileInfo(path).canonicalPath() != root ||
            !QDir(path).mkdir(QStringLiteral("final"))) return {};
        QFile marker(QDir(path).filePath("public-batch-test.permission"));
        if (!marker.open(QIODevice::WriteOnly | QIODevice::NewOnly)) return {};
        marker.close();
        return isPublicBatchOutput(path, path, true) ? path : QString{};
    }

    inline bool canOfferOptionalPlaylistPublish(const DownloadOptions& options,
        const QList<PendingDownloadItem>& items, bool hasCredentialPath, bool minimalFieldTrial = false)
    {
        return !hasCredentialPath && !options.requireCookieFile && options.cookieFile.isEmpty() &&
            options.cookieBrowser.isEmpty() && options.mode == DownloadMode::VideoOnly && options.allowPlaylist &&
            options.playlistLimit >= 1 && options.playlistLimit <= 2 && !options.overwriteExisting &&
            !options.restrictFilenames && !options.keepIntermediateFiles && !options.writeSubtitles &&
            !options.writeAutoSubtitles && !options.embedThumbnail && !options.embedMetadata &&
            (!minimalFieldTrial || (items.size() == 1 && options.playlistLimit == 2)) &&
            !items.isEmpty() && items.size() <= 2 && std::all_of(items.cbegin(), items.cend(), [](const auto& item) {
                return !item.exactRequest && isPublicPlaylistPreviewUrl(item.url);
            });
    }
}
