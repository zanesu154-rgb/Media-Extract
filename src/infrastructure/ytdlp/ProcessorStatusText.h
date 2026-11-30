#pragma once
#include <QString>

namespace YtDlpAdapter
{
    // A processor hook can run before media transfer. Never infer finalization
    // or whole-task completion from one processor's status.
    inline QString processorStatusText(const QString& status, const QString& processor)
    {
        if (status == QStringLiteral("finished"))
            return QStringLiteral("当前处理步骤已结束，等待后续下载或处理...");
        if (status == QStringLiteral("started") || status == QStringLiteral("processing"))
        {
            if (processor.contains(QStringLiteral("Merger"), Qt::CaseInsensitive))
                return QStringLiteral("FFmpeg 正在合并视频和音频...");
            return QStringLiteral("正在执行处理步骤：") + processor;
        }
        return {};
    }
}
