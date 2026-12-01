#pragma once
#include "ExactFormatPreparation.h"
#include <QUrl>
#include <optional>

namespace YtDlpAdapter
{
    inline bool supportsBatchVideoAudioSelection(const DownloadOptions& options)
    {
        return (options.mode == DownloadMode::VideoAndAudio || options.mode == DownloadMode::VideoOnly ||
            options.mode == DownloadMode::AudioOnly) &&
            !options.allowPlaylist && options.cookieFile.isEmpty() &&
            options.formatId.isEmpty() && options.audioFormatId.isEmpty() && options.formatExpression.isEmpty() &&
            options.streamEvidence == VideoAudioSelector::StreamEvidence::Unspecified;
    }

    inline bool usesBatchVideoAudioSelection(const DownloadOptions& options, bool hasImportedCookie)
    {
        return supportsBatchVideoAudioSelection(options) && !hasImportedCookie && options.cookieBrowser.isEmpty();
    }

    inline bool validBatchVideoAudioUrl(const QString& url, bool withImportedCookie = false)
    {
        const QUrl target(url, QUrl::StrictMode);
        return target.isValid() && !target.host().isEmpty() && !target.authority().contains(u'@') &&
            (target.scheme() == QStringLiteral("https") || (!withImportedCookie && target.scheme() == QStringLiteral("http")));
    }

    enum class BatchVideoAudioLogin { NotApplicable, Anonymous, Imported, Firefox, LegacyBrowser };

    inline BatchVideoAudioLogin batchVideoAudioLogin(const DownloadOptions& options, bool hasImportedCookie)
    {
        using Login = BatchVideoAudioLogin;
        if (!supportsBatchVideoAudioSelection(options)) return Login::NotApplicable;
        if (hasImportedCookie) return Login::Imported;
        if (options.cookieBrowser == QStringLiteral("firefox")) return Login::Firefox;
        return options.cookieBrowser.isEmpty() ? Login::Anonymous : Login::LegacyBrowser;
    }

    // This policy operates on the same candidate fields regardless of login source.
    // The caller supplies this item's own metadata and enforces the relevant source/URL gate.
    inline std::optional<DownloadOptions> resolveVideoAudioSelection(DownloadOptions options,
        const VideoInfo& info, int maxHeight)
    {
        if (!supportsBatchVideoAudioSelection(options) || maxHeight < 0) return std::nullopt;
        if (options.mode == DownloadMode::AudioOnly)
        {
            using namespace FormatSelectionPolicy;
            QHash<QString, int> counts;
            for (const auto& f : info.formats) ++counts[f.formatId.trimmed()];
            QVector<VideoFormat> eligible;
            for (const auto& f : info.formats)
            {
                const auto kind = streamKind(f);
                if (isLiteralFormatId(f.formatId) && counts.value(f.formatId) == 1 &&
                    (kind == StreamKind::AudioOnly || kind == StreamKind::Muxed) &&
                    !f.audioCodec.trimmed().isEmpty() && f.audioCodec.trimmed().compare(QStringLiteral("none"), Qt::CaseInsensitive) != 0)
                    eligible.append(f);
            }
            const int index = recommendedIndex(eligible, {2, 0, 0, false, info.extractor});
            if (index < 0) return std::nullopt;
            const auto selected = prepareExactFormat(options.mode, eligible.at(index));
            if (selected.status != ExactPreparationStatus::Ready) return std::nullopt;
            options.audioFormatId = selected.audioFormatId;
            options.mergeAudioVideo = false;
            return options;
        }
        if (options.mode == DownloadMode::VideoOnly)
        {
            using namespace FormatSelectionPolicy;
            QHash<QString, int> counts;
            for (const auto& f : info.formats) ++counts[f.formatId.trimmed()];
            QVector<VideoFormat> pure, muxed;
            for (const auto& f : info.formats)
            {
                if (!isLiteralFormatId(f.formatId) || counts.value(f.formatId) != 1) continue;
                const int height = effectiveHeight(f);
                if (maxHeight > 0 && (height <= 0 || height > maxHeight)) continue;
                const auto kind = streamKind(f);
                if (kind == StreamKind::VideoOnly) pure.append(f);
                if (kind == StreamKind::Muxed) muxed.append(f);
            }
            const auto& eligible = pure.isEmpty() ? muxed : pure;
            const int index = recommendedIndex(eligible, {1, maxHeight, 0, false, info.extractor});
            if (index < 0) return std::nullopt;
            const auto selected = prepareExactFormat(options.mode, eligible.at(index));
            if (selected.status != ExactPreparationStatus::Ready &&
                selected.status != ExactPreparationStatus::MuxedVideoNotice) return std::nullopt;
            options.formatId = selected.formatId;
            options.mergeAudioVideo = false;
            return options;
        }
        const auto plans = FormatSelectionPolicy::videoAudioPlans(info.formats, options.container);
        const auto recommendation = FormatSelectionPolicy::recommendVideoAudio(info,
            {0, maxHeight, 0, false, info.extractor}, plans);
        if (recommendation.index < 0) return std::nullopt;
        const auto& format = info.formats.at(recommendation.index);
        if (recommendation.acFunNativeHls)
        {
            options.formatId = format.formatId;
            options.mergeAudioVideo = false;
            options.streamEvidence = VideoAudioSelector::StreamEvidence::AcFunNativeHls;
            return options;
        }
        const auto selected = prepareExactFormat(options.mode, format, {}, &plans);
        if (selected.status != ExactPreparationStatus::Ready) return std::nullopt;
        options.formatId = selected.formatId;
        options.audioFormatId = selected.audioFormatId;
        options.streamEvidence = selected.evidence;
        options.mergeAudioVideo = !selected.audioFormatId.isEmpty();
        return options;
    }

    inline std::optional<DownloadOptions> resolveBatchVideoAudioSelection(DownloadOptions options,
        const VideoInfo& info, int maxHeight)
    {
        if (!usesBatchVideoAudioSelection(options, false) || !validBatchVideoAudioUrl(options.url))
            return std::nullopt;
        return resolveVideoAudioSelection(options, info, maxHeight);
    }
}
