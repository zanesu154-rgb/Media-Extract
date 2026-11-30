#include "../src/infrastructure/ytdlp/ProcessorStatusText.h"
#include <iostream>

int main()
{
    int checks = 0, failures = 0;
    const auto check = [&](bool ok) { ++checks; if (!ok) ++failures; };
    for (const auto& processor : {QStringLiteral("Metadata"), QStringLiteral("EmbedThumbnail"),
             QStringLiteral("Merger"), QStringLiteral(""), QStringLiteral("Unknown")})
    {
        const auto finished = YtDlpAdapter::processorStatusText("finished", processor);
        check(finished == QStringLiteral("当前处理步骤已结束，等待后续下载或处理..."));
        check(!finished.contains(QStringLiteral("正在完成文件")));
        for (const auto& status : {QStringLiteral("started"), QStringLiteral("processing")})
        {
            const auto text = YtDlpAdapter::processorStatusText(status, processor);
            check(!text.isEmpty());
            check(!text.contains(QStringLiteral("已结束")));
        }
    }
    check(YtDlpAdapter::processorStatusText("started", "merger") ==
        QStringLiteral("FFmpeg 正在合并视频和音频..."));
    check(YtDlpAdapter::processorStatusText("processing", "Metadata") ==
        QStringLiteral("正在执行处理步骤：Metadata"));
    check(YtDlpAdapter::processorStatusText("unknown", "Merger").isEmpty());
    check(YtDlpAdapter::processorStatusText("", "Metadata").isEmpty());
    std::cout << "ProcessorStatusText: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
