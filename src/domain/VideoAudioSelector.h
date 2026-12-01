#pragma once

#include <QString>

namespace VideoAudioSelector
{
    // Evidence about the selected format, never a website identity.
    enum class StreamEvidence
    {
        Unspecified,       // Compatibility for callers without parsed metadata.
        Muxed,             // Both video and audio are positively identified.
        VideoOnly,         // Video identified and audio explicitly absent.
        UnknownConfirmed,  // Missing metadata; user accepted exact-ID download.
        AcFunNativeHls     // Native rendition selected by the AcFun compatibility rule. Audio is unverified.
    };

    // Only the video+audio / no explicit expression branch. No shell execution.
    inline QString build(const QString& formatId, const QString& audioFormatId,
                         bool mergeAudioVideo, StreamEvidence evidence)
    {
        if (formatId.isEmpty())
            return QStringLiteral("bestvideo*+bestaudio/best");
        if (evidence == StreamEvidence::Muxed ||
            evidence == StreamEvidence::UnknownConfirmed ||
            evidence == StreamEvidence::AcFunNativeHls)
            return formatId;
        if (evidence == StreamEvidence::VideoOnly)
        {
            // Never silently fall back to a possibly silent original video.
            return formatId + "+" + (audioFormatId.isEmpty()
                ? QStringLiteral("bestaudio") : audioFormatId);
        }
        if (!audioFormatId.isEmpty())
            return formatId + "+" + audioFormatId;
        if (mergeAudioVideo)
            return QStringLiteral("%1[acodec!=none]/(%1+bestaudio)").arg(formatId);
        return formatId;
    }
}
