#pragma once
#include "BatchDownloadQueue.h"

// Index-only display: never expose raw URLs or claim per-video playlist results.
inline QString batchOutcomeSummary(const BatchDownloadQueue& queue)
{
    constexpr int limit = 20;
    QStringList succeeded, failed;
    for (int i = 0; i < queue.index(); ++i)
    {
        const auto item = queue.item(i);
        if (!item) break;
        if (item->outcome == BatchDownloadQueue::Outcome::Succeeded && succeeded.size() < limit)
            succeeded.append(QString::number(i + 1));
        if (item->outcome == BatchDownloadQueue::Outcome::Failed && failed.size() < limit)
            failed.append(QString::number(i + 1));
        if (succeeded.size() == limit && failed.size() == limit) break;
    }
    const auto line = [](const QStringList& indices, int count)
    {
        if (count == 0) return QStringLiteral("无");
        auto text = indices.join(QStringLiteral("、"));
        if (count > indices.size())
            text += QStringLiteral("（另 %1 项未列出）").arg(count - indices.size());
        return text;
    };
    return QStringLiteral("\n\n本批次链接序号（非播放列表内视频序号）：\n成功：%1\n失败：%2")
        .arg(line(succeeded, queue.succeeded()), line(failed, queue.failed()));
}

// Count tool observations separately from link outcomes.
// Never put tool-supplied paths or input URLs into the batch dialog.
inline QString batchReportedPathSummary(const BatchDownloadQueue& queue)
{
    int reported = 0;
    int missing = 0;
    int failedWithReports = 0;
    int limited = 0;
    qint64 successPaths = 0;
    qint64 failurePaths = 0;
    qint64 present = 0;
    qint64 notFound = 0;
    qint64 notChecked = 0;
    for (int i = 0; i < queue.index(); ++i)
    {
        const auto item = queue.item(i);
        if (!item || !item->pathReports) continue;
        const auto& evidence = *item->pathReports;
        const auto count = evidence.paths.size();
        for (const auto status : evidence.localStatus)
        {
            if (status == LocalOutputObservation::Status::Present) ++present;
            else if (status == LocalOutputObservation::Status::NotFound) ++notFound;
            else ++notChecked;
        }
        const bool hasReport = count > 0 || evidence.truncated;
        if (evidence.truncated) ++limited;
        if (item->outcome == BatchDownloadQueue::Outcome::Succeeded)
        {
            if (hasReport) ++reported;
            else ++missing;
            successPaths += count;
        }
        else if (item->outcome == BatchDownloadQueue::Outcome::Failed && hasReport)
        {
            ++failedWithReports;
            failurePaths += count;
        }
    }
    QString summary;
    if (reported || missing)
        summary += QStringLiteral("\n\n成功链接的路径报告（按链接计）：有报告 %1 个，无报告 %2 个。")
            .arg(reported).arg(missing);
    if (successPaths)
        summary += QStringLiteral("\n成功链接记录路径 %1 条。").arg(successPaths);
    if (failedWithReports)
        summary += QStringLiteral("\n\n失败链接中有 %1 个报告过最终路径，记录 %2 条；链接仍计失败。")
            .arg(failedWithReports).arg(failurePaths);
    if (limited)
        summary += QStringLiteral("\n有 %1 个链接的路径报告超出记录上限，未完整记录。").arg(limited);
    if (present || notFound || notChecked)
        summary += QStringLiteral("\n\n本地路径核对：找到 %1 条，未找到 %2 条，未核对 %3 条。找到不代表本次新建。")
            .arg(present).arg(notFound).arg(notChecked);
    return summary;
}

// Call only after cancellation is confirmed, before queue.end().
// This describes queue positions, not file deletion or media-byte resumability.
inline QString batchCancellationSummary(const BatchDownloadQueue& queue)
{
    if (!queue.running() || queue.index() < 0 || queue.exhausted())
        return {};

    const int current = queue.index() + 1;
    const int notStarted = queue.total() - current;
    const QString pending = notStarted == 0
        ? QStringLiteral("无")
        : notStarted == 1
            ? QString::number(current + 1)
            : QStringLiteral("%1～%2").arg(current + 1).arg(queue.total());
    return QStringLiteral("共 %1 个链接，成功 %2 个，失败 %3 个。\n"
                          "当前取消 1 个，未启动 %4 个；本批次不再启动后续链接。")
        .arg(queue.total()).arg(queue.succeeded()).arg(queue.failed()).arg(notStarted)
        + batchOutcomeSummary(queue)
        + QStringLiteral("\n当前取消：%1\n未启动：%2\n\n取消不表示已删除下载文件。")
            .arg(current).arg(pending);
}
