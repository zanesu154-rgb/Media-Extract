#include "../src/application/CurrentQueueOverview.h"
#include <QCoreApplication>
#include <QItemSelectionModel>
#include <iostream>
int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    int checks = 0, failures = 0;
    const auto check = [&](bool ok) { ++checks; if (!ok) { ++failures; std::cout << "FAIL " << checks << '\n'; } };
    BatchDownloadQueue queue;
    CurrentQueueOverview view;
    view.refresh(queue, "current");
    check(view.rowCount() == 0 && view.columnCount() == 4);
    check(view.summary().contains(QStringLiteral("不是历史")));
    queue.begin({"https://example.invalid/?token=fictional", "same", "same"});
    view.refresh(queue, QStringLiteral("准备中"));
    check(view.rowCount() == 3);
    check(view.data(view.index(0, 0), Qt::UserRole).toInt() == 1);
    check(view.data(view.index(0, 0)).toString() == QStringLiteral("输入 1"));
    check(view.data(view.index(2, CurrentQueueOverview::Mode)).toString() == QStringLiteral("—"));
    check(view.data(view.index(2, CurrentQueueOverview::Strategy)).toString() == QStringLiteral("—"));
    check(view.data(view.index(0, CurrentQueueOverview::Status)).toString() == QStringLiteral("准备中"));
    check(view.data(view.index(2, CurrentQueueOverview::Status)).toString() == QStringLiteral("待执行"));
    check(!view.summary().contains("fictional"));
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < view.columnCount(); ++col)
            check(!view.data(view.index(row, col)).toString().contains("https://"));
    check(!(view.flags(view.index(0, 0)) & Qt::ItemIsEditable));
    queue.settleSuccess();
    view.refresh(queue, QStringLiteral("等待用户决定"));
    check(view.data(view.index(0, CurrentQueueOverview::Status)).toString() == QStringLiteral("成功"));
    check(view.data(view.index(1, CurrentQueueOverview::Status)).toString() == QStringLiteral("等待用户决定"));
    check(view.data(view.index(2, CurrentQueueOverview::Status)).toString() == QStringLiteral("待执行"));
    check(queue.index() == 1 && queue.succeeded() == 1);
    queue.settleFailure();
    view.refresh(queue, QStringLiteral("下载中"));
    check(view.data(view.index(1, CurrentQueueOverview::Status)).toString() == QStringLiteral("失败"));
    check(view.summary().contains(QStringLiteral("成功 1，失败 1")));
    queue.end();
    view.refresh(queue, {});
    check(view.rowCount() == 0);
    queue.beginSingle("single");
    view.refresh(queue, QStringLiteral("下载中"));
    check(view.rowCount() == 1 && view.summary().startsWith(QStringLiteral("单视频")));
    queue.end();
    view.refresh(queue, {});
    queue.begin({"one"});
    view.refresh(queue, "current");
    check(view.summary().startsWith(QStringLiteral("批量")));
    check(!view.data(QModelIndex()).isValid());
    check(view.rowCount(view.index(0,0)) == 0);
    queue.end();
    view.refresh(queue, {});
    check(view.detail(-1).contains(QStringLiteral("请选择")));
    queue.begin({"first", "second"});
    view.refresh(queue, QStringLiteral("准备中"));
    check(view.detail(0).contains(QStringLiteral("尚未登记")));
    check(view.detail(1).contains(QStringLiteral("未启动或已结算")));
    DownloadRequests::CommonOptions options;
    options.mode = DownloadRequests::Mode::AudioOnly;
    options.outputDirectory = QStringLiteral("fictional-secret-path");
    const auto exact = DownloadRequests::DownloadRequest::create("first", options,
        DownloadRequests::ExactSelection{"first", {}, "fictional-secret-id"}).value();
    check(queue.bindCurrentRequest(exact));
    view.refresh(queue, QStringLiteral("下载中"));
    check(view.data(view.index(0, CurrentQueueOverview::Mode)).toString() == QStringLiteral("仅音频"));
    check(view.data(view.index(0, CurrentQueueOverview::Strategy)).toString() == QStringLiteral("精确格式"));
    check(view.detail(0).contains(QStringLiteral("仅音频")));
    check(view.detail(0).contains(QStringLiteral("精确格式")));
    check(!view.detail(0).contains("fictional-secret"));
    check(!view.detail(1).contains(QStringLiteral("精确格式")));
    const auto savedIndex = queue.index();
    view.detail(1);
    check(queue.index() == savedIndex && queue.currentRequest()->url() == "first");
    queue.settleSuccess();
    view.refresh(queue, QStringLiteral("准备中"));
    check(!view.detail(0).contains(QStringLiteral("已登记参数快照")));
    check(view.detail(1).contains(QStringLiteral("尚未登记")));
    const auto automatic = DownloadRequests::DownloadRequest::create("second", {},
        DownloadRequests::AutomaticSelection{"fictional-secret-rule"}).value();
    check(queue.bindCurrentRequest(automatic));
    view.refresh(queue, QStringLiteral("下载中"));

     check(view.detail(1).contains(QStringLiteral("自动规则")) &&
          view.detail(1).contains(QStringLiteral("视频和音频")));
    check(!view.detail(1).contains("fictional-secret-rule"));
    queue.end();
    view.refresh(queue, {});
    check(view.detail(0).contains(QStringLiteral("请选择")));
    queue.beginSingle("first");
    view.refresh(queue, QStringLiteral("下载中"));
    queue.bindCurrentRequest(exact);
    QItemSelectionModel selection(&view);
    QString detail;
    const auto refreshDetail = [&]() {
        const auto rows = selection.selectedRows();
        detail = view.detail(rows.isEmpty() ? -1 : rows.first().row());
    };
    QObject::connect(&selection, &QItemSelectionModel::selectionChanged, refreshDetail);
    QObject::connect(&view, &QAbstractItemModel::dataChanged, refreshDetail);
    QObject::connect(&view, &QAbstractItemModel::modelReset, refreshDetail);
    selection.setCurrentIndex(view.index(0, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    check(detail.contains(QStringLiteral("精确格式")));
    selection.clearSelection();
    check(selection.currentIndex().isValid() && detail.contains(QStringLiteral("请选择")));
    view.refresh(queue, QStringLiteral("停止中"));
    check(detail.contains(QStringLiteral("请选择")));
    selection.select(view.index(0, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    check(detail.contains(QStringLiteral("停止中")));
    queue.end();
    view.refresh(queue, {});
    check(detail.contains(QStringLiteral("请选择")));
    queue.begin({"first", "second"});
    queue.bindCurrentRequest(exact);
    view.refresh(queue, QStringLiteral("下载中"));
    check(view.detail(0).contains(QStringLiteral("正在获取视频信息")));
    view.updateCurrentTitle(queue, QStringLiteral("标题A"));
    check(view.detail(0).contains(QStringLiteral("标题A")));
    check(!view.detail(1).contains(QStringLiteral("标题A")));
    view.refresh(queue, QStringLiteral("等待用户决定"));
    check(view.detail(0).contains(QStringLiteral("标题A")));
    view.updateCurrentTitle(queue, {});
    check(!view.detail(0).contains(QStringLiteral("标题A")));
    view.updateCurrentTitle(queue, QStringLiteral("标题A"));
    queue.settleSuccess();
    view.refresh(queue, QStringLiteral("准备中"));
    queue.bindCurrentRequest(automatic);
    check(!view.detail(1).contains(QStringLiteral("标题A")));
    view.updateCurrentTitle(queue, QStringLiteral("标题B"));
    check(view.detail(1).contains(QStringLiteral("标题B")) && !view.detail(0).contains(QStringLiteral("标题B")));
    view.updateCurrentTitle(queue, "https://example.invalid/?token=fictional");
    check(!view.detail(1).contains("fictional"));
    view.updateCurrentTitle(queue, QString(3000, 'x'));
    check(!view.detail(1).contains(QString(2049, 'x')));
    queue.end(); view.refresh(queue, {});
    queue.beginSingle("first"); queue.bindCurrentRequest(exact);
    view.refresh(queue, QStringLiteral("准备中"));
    check(!view.detail(0).contains(QStringLiteral("标题B")));
    queue.end(); view.refresh(queue, {});
    // Parameter labels are derived from the bound snapshot, never arbitrary strings.
    const auto detailFor = [&](DownloadRequests::CommonOptions values) {
        queue.beginSingle("fictional");
        const auto request = DownloadRequests::DownloadRequest::create("fictional", values,
            DownloadRequests::AutomaticSelection{"token=FICTIONAL_PRIVATE_RULE"}).value();
        queue.bindCurrentRequest(request);
        view.refresh(queue, QStringLiteral("下载中"));
        const auto text = view.detail(0);
        queue.end(); view.refresh(queue, {});
        return text;
    };
    DownloadRequests::CommonOptions safe;
    safe.outputDirectory = "FICTIONAL_PRIVATE_PATH";
    safe.subtitleLanguages = "FICTIONAL_PRIVATE_LANGUAGE";
    safe.cookieBrowser = "FICTIONAL_PRIVATE_COOKIE_SOURCE";
    const auto defaults = detailFor(safe);
    check(defaults.contains(QStringLiteral("容器设置：MP4")));
    check(defaults.contains(QStringLiteral("普通关闭 / 自动关闭")));
    check(defaults.contains(QStringLiteral("排除直播聊天关闭")));
    check(defaults.contains(QStringLiteral("嵌入封面关闭 / 写入元数据关闭")));
    check(defaults.contains(QStringLiteral("单视频（不展开播放列表）")));
    check(!defaults.contains("FICTIONAL_PRIVATE"));
    for (const auto& container : {QString("mkv"), QString("webm"), QString("https://example.invalid/?token=FICTIONAL_PRIVATE"), QString("MP4"), QString(" mp4"), QString("mp4 "), QString("mp4\nsecret"), QString{}})
    {
        safe.container = container;
        const auto text = detailFor(safe);
        check(!text.contains("FICTIONAL_PRIVATE"));
        check(text.contains(container == "mkv" ? QStringLiteral("容器设置：MKV")
            : container == "webm" ? QStringLiteral("容器设置：WebM") : QStringLiteral("未知（原值隐藏）")));
    }
    safe.container = "mp4";
    safe.writeSubtitles = true; safe.writeAutoSubtitles = true;
    safe.excludeLiveChat = true; safe.embedThumbnail = true; safe.embedMetadata = true;
    safe.allowPlaylist = true; safe.playlistLimit = 5;
    const auto enabledDetails = detailFor(safe);
    check(enabledDetails.contains(QStringLiteral("普通开启 / 自动开启")));
    check(enabledDetails.contains(QStringLiteral("最多 5 项")));
    check(enabledDetails.contains(QStringLiteral("排除直播聊天开启")));
    check(enabledDetails.contains(QStringLiteral("嵌入封面开启 / 写入元数据开启")));
    safe.writeSubtitles = false; safe.embedThumbnail = false;
    const auto mixed = detailFor(safe);
    check(mixed.contains(QStringLiteral("普通关闭 / 自动开启 / 排除直播聊天开启")));
    check(mixed.contains(QStringLiteral("嵌入封面关闭 / 写入元数据开启")));
    safe.playlistLimit = 0;
    check(detailFor(safe).contains(QStringLiteral("数量不限")));
    safe.playlistLimit = -1;
    check(detailFor(safe).contains(QStringLiteral("数量设置未知")));
    for (const int limit : {INT_MIN, -1, 0, 1, INT_MAX})
    {
        safe.playlistLimit = limit; safe.allowPlaylist = true;
        const auto text = detailFor(safe);
        check(text.contains(limit < 0 ? QStringLiteral("数量设置未知") : limit == 0
            ? QStringLiteral("数量不限") : QStringLiteral("最多 %1 项").arg(limit)));
        safe.allowPlaylist = false;
        check(detailFor(safe).contains(QStringLiteral("单视频（不展开播放列表）")));
    }
    safe.writeSubtitles = false; safe.writeAutoSubtitles = true;
    safe.excludeLiveChat = false; safe.embedThumbnail = true; safe.embedMetadata = false;
    const auto mixedSecond = detailFor(safe);
    check(mixedSecond.contains(QStringLiteral("普通关闭 / 自动开启 / 排除直播聊天关闭")));
    check(mixedSecond.contains(QStringLiteral("嵌入封面开启 / 写入元数据关闭")));
    check(!view.detail(0).contains(QStringLiteral("容器设置")));
    std::cout << "CurrentQueueOverview: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
