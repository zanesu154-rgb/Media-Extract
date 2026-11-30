#include "../src/presentation/CurrentQueuePanel.h"
#include <QApplication>
#include <QScrollArea>
#include <QScrollBar>
#include <iostream>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    BatchDownloadQueue queue;
    QStringList urls;
    for (int i = 0; i < 10; ++i) urls.append(QString::number(i));
    queue.begin(urls);
    queue.settleSuccess(); queue.settleSuccess(); queue.settleSuccess();
    CurrentQueueOverview model;
    model.refresh(queue, QStringLiteral("下载中"));
    QScrollArea scroll;
    scroll.setWidgetResizable(true);
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setSizeConstraint(QLayout::SetMinimumSize);
    auto* panel = new CurrentQueuePanel(&model, page);
    layout->addWidget(panel);
    scroll.setWidget(page);
    scroll.setStyleSheet("QLabel#mutedText { font-size: 10pt; } QHeaderView::section { padding: 11px 9px; }");
    int checks = 0, failures = 0;
    const auto check = [&](bool ok) { ++checks; if (!ok) { ++failures; std::cout << "FAIL " << checks << '\n'; } };
    scroll.show();
    for (const QSize size : {QSize(1000, 600), QSize(600, 300), QSize(420, 220)})
    {
        scroll.resize(size);
        for (int row : {2, 3, 9})
        {
            panel->table->selectionModel()->select(model.index(row, 0),
                QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
            app.processEvents();
            app.processEvents();
            check(panel->detail->geometry().top() > panel->table->geometry().bottom());
            check(panel->rect().contains(panel->detail->geometry()));
            check(panel->detail->height() >= panel->detail->heightForWidth(panel->detail->width()));
            check(panel->detail->text().contains(QString::number(row + 1) + "/10"));
            panel->table->selectionModel()->clearSelection();
            app.processEvents();
            check(panel->detail->text().contains(QStringLiteral("请选择")));
            check(panel->detail->geometry().top() > panel->table->geometry().bottom());
        }
    }
    check(scroll.verticalScrollBar()->maximum() > 0);
    panel->table->selectionModel()->select(model.index(3, 0),
        QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    DownloadRequests::CommonOptions options;
    options.container = "FICTIONAL_PRIVATE_CONTAINER";
    options.writeSubtitles = options.writeAutoSubtitles = options.excludeLiveChat = true;
    options.embedThumbnail = options.embedMetadata = true;
    options.allowPlaylist = true; options.playlistLimit = INT_MAX;
    const auto request = DownloadRequests::DownloadRequest::create("3", options,
        DownloadRequests::AutomaticSelection{"bestvideo+bestaudio/best"}).value();
    check(queue.bindCurrentRequest(request));
    model.refresh(queue, QStringLiteral("下载中"));
    app.processEvents(); app.processEvents();
    check(panel->detail->text().contains(QStringLiteral("已登记参数快照")));
    check(panel->detail->geometry().top() > panel->table->geometry().bottom());
    check(panel->detail->height() >= panel->detail->heightForWidth(panel->detail->width()));
    model.updateCurrentTitle(queue, QStringLiteral("<b>长标题</b>") + QString(2048, QChar(0x4e2d)));
    app.processEvents(); app.processEvents();
    check(panel->detail->textFormat() == Qt::PlainText);
    check(panel->detail->text().contains("<b>"));
    check(panel->detail->geometry().top() > panel->table->geometry().bottom());
    check(panel->detail->height() >= panel->detail->heightForWidth(panel->detail->width()));
    check(scroll.verticalScrollBar()->maximum() > 0);
    for (const QSize size : {QSize(1000, 600), QSize(600, 300), QSize(420, 220)})
    {
        scroll.resize(size);
        app.processEvents(); app.processEvents();
        check(panel->detail->text().contains(QStringLiteral("容器设置：未知（原值隐藏）")));
        check(!panel->detail->text().contains("FICTIONAL_PRIVATE"));
        check(panel->detail->text().contains(QStringLiteral("嵌入封面开启 / 写入元数据开启")));
        check(panel->detail->geometry().top() > panel->table->geometry().bottom());
        check(panel->rect().contains(panel->detail->geometry()));
        check(panel->detail->height() >= panel->detail->heightForWidth(panel->detail->width()));
        scroll.ensureWidgetVisible(panel->detail, 0, 0);
        app.processEvents();
        scroll.verticalScrollBar()->setValue(scroll.verticalScrollBar()->maximum());
        app.processEvents();
        check(scroll.verticalScrollBar()->value() == scroll.verticalScrollBar()->maximum());
    }
    queue.end(); model.refresh(queue, {}); app.processEvents();
    check(panel->detail->text().contains(QStringLiteral("请选择")));
    // Two views share data, never a selection model or execution controls.
    CurrentQueuePanel second(&model, nullptr, QStringLiteral("所选执行项目详情"));
    second.resize(1000, 430);
    second.show();
    auto* count = second.findChild<QLabel*>("taskQueueVisibleCount");
    auto* hint = second.findChild<QLabel*>("taskQueueEmptyHint");
    if (!count || !hint) return 1;
    check(!panel->findChild<QLabel*>("taskQueueVisibleCount"));
    check(count->text() == QStringLiteral("显示 0 / 共 0 项") && hint->isVisible() &&
        hint->text().contains(QStringLiteral("当前队列为空")));
    queue.begin({"first", "second"});
    const auto firstRequest = DownloadRequests::DownloadRequest::create("first", {},
        DownloadRequests::AutomaticSelection{"fictional-rule"}).value();
    queue.bindCurrentRequest(firstRequest); model.refresh(queue, QStringLiteral("下载中"));
    panel->table->selectionModel()->select(model.index(0, 0), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    second.table->selectionModel()->select(second.table->model()->index(1, 0), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    check(panel->table->selectionModel() != second.table->selectionModel());
    check(panel->detail->text().contains(QStringLiteral("已登记参数快照")));
    check(!second.detail->text().contains(QStringLiteral("已登记参数快照")));
    auto* filter = second.findChild<QComboBox*>("taskStatusFilter");
    if (!filter) return 1;
    auto* filtered = second.table->model();
    check(count->text() == QStringLiteral("显示 2 / 共 2 项") && hint->isHidden());
    filter->setCurrentIndex(filter->findText(QStringLiteral("待执行")));
    check(filtered->rowCount() == 1 && filtered->index(0, CurrentQueueOverview::Project).data(Qt::UserRole).toInt() == 2);
    second.table->selectRow(0);
    check(second.detail->text().contains(QStringLiteral("输入链接 2/2")));
    filter->setCurrentIndex(filter->findText(QStringLiteral("下载中")));
    check(filtered->rowCount() == 1 && filtered->index(0, CurrentQueueOverview::Mode).data().toString() == QStringLiteral("视频和音频"));
    queue.settleSuccess(); model.refresh(queue, QStringLiteral("准备中"));
    check(filtered->rowCount() == 0);
    check(count->text() == QStringLiteral("显示 0 / 共 2 项") && hint->isVisible() &&
        hint->text().contains(QStringLiteral("没有符合当前状态筛选的项目")));
    filter->setCurrentIndex(filter->findText(QStringLiteral("成功")));
    check(count->text() == QStringLiteral("显示 1 / 共 2 项") && hint->isHidden());
    check(filtered->rowCount() == 1 && filtered->index(0, CurrentQueueOverview::Project).data(Qt::UserRole).toInt() == 1);
    queue.end(); model.refresh(queue, {});
    check(count->text() == QStringLiteral("显示 0 / 共 0 项") && hint->isVisible() &&
        hint->text().contains(QStringLiteral("当前队列为空")));
    queue.begin({"first", "second"}); model.refresh(queue, QStringLiteral("准备中"));
    check(count->text() == QStringLiteral("显示 0 / 共 2 项") && hint->isVisible() &&
        hint->text().contains(QStringLiteral("没有符合当前状态筛选的项目")));
    queue.end(); model.refresh(queue, {});
    filter->setCurrentIndex(0);
    queue.begin({"first", "second"});
    queue.bindCurrentRequest(firstRequest); model.refresh(queue, QStringLiteral("下载中"));
    panel->table->selectRow(0);
    second.table->selectRow(1);
    check(queue.index() == 0 && queue.succeeded() == 0 && queue.failed() == 0);
    second.hide(); model.updateCurrentTitle(queue, QStringLiteral("当前标题"));
    check(panel->detail->text().contains(QStringLiteral("当前标题")));
    check(!second.detail->text().contains(QStringLiteral("当前标题")));
    second.table->selectionModel()->select(second.table->model()->index(0, 0), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    check(second.detail->text().contains(QStringLiteral("当前标题")));
    model.updateCurrentTitle(queue, QStringLiteral("隐藏期间新标题"));
    check(second.detail->text().contains(QStringLiteral("隐藏期间新标题")));
    check(panel->detail->text().contains(QStringLiteral("隐藏期间新标题")));
    model.updateCurrentTitle(queue, QStringLiteral("当前标题"));
    second.show(); app.processEvents();
    check(second.detail->text().contains(QStringLiteral("当前标题")));
    panel->table->selectionModel()->clearSelection();
    check(panel->detail->text().contains(QStringLiteral("请选择")) && second.detail->text().contains(QStringLiteral("当前标题")));
    second.hide();
    queue.settleSuccess(); model.refresh(queue, QStringLiteral("准备中"));
    check(!second.detail->text().contains(QStringLiteral("当前标题")));
    check(second.detail->text().contains(QStringLiteral("成功")));
    queue.end(); model.refresh(queue, {});
    check(panel->table->model()->rowCount() == 0 && second.table->model()->rowCount() == 0);
    check(panel->detail->text().contains(QStringLiteral("请选择")) && second.detail->text().contains(QStringLiteral("请选择")));
    queue.beginSingle("first"); model.refresh(queue, QStringLiteral("准备中"));
    check(panel->table->model()->rowCount() == 1 && second.table->model()->rowCount() == 1);
    check(!second.detail->text().contains(QStringLiteral("当前标题")));
    queue.end(); model.refresh(queue, {});
    std::cout << "CurrentQueuePanel: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
