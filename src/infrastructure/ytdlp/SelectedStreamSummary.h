#pragma once
#include <QStringList>
#include <QRegularExpression>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <cmath>

namespace YtDlpAdapter
{
    // Only exact, fixed labels are rendered. No raw extractor text reaches diagnostics.
    inline QString selectedSiteTier(const QStringList& fields)
    {
        if (fields.size() < 8) return QStringLiteral("未知");
        if (fields.at(6).trimmed().compare("none", Qt::CaseInsensitive) == 0)
            return QStringLiteral("不适用");
        if (fields.size() != 19) return QStringLiteral("未知");
        const auto jsonString = [](const QString& raw) -> QString {
            if (raw.size() > 256) return {};
            QJsonParseError error;
            const auto doc = QJsonDocument::fromJson(("[" + raw + "]").toUtf8(), &error);
            if (error.error != QJsonParseError::NoError || !doc.isArray()) return {};
            const auto values = doc.array();
            return values.size() == 1 && values.at(0).isString() ? values.at(0).toString() : QString{};
        };
        if (jsonString(fields.at(16)) != QStringLiteral("BiliBili")) return QStringLiteral("未知");
        const auto label = [&jsonString](const QString& raw) -> QString {
            const auto value = jsonString(raw);
            static const QStringList allowed{
                QStringLiteral("360P 流畅"), QStringLiteral("480P 清晰"), QStringLiteral("720P 高清"),
                QStringLiteral("720P60 高帧率"), QStringLiteral("1080P 高清"), QStringLiteral("1080P+ 高码率"),
                QStringLiteral("1080P 高码率"), QStringLiteral("1080P60 高帧率"), QStringLiteral("4K 超清"),
                QStringLiteral("4K 超高清"), QStringLiteral("HDR 真彩"), QStringLiteral("杜比视界"),
                QStringLiteral("8K 超高清")};
            const auto index = allowed.indexOf(value);
            return index >= 0 ? allowed.at(index) : QString{};
        };
        const auto format = label(fields.at(17));
        const auto note = label(fields.at(18));
        if (!format.isEmpty() && !note.isEmpty() && format != note) return QStringLiteral("未知（字段冲突）");
        // One recognized field is usable even when the other field is absent/unrecognized.
        return !format.isEmpty() ? format : (!note.isEmpty() ? note : QStringLiteral("未知"));
    }

    inline QString selectedStreamSummary(const QStringList& fields)
    {
        if (fields.size() < 15) return {};
        static const QRegularExpression numericId(QStringLiteral("^[0-9]{1,20}(?:\\+[0-9]{1,20}){0,3}$"));
        const auto id = fields.at(8).trimmed();
        const auto number = [](const QString& raw, double maximum) {
            bool ok = false;
            const double value = raw.trimmed().toDouble(&ok);
            return ok && std::isfinite(value) && value > 0 && value <= maximum
                ? QString::number(value, 'f', 3) : QStringLiteral("未知");
        };
        const auto videoCodec = fields.at(6).trimmed().toLower();
        const auto audioCodec = fields.at(7).trimmed().toLower();
        const auto codec = [](const QString& raw) {
            // Known codec families only; never echo arbitrary extractor strings.
            if (raw == "none") return QStringLiteral("无");
            for (const auto& family : {QStringLiteral("avc1"), QStringLiteral("avc3"), QStringLiteral("h264"),
                QStringLiteral("hev1"), QStringLiteral("hvc1"), QStringLiteral("hevc"), QStringLiteral("av01"),
                QStringLiteral("av1"), QStringLiteral("vp9"), QStringLiteral("vp09"), QStringLiteral("vp8"),
                QStringLiteral("mp4a"), QStringLiteral("aac"), QStringLiteral("opus"), QStringLiteral("vorbis"),
                QStringLiteral("flac"), QStringLiteral("mp3"), QStringLiteral("ac-3"), QStringLiteral("ec-3")})
                if (raw == family || raw.startsWith(family + '.')) return family;
            return QStringLiteral("未知");
        };
        const bool audioOnly = videoCodec == "none";
        QString quality = QStringLiteral("未知");
        if (fields.size() > 15)
        {
            bool ok = false;
            const double value = fields.at(15).trimmed().toDouble(&ok);
            if (ok && std::isfinite(value) && value >= 0 && value <= 10000)
                quality = QString::number(value, 'f', 3);
        }
        return QStringLiteral("实际选流数值：ID=%1；宽×高=%2×%3；FPS=%4；视频码率vbr=%5 kb/s；"
                              "音频码率abr=%6 kb/s；总码率tbr=%7 kb/s。"
                              "均为yt-dlp当前格式报告值，非最终文件实测，不自动判定会员高码率档位。")
            .arg(numericId.match(id).hasMatch() ? id : QStringLiteral("[未知或非数字ID]"),
                 audioOnly ? QStringLiteral("不适用") : number(fields.at(9), 100000),
                 audioOnly ? QStringLiteral("不适用") : number(fields.at(10), 100000),
                 audioOnly ? QStringLiteral("不适用") : number(fields.at(11), 10000),
                 audioOnly ? QStringLiteral("不适用") : number(fields.at(12), 1e9),
                 number(fields.at(13), 1e9), number(fields.at(14), 1e9))
            + QStringLiteral(" 编码族vcodec=%1/acodec=%2；quality=%3（工具排序元数据，非画质分数或会员标签）。")
                .arg(codec(videoCodec), codec(audioCodec), quality)
            + QStringLiteral(" 站点档位标签=%1（仅B站format/format_note固定白名单；未知不推断，不证明会员独占）。")
                .arg(selectedSiteTier(fields));
    }
}
