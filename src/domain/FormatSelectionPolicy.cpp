#include "FormatSelectionPolicy.h"

#include <QRegularExpression>
#include <algorithm>
#include <cmath>
#include <limits>

namespace FormatSelectionPolicy
{
    namespace
    {
        bool hasCodec(const QString& value)
        {
            const QString codec = value.trimmed().toLower();
            return !codec.isEmpty() && codec != "none";
        }

        bool isNoCodec(const QString& value)
        {
            return value.trimmed().compare("none", Qt::CaseInsensitive) == 0;
        }

        bool isAudioExtension(const QString& extension)
        {
            const QString ext = extension.trimmed().toLower();
            return ext == "m4a" || ext == "aac" || ext == "mp3" ||
                ext == "opus" || ext == "ogg" || ext == "flac" ||
                ext == "wav" || ext == "wma";
        }

        int parseHeight(QString text)
        {
            static const QRegularExpression dimensions(R"((\d{2,5})\s*[xX×]\s*(\d{2,5}))");
            auto match = dimensions.match(text);
            if (match.hasMatch())
            {
                const int h = match.captured(2).toInt();
                if (h >= 100 && h <= 10000)
                    return h;
            }
            static const QRegularExpression vertical(R"((?<!\d)(\d{3,4})\s*[pP](?:\d{2,3})?(?!\d))");
            match = vertical.match(text);
            if (match.hasMatch())
            {
                const int h = match.captured(1).toInt();
                if (h >= 100 && h <= 10000)
                    return h;
            }
            static const QRegularExpression eightK(R"(\b8k\b)", QRegularExpression::CaseInsensitiveOption);
            if (eightK.match(text).hasMatch()) return 4320;
            static const QRegularExpression fourK(R"(\b(?:4k|uhd)\b)", QRegularExpression::CaseInsensitiveOption);
            if (fourK.match(text).hasMatch()) return 2160;
            static const QRegularExpression twoK(R"(\b2k\b)", QRegularExpression::CaseInsensitiveOption);
            if (twoK.match(text).hasMatch()) return 1440;
            static const QRegularExpression fullHd(R"(\bfull[\s_-]*hd\b)", QRegularExpression::CaseInsensitiveOption);
            if (fullHd.match(text).hasMatch()) return 1080;
            return 0;
        }

        double audioBitrate(const VideoFormat& f)
        {
            if (f.audioBitrate > 0) return f.audioBitrate;
            if (streamKind(f) == StreamKind::AudioOnly)
                return std::max(0.0, f.totalBitrate);
            return 0;
        }

        bool hasOriginalAudioEvidence(const VideoFormat& f, const QString& extractor)
        {
            static const QRegularExpression otherRole(
                QStringLiteral(R"(\b(?:dubbed|dubbing|commentary|descriptive|audio description)\b)"),
                QRegularExpression::CaseInsensitiveOption);
            return !f.formatId.trimmed().isEmpty() && hasCodec(f.audioCodec) &&
                extractor == QStringLiteral("youtube") &&
                f.formatNote.contains(QStringLiteral("(original)"), Qt::CaseInsensitive) &&
                !f.audioLanguage.endsWith(QStringLiteral("-desc"), Qt::CaseInsensitive) &&
                !otherRole.match(f.formatNote).hasMatch();
        }

        bool isDrc(const VideoFormat& f)
        {
            static const QRegularExpression marker(QStringLiteral(R"(\bdrc\b)"),
                QRegularExpression::CaseInsensitiveOption);
            return marker.match(f.formatNote).hasMatch() || marker.match(f.formatId).hasMatch();
        }

        QString directOriginalLabel(const VideoFormat& f, const QString& extractor)
        {
            // Manifest (original) can be inferred from language upstream. For
            // version comparisons use direct HTTPS track labels only.
            if (f.protocol != QStringLiteral("https") || !hasOriginalAudioEvidence(f, extractor)) return {};
            const auto marker = f.formatNote.indexOf(QStringLiteral("(original)"), 0, Qt::CaseInsensitive);
            return f.formatNote.left(marker).simplified().toCaseFolded();
        }

        bool sameOriginalVersionGroup(const VideoFormat& a, const VideoFormat& b, const QString& extractor)
        {
            const QString language = a.audioLanguage.trimmed();
            if (language.isEmpty() || language.compare(b.audioLanguage.trimmed(), Qt::CaseInsensitive) != 0 ||
                a.audioChannels <= 0 || a.audioChannels != b.audioChannels ||
                streamKind(a) != streamKind(b)) return false;
            const QString label = directOriginalLabel(a, extractor);
            return !label.isEmpty() && label == directOriginalLabel(b, extractor) && isDrc(a) == isDrc(b);
        }

        bool isLosslessAudioCodec(const VideoFormat& f)
        {
            // Only prefer a source already in a recognized standalone lossless
            // format. Do not infer lossless delivery from an arbitrary container.
            return streamKind(f) == StreamKind::AudioOnly &&
                f.audioCodec.trimmed().compare(QStringLiteral("flac"), Qt::CaseInsensitive) == 0 &&
                f.extension.trimmed().compare(QStringLiteral("flac"), Qt::CaseInsensitive) == 0;
        }

        bool hasAudioBitrate(const VideoFormat& f)
        {
            return std::isfinite(f.audioBitrate) && f.audioBitrate > 0;
        }

        int preferredAudioVersion(const QVector<VideoFormat>& formats, const Criteria& criteria, int anchorIndex)
        {
            const auto& anchor = formats.at(anchorIndex);
            if (!sameOriginalVersionGroup(anchor, anchor, criteria.extractor)) return anchorIndex;

            // Choose a codec group before comparing rates. Never walk between
            // incomparable codecs or tracks based on pairwise ABR comparisons.
            int codecAnchorIndex = anchorIndex;
            if (!isLosslessAudioCodec(anchor))
            {
                for (int i = 0; i < formats.size(); ++i)
                {
                    const auto& f = formats.at(i);
                    if (isLosslessAudioCodec(f) && sameOriginalVersionGroup(anchor, f, criteria.extractor))
                    {
                        codecAnchorIndex = i;
                        break;
                    }
                }
            }
            const auto& codecAnchor = formats.at(codecAnchorIndex);
            if (!hasAudioBitrate(codecAnchor)) return codecAnchorIndex;

            const bool standaloneLossless = isLosslessAudioCodec(codecAnchor);
            int best = codecAnchorIndex;
            for (int i = 0; i < formats.size(); ++i)
            {
                const auto& f = formats.at(i);
                if ((!standaloneLossless || isLosslessAudioCodec(f)) &&
                    hasAudioBitrate(f) && f.audioBitrate > formats.at(best).audioBitrate &&
                    f.audioCodec.trimmed().compare(codecAnchor.audioCodec.trimmed(), Qt::CaseInsensitive) == 0 &&
                    sameOriginalVersionGroup(anchor, f, criteria.extractor))
                    best = i;
            }
            return best;
        }

        // Recommendation only: do not reuse these bands for the manual FPS filter.
        double recommendationFps(double fps)
        {
            if (!std::isfinite(fps) || fps <= 0) return 0;
            if (fps >= 23 && fps <= 26) return 25;
            for (double nominal : {30, 50, 60, 120})
                if (std::abs(fps - nominal) <= 1) return nominal;
            return fps;
        }

        // Codec preference follows the yt-dlp vcodec order, not its full sort.
        // Exact codec tags and their profile suffixes do not change admission.
        int videoCodecRank(const QString& value)
        {
            const QString codec = value.trimmed().toLower();
            const QString family = codec.section('.', 0, 0);
            if (family == "av01" || family == "av1") return 8;
            if (family == "vp9" || family == "vp09")
            {
                const QString profile = codec.section('.', 1, 1);
                return profile == "2" || profile == "02" ? 7 : 6;
            }
            if (family == "h265" || family == "hevc" || family == "hvc1" || family == "hev1") return 5;
            if (family == "h264" || family == "avc1" || family == "avc3") return 4;
            if (family == "vp8") return 3;
            if (family == "h263") return 2;
            if (family == "theora") return 1;
            return 0;
        }

        double comparableVideoBitrate(const VideoFormat& f)
        {
            // Only explicit finite vbr; container totals include other streams.
            return std::isfinite(f.videoBitrate) && f.videoBitrate > 0 ? f.videoBitrate : 0;
        }

        bool betterVideo(const VideoFormat& candidate, const VideoFormat& current, int mode,
            const VideoAudioPlans* plans)
        {
            const int aHeight = effectiveHeight(candidate);
            const int bHeight = effectiveHeight(current);
            if (aHeight != bHeight) return aHeight > bHeight;
            const double aFps = recommendationFps(candidate.fps);
            const double bFps = recommendationFps(current.fps);
            if (std::abs(aFps - bFps) > 0.001)
                return aFps > bFps;
            if (mode == 0 && plans)
            {
                const int aCodec = videoCodecRank(candidate.videoCodec);
                const int bCodec = videoCodecRank(current.videoCodec);
                if (aCodec != bCodec) return aCodec > bCodec;
                // Unrecognized codecs are not one comparable bitrate group.
                if (aCodec > 0)
                {
                    const double aBitrate = comparableVideoBitrate(candidate);
                    const double bBitrate = comparableVideoBitrate(current);
                    if (aBitrate != bBitrate) return aBitrate > bBitrate;
                }
                return plans->value(candidate.formatId).isEmpty() &&
                    !plans->value(current.formatId).isEmpty();
            }
            const double aBitrate = videoBitrate(candidate);
            const double bBitrate = videoBitrate(current);
            if (std::abs(aBitrate - bBitrate) > 0.001)
                return aBitrate > bBitrate;
            const StreamKind aKind = streamKind(candidate);
            const StreamKind bKind = streamKind(current);
            if (aKind == bKind) return false;
            if (mode == 1) return aKind == StreamKind::VideoOnly;
            return aKind == StreamKind::Muxed;
        }
    }

    StreamKind streamKind(const VideoFormat& f)
    {
        const bool video = f.hasVideo || hasCodec(f.videoCodec);
        const bool audio = f.hasAudio || hasCodec(f.audioCodec);
        if (video && audio) return StreamKind::Muxed;
        if (video && isNoCodec(f.audioCodec)) return StreamKind::VideoOnly;
        if (audio && isNoCodec(f.videoCodec)) return StreamKind::AudioOnly;
        if (!video && isAudioExtension(f.extension)) return StreamKind::AudioOnly;
        return StreamKind::Unknown;
    }

    int effectiveHeight(const VideoFormat& f)
    {
        if (f.height > 0) return f.height;
        const int fromResolution = parseHeight(f.resolution);
        if (fromResolution > 0) return fromResolution;
        const int fromNote = parseHeight(f.formatNote);
        if (fromNote > 0) return fromNote;
        return parseHeight(f.formatId);
    }

    bool videoCandidate(const VideoFormat& f)
    {
        if (streamKind(f) == StreamKind::AudioOnly) return false;
        return f.hasVideo || hasCodec(f.videoCodec) || f.width > 0 || effectiveHeight(f) > 0;
    }

    bool audioCandidate(const VideoFormat& f)
    {
        return f.hasAudio || hasCodec(f.audioCodec) || streamKind(f) == StreamKind::AudioOnly;
    }

    double videoBitrate(const VideoFormat& f)
    {
        if (f.videoBitrate > 0) return f.videoBitrate;
        if (f.totalBitrate > f.audioBitrate && f.audioBitrate > 0)
            return f.totalBitrate - f.audioBitrate;
        return std::max(0.0, f.totalBitrate);
    }

    bool betterAudio(const VideoFormat& candidate, const VideoFormat& current)
    {
        const double a = audioBitrate(candidate);
        const double b = audioBitrate(current);
        if (std::abs(a - b) > 0.001) return a > b;
        if (candidate.audioSampleRate != current.audioSampleRate)
            return candidate.audioSampleRate > current.audioSampleRate;
        return streamKind(candidate) == StreamKind::AudioOnly && streamKind(current) != StreamKind::AudioOnly;
    }

    bool matchesFps(double actual, double target)
    {
        if (target <= 0) return true;
        if (actual <= 0) return false;
        return std::abs(actual - target) <= 0.15;
    }

    int fpsCategory(double fps)
    {
        if (!(fps > 0 && fps <= (std::numeric_limits<int>::max)())) return 0;
        constexpr int common[] = {24, 25, 30, 48, 50, 60, 90, 120, 144, 240};
        for (int value : common)
            if (matchesFps(fps, value)) return value;
        return static_cast<int>(std::round(fps));
    }

    bool isVisible(const VideoFormat& f, const Criteria& criteria)
    {
        const StreamKind kind = streamKind(f);
        if (criteria.mode == 2 && criteria.requireOriginalAudio)
        {
            // Language codes and default/preference scores aren't track identity.
            return hasOriginalAudioEvidence(f, criteria.extractor);
        }
        bool visible = true;
        if (criteria.mode == 1)
            visible = kind != StreamKind::AudioOnly;
        else if (criteria.mode == 2)
            visible = audioCandidate(f) || kind == StreamKind::Unknown;
        if (visible && criteria.mode != 2 && criteria.maxHeight > 0)
        {
            if (effectiveHeight(f) > criteria.maxHeight) visible = false;
        }
        if (visible && criteria.mode != 2 && criteria.targetFps > 0 && f.fps > 0)
        {
            // The selector stores the same category used to build its options.
            visible = fpsCategory(f.fps) == criteria.targetFps;
        }
        return visible;
    }

    bool isLiteralFormatId(const QString& id)
    {
        // These IDs are embedded in yt-dlp's selector grammar, not shell syntax.
        static const QRegularExpression literalId(QStringLiteral(R"(\A[A-Za-z0-9_.-]+\z)"));
        static const QRegularExpression selectorWord(QStringLiteral(
            R"(\A(?:all|mergeall|(?:best|worst|b|w)(?:video|audio|v|a)?(?:\.[0-9]+)?|mp4|mkv|webm|flv|3gp|m4a|mp3|ogg|aac|wav|flac|opus)\z)"),
            QRegularExpression::CaseInsensitiveOption);
        return literalId.match(id).hasMatch() && !selectorWord.match(id).hasMatch();
    }

    bool canTryUnknownVideoAudio(const QVector<VideoFormat>& formats, const VideoFormat& selected)
    {
        if (streamKind(selected) != StreamKind::Unknown || !videoCandidate(selected) ||
            isNoCodec(selected.videoCodec) || isNoCodec(selected.audioCodec) ||
            !isLiteralFormatId(selected.formatId)) return false;
        return std::count_if(formats.cbegin(), formats.cend(), [&](const VideoFormat& f) {
            return f.formatId.trimmed() == selected.formatId;
        }) == 1;
    }

    VideoAudioPlans videoAudioPlans(const QVector<VideoFormat>& formats, const QString& mergeContainer)
    {
        QHash<QString, int> counts;
        for (const auto& f : formats) ++counts[f.formatId.trimmed()];
        const auto usableId = [&](const VideoFormat& f) {
            return isLiteralFormatId(f.formatId) && counts.value(f.formatId) == 1;
        };
        const auto compatible = [&](const QString& value, bool audio) {
            const QString codec = value.trimmed().toLower().section('.', 0, 0);
            if (audio)
            {
                const bool aac = codec == "aac" || codec == "mp4a";
                const bool web = codec == "opus" || codec == "vorbis";
                return (mergeContainer == "mp4" && aac) || (mergeContainer == "webm" && web) ||
                    (mergeContainer == "mkv" && (aac || web || codec == "flac" || codec == "mp3" || codec == "ac3" || codec == "eac3"));
            }
            const bool web = codec == "vp8" || codec == "vp9" || codec == "vp09";
            const bool av1 = codec == "av1" || codec == "av01";
            const bool mp4 = av1 || codec == "h264" || codec == "avc1" || codec == "avc3" ||
                codec == "hevc" || codec == "h265" || codec == "hvc1" || codec == "hev1";
            return (mergeContainer == "mp4" && mp4) || (mergeContainer == "webm" && (web || av1)) ||
                (mergeContainer == "mkv" && (mp4 || web));
        };
        const VideoFormat* audio = nullptr;
        for (const auto& f : formats)
            if (usableId(f) && !f.hasVideo && isNoCodec(f.videoCodec) && compatible(f.audioCodec, true) &&
                (!audio || betterAudio(f, *audio))) audio = &f;

        VideoAudioPlans plans;
        for (const auto& f : formats)
        {
            if (!usableId(f) || !hasCodec(f.videoCodec)) continue;
            if (hasCodec(f.audioCodec)) plans.insert(f.formatId, QString{});
            else if (audio && !f.hasAudio && isNoCodec(f.audioCodec) && compatible(f.videoCodec, false))
                plans.insert(f.formatId, audio->formatId);
        }
        return plans;
    }

    VideoAudioRecommendation recommendVideoAudio(const VideoInfo& info, const Criteria& criteria,
        const VideoAudioPlans& plans)
    {
        const int verified = recommendedIndex(info.formats, criteria, &plans);
        if (verified >= 0) return {verified};
        if (criteria.mode != 0 || info.extractorKey != QStringLiteral("AcFunVideo") || info.isLive ||
            (!info.liveStatus.isEmpty() && info.liveStatus != QStringLiteral("not_live"))) return {};

        QHash<QString, int> counts;
        for (const auto& f : info.formats) ++counts[f.formatId.trimmed()];
        int best = -1;
        for (int i = 0; i < info.formats.size(); ++i)
        {
            const auto& f = info.formats.at(i);
            // AcFun can expose a single native HLS rendition with dimensions but no codec tags.
            // Do not infer a muxed stream or accept an explicitly absent track.
            if (f.protocol != QStringLiteral("m3u8_native") || f.extension != QStringLiteral("mp4") ||
                f.width <= 0 || f.height <= 0 || !f.videoCodec.trimmed().isEmpty() ||
                !f.audioCodec.trimmed().isEmpty() || streamKind(f) != StreamKind::Unknown ||
                !isLiteralFormatId(f.formatId) || counts.value(f.formatId) != 1 ||
                !isVisible(f, criteria) || (criteria.targetFps > 0 && fpsCategory(f.fps) != criteria.targetFps))
                continue;
            if (best < 0 || betterVideo(f, info.formats.at(best), 1, nullptr)) best = i;
        }
        return {best, best >= 0};
    }

    int recommendedIndex(const QVector<VideoFormat>& formats, const Criteria& criteria, const VideoAudioPlans* plans)
    {
        if (criteria.mode == 2)
        {
            int firstVisible = -1;
            int firstAudioCandidate = -1;
            int audioOnlyAnchor = -1;
            int otherAudioAnchor = -1;
            for (int i = 0; i < formats.size(); ++i)
            {
                const auto& f = formats.at(i);
                if (!isVisible(f, criteria)) continue;
                if (firstVisible < 0) firstVisible = i;
                if (!audioCandidate(f)) continue;
                if (firstAudioCandidate < 0) firstAudioCandidate = i;
                if (f.formatId.trimmed().isEmpty() || !hasCodec(f.audioCodec)) continue;
                // Preserve yt-dlp's ordered source preference when the GUI has
                // no comparable version evidence. Avoid fetching video first.
                if (streamKind(f) == StreamKind::AudioOnly) audioOnlyAnchor = i;
                else otherAudioAnchor = i;
            }
            const int anchor = audioOnlyAnchor >= 0 ? audioOnlyAnchor : otherAudioAnchor;
            if (anchor >= 0) return preferredAudioVersion(formats, criteria, anchor);
            return firstAudioCandidate >= 0 ? firstAudioCandidate : firstVisible;
        }

        int bestIndex = -1;
        int fallbackIndex = -1;
        for (int index = 0; index < formats.size(); ++index)
        {
            const VideoFormat& candidate = formats.at(index);
            if (!isVisible(candidate, criteria)) continue;
            if (criteria.mode == 0 && plans && !plans->contains(candidate.formatId)) continue;
            if (fallbackIndex < 0) fallbackIndex = index;
            if (!videoCandidate(candidate)) continue;
            if (bestIndex < 0)
            {
                bestIndex = index;
                continue;
            }
            const VideoFormat& current = formats.at(bestIndex);
            if (betterVideo(candidate, current, criteria.mode, plans))
                bestIndex = index;
        }
        return bestIndex < 0 ? fallbackIndex : bestIndex;
    }
}
