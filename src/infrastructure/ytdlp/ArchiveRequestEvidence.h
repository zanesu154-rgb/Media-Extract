#pragma once

#include "CrossBatchArchive.h"
#include "../../../core/YtDlpDownloadEngine.h"
#include "../../domain/FormatSelectionPolicy.h"

namespace YtDlpAdapter
{
    // Records the requested selector, never claims it was measured in the file.
    inline QString archiveRequestEvidence(const DownloadOptions& options)
    {
        const auto id = options.formatId.trimmed();
        if (options.mode != DownloadMode::VideoOnly || options.allowPlaylist || options.mergeAudioVideo ||
            !options.formatExpression.trimmed().isEmpty() || !options.audioFormatId.trimmed().isEmpty() ||
            options.requireCookieFile || !options.cookieFile.trimmed().isEmpty() || !options.cookieBrowser.trimmed().isEmpty() ||
            options.writeSubtitles || options.writeAutoSubtitles || options.embedThumbnail || options.embedMetadata ||
            options.keepIntermediateFiles || id.size() > 128 || !FormatSelectionPolicy::isLiteralFormatId(id))
            return {};
        // Container is not passed in this branch. Keep the descriptor versioned if the invocation changes.
        return CrossBatchArchive::digest(QByteArray("video-only-exact-v1:") + id.toUtf8());
    }
}
