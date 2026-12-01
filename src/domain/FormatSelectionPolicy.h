#pragma once

// Transitional model dependency: the existing model stays in core for G1-01.
#include "../../core/YtDlpEngine.h"
#include <QHash>

namespace FormatSelectionPolicy
{
    enum class StreamKind { Muxed, VideoOnly, AudioOnly, Unknown };

    struct Criteria
    {
        int mode = 0;
        int maxHeight = 0;
        double targetFps = 0;
        bool requireOriginalAudio = false;
        QString extractor;
    };

    StreamKind streamKind(const VideoFormat& format);
    int effectiveHeight(const VideoFormat& format);
    bool videoCandidate(const VideoFormat& format);
    bool audioCandidate(const VideoFormat& format);
    bool matchesFps(double actual, double target);
    int fpsCategory(double fps);
    double videoBitrate(const VideoFormat& format);
    bool betterAudio(const VideoFormat& candidate, const VideoFormat& current);

    // Preserves current UI filtering, including visible unknown FPS/heights.
    bool isVisible(const VideoFormat& format, const Criteria& criteria);
    // For one parsed video: keys are admitted video IDs, and an empty value
    // denotes a native audio+video stream. Nonempty values are exact audio IDs.
    using VideoAudioPlans = QHash<QString, QString>;
    // Manual direct-ID exception only; never adds a recommendation plan.
    bool isLiteralFormatId(const QString& id);
    bool canTryUnknownVideoAudio(const QVector<VideoFormat>& formats, const VideoFormat& selected);
    VideoAudioPlans videoAudioPlans(const QVector<VideoFormat>& formats, const QString& mergeContainer);

    struct VideoAudioRecommendation
    {
        int index = -1;
        bool acFunNativeHls = false;
    };
    VideoAudioRecommendation recommendVideoAudio(const VideoInfo& info, const Criteria& criteria,
        const VideoAudioPlans& plans);

    // Source-vector index or -1. With plans, mode 0 has no first-visible
    // fallback: admitted rows rank by height, FPS group, video codec, explicit
    // vbr within a recognized codec group, then native muxed delivery.
    int recommendedIndex(const QVector<VideoFormat>& formats, const Criteria& criteria,
        const VideoAudioPlans* plans = nullptr);
}
