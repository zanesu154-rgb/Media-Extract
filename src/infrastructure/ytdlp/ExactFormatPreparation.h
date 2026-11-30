#pragma once
#include "../../../core/YtDlpDownloadEngine.h"
#include "../../domain/FormatSelectionPolicy.h"

namespace YtDlpAdapter
{
    enum class ExactPreparationStatus { Ready, AudioMismatch, VideoMismatch, MuxedVideoNotice, UnknownConsentNeeded, NoVideoAudioPlan };
    struct ExactFormatPreparation
    {
        ExactPreparationStatus status = ExactPreparationStatus::Ready;
        QString formatId;
        QString audioFormatId;
        VideoAudioSelector::StreamEvidence evidence = VideoAudioSelector::StreamEvidence::Unspecified;
    };

    // Direct single-video action only. No format ID is returned before consent.
    inline ExactFormatPreparation prepareUnknownVideoAudioAttempt(const QVector<VideoFormat>& formats,
        const VideoFormat& selected, bool confirmed)
    {
        if (!FormatSelectionPolicy::canTryUnknownVideoAudio(formats, selected))
            return {ExactPreparationStatus::NoVideoAudioPlan};
        if (!confirmed) return {ExactPreparationStatus::UnknownConsentNeeded};
        return {ExactPreparationStatus::Ready, selected.formatId, {},
            VideoAudioSelector::StreamEvidence::UnknownConfirmed};
    }

    // Selection values only. No UI, settings, credentials, process or file access.
    // UnknownConsentNeeded is not consent: only the caller's explicit Yes grants it.
    inline ExactFormatPreparation prepareExactFormat(DownloadMode mode, const VideoFormat& selected,
        const QString& separateAudioId = {}, const FormatSelectionPolicy::VideoAudioPlans* plans = nullptr)
    {
        using namespace FormatSelectionPolicy;
        ExactFormatPreparation result;
        if (mode == DownloadMode::VideoAndAudio && plans)
        {
            const auto plan = plans->constFind(selected.formatId);
            if (plan == plans->constEnd())
            {
                result.status = ExactPreparationStatus::NoVideoAudioPlan;
                return result;
            }
            result.formatId = selected.formatId;
            result.audioFormatId = plan.value();
            result.evidence = result.audioFormatId.isEmpty()
                ? VideoAudioSelector::StreamEvidence::Muxed : VideoAudioSelector::StreamEvidence::VideoOnly;
            return result;
        }
        if (mode == DownloadMode::AudioOnly)
        {
            if (!audioCandidate(selected)) result.status = ExactPreparationStatus::AudioMismatch;
            else result.audioFormatId = selected.formatId;
            return result;
        }
        if (!videoCandidate(selected))
        {
            result.status = ExactPreparationStatus::VideoMismatch;
            return result;
        }
        result.formatId = selected.formatId;
        const auto kind = streamKind(selected);
        if (mode == DownloadMode::VideoOnly)
        {
            if (kind == StreamKind::Muxed) result.status = ExactPreparationStatus::MuxedVideoNotice;
            return result;
        }
        if (kind == StreamKind::Muxed)
            result.evidence = VideoAudioSelector::StreamEvidence::Muxed;
        else if (kind == StreamKind::VideoOnly)
        {
            result.evidence = VideoAudioSelector::StreamEvidence::VideoOnly;
            result.audioFormatId = separateAudioId;
        }
        else if (kind == StreamKind::Unknown)
            result.status = ExactPreparationStatus::UnknownConsentNeeded;
        return result;
    }
}
