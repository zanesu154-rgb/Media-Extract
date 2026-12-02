#pragma once
#include "../application/PendingDownloadItem.h"
#include "../domain/InspectionFailure.h"
#include <QUrl>

inline QString inspectionFailureLabel(InspectionFailure failure)
{
    switch (failure)
    {
    case InspectionFailure::Network: return QStringLiteral("网络错误或超时");
    case InspectionFailure::LoginRequired: return QStringLiteral("需要登录或权限不足");
    case InspectionFailure::NoFormats: return QStringLiteral("无可用格式");
    default: return QStringLiteral("原因未确认");
    }
}

// Fixed display labels only: do not render any arbitrary request string.
inline QString pendingItemDetail(const PendingDownloadItem& item, int row, int total, bool checked, const QString& checkResult = {})
{
    const auto heading = QStringLiteral("待执行项目 %1/%2\n本次下载：%3\n")
        .arg(row + 1).arg(total).arg(checked ? QStringLiteral("已勾选") : QStringLiteral("未勾选"));
    if (!item.exactRequest)
    {
        const QUrl url(item.url, QUrl::StrictMode);
        const bool valid = url.isValid() && !url.host().isEmpty() &&
            (url.scheme() == QStringLiteral("http") || url.scheme() == QStringLiteral("https"));
        return heading + QStringLiteral("自动规则：尚未冻结下载参数，轮到本项时读取当前设置。\n")
            + (valid ? QStringLiteral("本地链接格式：通过。")
                     : QStringLiteral("本地链接格式：异常，请核对链接。"))
            + (checkResult.isEmpty()
                ? QStringLiteral("\n未联网检查，无法判断是否可下载。")
                : QStringLiteral("\n联网检查：") + checkResult)
            + QStringLiteral("\n检查不改变勾选或执行顺序。");
    }
    const auto options = item.exactRequest->options();
    QString mode = QStringLiteral("未知");
    switch (options.mode)
    {
    case DownloadRequests::Mode::VideoAndAudio: mode = QStringLiteral("视频和音频"); break;
    case DownloadRequests::Mode::VideoOnly: mode = QStringLiteral("仅视频"); break;
    case DownloadRequests::Mode::AudioOnly: mode = QStringLiteral("仅音频"); break;
    default: break;
    }
    const auto container = options.container == "mp4" ? QStringLiteral("MP4")
        : options.container == "mkv" ? QStringLiteral("MKV")
        : options.container == "webm" ? QStringLiteral("WebM") : QStringLiteral("未知（原值隐藏）");
    const auto on = [](bool value) { return value ? QStringLiteral("开启") : QStringLiteral("关闭"); };
    return heading + QStringLiteral("精确快照：以下为添加时冻结值，后续界面设置不会覆盖。\n下载模式：%1\n容器设置：%2\n")
        .arg(mode, container)
        + QStringLiteral("字幕：普通%1 / 自动%2 / 排除弹幕%3\n后处理：嵌入封面%4 / 写入元数据%5\n")
            .arg(on(options.writeSubtitles), on(options.writeAutoSubtitles), on(options.excludeLiveChat),
                on(options.embedThumbnail), on(options.embedMetadata))
        + QStringLiteral("范围：单视频；尚未验证下载成功或最终文件容器。\n不展示链接、目录、格式ID、语言原文或登录来源。");
}
