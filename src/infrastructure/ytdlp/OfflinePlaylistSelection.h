#pragma once

#include "BatchVideoAudioSelection.h"
#include <QJsonArray>
#include <QJsonObject>

namespace YtDlpAdapter
{
    // Synthetic records only. Never use this display result as a download request.
    inline QString offlinePlaylistSelectionText(const QJsonValue& candidates, DownloadMode mode)
    {
        const auto noSelection = QStringLiteral("样例选流：无可用候选（未选择格式）");
        const auto formats = candidates.toArray();
        if (formats.isEmpty() || formats.size() > 32) return noSelection;
        VideoInfo info;
        for (const auto& value : formats)
        {
            if (!value.isObject()) return noSelection;
            const auto fields = value.toObject();
            VideoFormat format;
            format.formatId = fields.value("format_id").toString();
            if (!FormatSelectionPolicy::isLiteralFormatId(format.formatId)) return noSelection;
            format.extension = fields.value("ext").toString();
            format.videoCodec = fields.value("vcodec").toString();
            format.audioCodec = fields.value("acodec").toString();
            format.height = fields.value("height").toInt();
            format.hasVideo = !format.videoCodec.isEmpty() && format.videoCodec != "none";
            format.hasAudio = !format.audioCodec.isEmpty() && format.audioCodec != "none";
            info.formats.append(format);
        }
        DownloadOptions options;
        options.mode = mode;
        options.container = QStringLiteral("mp4");
        const auto selected = resolveVideoAudioSelection(options, info, 0);
        if (!selected) return noSelection;
        QStringList ids;
        if (!selected->formatId.isEmpty()) ids.append(selected->formatId);
        if (!selected->audioFormatId.isEmpty()) ids.append(selected->audioFormatId);
        return ids.isEmpty() ? noSelection : QStringLiteral("样例选流：%1").arg(ids.join(u'+'));
    }
}
