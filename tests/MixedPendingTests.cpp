#include "../src/presentation/PendingBatchPanel.h"
#include "../src/application/BatchDownloadQueue.h"
#include "../src/application/BatchDispatchGate.h"
#include "../src/application/BatchOutcomeSummary.h"
#include "../src/application/DownloadCompletionGate.h"
#include "../src/infrastructure/ytdlp/DownloadRequestMapper.h"
#include "../src/infrastructure/ytdlp/DownloadAdmission.h"
#include "../src/presentation/BatchInputConfirmation.h"
#include "../src/presentation/CurrentQueuePanel.h"
#include "../src/presentation/HomeDownloadWorkspace.h"
#include "../src/presentation/HomeProjectSection.h"
#include "../src/presentation/ParsedFormatSection.h"
#include "../src/presentation/DownloadEntryHint.h"
#include <QApplication>
#include <QScrollBar>
#include <QTimer>
#include <iostream>

namespace {
struct OfflineWorkspace
{
    BatchDownloadQueue queue;
    CurrentQueueOverview model;
    PendingBatchPanel* pending = new PendingBatchPanel;
    CurrentQueuePanel* execution = new CurrentQueuePanel(&model);
    HomeProjectSection* section = new HomeProjectSection(pending, execution);
    QWidget* controls = new QWidget;
    QWidget* page = new QWidget;
    QLabel* parsedSummary = new QLabel(QStringLiteral("当前格式：虚构解析样本 · 1080P"));
    ParsedFormatSection* parsed = new ParsedFormatSection(parsedSummary);
    HomeDownloadWorkspace window{page, controls};

    explicit OfflineWorkspace(bool interactive = false)
    {
        auto* pageLayout = new QVBoxLayout(page);
        pageLayout->addWidget(section);
        pageLayout->addWidget(parsed);
        auto* formatLayout = new QVBoxLayout(parsed->content());
        formatLayout->addWidget(new QLabel(QStringLiteral("虚构格式表样例：1080P（仅展示）"), parsed->content()));
        auto* layout = new QVBoxLayout(controls);
        auto* buttons = new QHBoxLayout;
        auto* direct = new QPushButton(QStringLiteral("开始下载"), controls);
        direct->setEnabled(false); // Placeholder: the preview has no direct download handler.
        buttons->addWidget(direct);
        auto* label = new QLabel(QStringLiteral("离线预览 · 所有项目为虚构数据"), controls);
        buttons->addWidget(label, 1);
        auto* finish = new QPushButton(QStringLiteral("模拟结束执行"), controls);
        buttons->addWidget(finish);
        layout->addLayout(buttons);
        layout->addWidget(createDirectDownloadHint(controls));
        QObject::connect(finish, &QPushButton::clicked, &window, [this] { finishExecution(); });
        window.setWindowTitle(QStringLiteral("G1-04w 交接后高亮离线预览"));
        window.setMinimumSize(900, 600);
        window.setStyleSheet(QStringLiteral(
            "QLabel#sectionTitle { font-size: 13pt; font-weight: 600; }"
            "QLabel#mutedText { font-size: 10pt; } QHeaderView::section { padding: 11px 9px; }"));
        DownloadRequests::CommonOptions options;
        options.container = "mkv";
        pending->appendExact(DownloadRequests::DownloadRequest::create("fictional-pending-1", options,
            DownloadRequests::ExactSelection{"fictional-pending-1", "video", "audio", VideoAudioSelector::StreamEvidence::VideoOnly}).value());
        pending->append({"fictional-pending-2"});
        if (interactive)
        {
            auto* appendAuto = new QPushButton(QStringLiteral("追加虚构自动项"), controls);
            auto* appendExact = new QPushButton(QStringLiteral("追加虚构精确项"), controls);
            buttons->insertWidget(1, appendAuto);
            buttons->insertWidget(2, appendExact);
            QObject::connect(appendAuto, &QPushButton::clicked, &window, [this] {
                pending->append({"fictional-pending-1"});
            });
            QObject::connect(appendExact, &QPushButton::clicked, &window, [this, options]() mutable {
                options.container = "webm";
                const auto request = DownloadRequests::DownloadRequest::create("fictional-pending-1", options,
                    DownloadRequests::ExactSelection{"fictional-pending-1", "video", "audio", VideoAudioSelector::StreamEvidence::VideoOnly});
                if (request) pending->appendExact(*request);
            });
            pending->requestStart = [this](const QList<PendingDownloadItem>& items) {
                qsizetype exact = 0;
                for (const auto& item : items) if (item.exactRequest) ++exact;
                BatchInputConfirmation dialog(items.size(), -1, &window, exact);
                dialog.setWindowTitle(QStringLiteral("确认批量下载（仅模拟）"));
                dialog.startButton->setText(QStringLiteral("模拟交接"));
                // Only an in-memory queue; no request dispatch, settings, files or processes.
                if (dialog.exec() != QDialog::Accepted || !queue.beginPending(items)) return false;
                model.refresh(queue, QStringLiteral("模拟执行中"));
                pending->setExecutionBusy(true);
                return true;
            };
            pending->setExecutionBusy(true);
        }
        queue.begin({"fictional-running-1", "fictional-running-2"});
        queue.bindCurrentRequest(DownloadRequests::DownloadRequest::create("fictional-running-1", {},
            DownloadRequests::AutomaticSelection{"best"}).value());
        model.refresh(queue, QStringLiteral("模拟执行中"));
        model.updateCurrentTitle(queue, QStringLiteral("虚构执行项目一"));
    }

    void finishExecution()
    {
        queue.end();
        model.refresh(queue, {});
        pending->setExecutionBusy(false);
    }
};
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    if (app.arguments().contains(QStringLiteral("--preview-workspace")))
    {
        OfflineWorkspace demo(true);
        demo.window.resize(1200, 760);
        demo.window.show();
        return app.exec();
    }
    int checks=0, failures=0;
    const auto check=[&](bool ok){++checks;if(!ok){++failures;std::cout<<"FAIL "<<checks<<'\n';}};
    // Drive the actual modal boundary used by the offline preview, not a direct callback stub.
    {
        OfflineWorkspace demo(true);
        demo.finishExecution();
        auto* staged = demo.pending;
        check(staged->append({"fictional-pending-1"}));
        staged->table->item(2, 2)->setCheckState(Qt::Unchecked);
        staged->table->selectRow(2);
        const auto before = staged->detail->text();
        demo.window.show();
        const auto confirm = [&](bool accept) {
            QObject timerContext;
            bool sawDialog = false;
            QTimer::singleShot(0, &timerContext, [&] {
                auto* widget = QApplication::activeModalWidget();
                auto* dialog = dynamic_cast<BatchInputConfirmation*>(widget);
                if (!dialog) {
                    if (auto* otherDialog = qobject_cast<QDialog*>(widget)) otherDialog->reject();
                    return;
                }
                sawDialog = true;
                QString text;
                for (const auto* label : dialog->findChildren<QLabel*>()) text += label->text();
                check(text.contains(QStringLiteral("本次待执行链接：2")) &&
                    text.contains(QStringLiteral("精确快照：1；自动规则：1")));
                check(!text.contains("fictional-pending") && !demo.queue.running() &&
                    staged->table->rowCount() == 3 && !staged->table->isEnabled());
                (accept ? dialog->startButton : dialog->cancelButton)->click();
            });
            staged->startButton->click();
            check(sawDialog);
        };
        confirm(false);
        check(!demo.queue.running() && staged->urls() == QStringList({"fictional-pending-1", "fictional-pending-2", "fictional-pending-1"}));
        check(staged->detail->text() == before && staged->table->selectionModel()->isRowSelected(2, {}) &&
            staged->table->item(2, 2)->checkState() == Qt::Unchecked);
        confirm(true);
        check(demo.queue.batchMode() && demo.queue.total() == 2 && demo.queue.currentUrl() == "fictional-pending-1");
        const auto first = demo.queue.currentPreparedRequest();
        check(first && first->options().container == "mkv");
        check(demo.queue.settleSuccess() && demo.queue.currentUrl() == "fictional-pending-2" &&
            !demo.queue.currentPreparedRequest());
        check(staged->urls() == QStringList{"fictional-pending-1"} && staged->table->rowCount() == 1 &&
            staged->table->selectionModel()->isRowSelected(0, {}) && staged->table->item(0, 2)->checkState() == Qt::Unchecked);
        check(staged->detail->text().startsWith(QStringLiteral("待执行项目 1/1\n本次下载：未勾选")) &&
            staged->detail->text().contains(QStringLiteral("自动规则：")));
    }
    DownloadRequests::CommonOptions values; values.container="mkv"; values.outputDirectory="FICTIONAL_PRIVATE_PATH";
    const auto exact=DownloadRequests::DownloadRequest::create("same", values,
        DownloadRequests::ExactSelection{"same","FICTIONAL_PRIVATE_ID","audio",VideoAudioSelector::StreamEvidence::VideoOnly}).value();
    values.container="webm";
    BatchDownloadQueue queue;
    check(queue.beginPending({{"same",exact},{"same",std::nullopt}}));
    check(queue.currentPreparedRequest()->options().container=="mkv");
    const auto mapped=YtDlpAdapter::toDownloadOptions(*queue.currentPreparedRequest());
    check(mapped.formatId=="FICTIONAL_PRIVATE_ID" && mapped.formatExpression.isEmpty() && mapped.cookieFile.isEmpty());
    check(queue.bindCurrentRequest(*queue.currentPreparedRequest()));
    check(queue.settleSuccess() && !queue.currentPreparedRequest() && !queue.currentRequest());
    check(queue.currentUrl()=="same"); queue.end();
    check(!queue.currentPreparedRequest());
    check(!queue.beginPending({{"other",exact}}) && !queue.running());
    const auto automatic=DownloadRequests::DownloadRequest::create("same",{},DownloadRequests::AutomaticSelection{"best"}).value();
    check(!queue.beginPending({{"same",automatic}}));
    auto playlist=exact.options(); playlist.allowPlaylist=true;
    const auto wrong=DownloadRequests::DownloadRequest::create("same",playlist,exact.selection()).value();
    check(!queue.beginPending({{"same",wrong}}));
    check(queue.begin({"automatic"}) && !queue.currentPreparedRequest()); queue.end();
    // Exercise the staging callback against the same queue used by the direct entry.
    {
        BatchDownloadQueue sharedQueue;
        PendingBatchPanel staged;
        check(staged.appendExact(exact) && staged.append({"same"}));
        staged.table->selectRow(1);
        staged.table->item(1, 2)->setCheckState(Qt::Unchecked);
        check(sharedQueue.beginSingle(exact.url()) && sharedQueue.bindCurrentRequest(exact));
        int attempts = 0;
        staged.requestStart = [&](const QList<PendingDownloadItem>& items) {
            ++attempts;
            check(items.size() == 1 && items.first().exactRequest &&
                items.first().exactRequest->options().container == "mkv");
            return sharedQueue.beginPending(items);
        };
        // Intentionally bypass the main window's busy flag to verify the queue's own guard.
        staged.startButton->click();
        check(attempts == 1 && staged.urls().size() == 2);
        check(staged.table->item(0, 2)->checkState() == Qt::Checked &&
            staged.table->item(1, 2)->checkState() == Qt::Unchecked &&
            staged.table->selectionModel()->isRowSelected(1, {}));
        const auto bound = sharedQueue.currentRequest();
        check(sharedQueue.running() && !sharedQueue.batchMode() && sharedQueue.index() == 0 &&
            sharedQueue.total() == 1 && bound && bound->url() == exact.url() &&
            !sharedQueue.currentPreparedRequest());
        check(sharedQueue.settleSuccess());
        sharedQueue.end();
        staged.startButton->click();
        const auto frozen = sharedQueue.currentPreparedRequest();
        check(attempts == 2 && sharedQueue.batchMode() && sharedQueue.total() == 1 &&
            sharedQueue.index() == 0 && sharedQueue.succeeded() == 0 && sharedQueue.failed() == 0);
        check(frozen && frozen->options().container == "mkv" && !sharedQueue.currentRequest());
        check(staged.urls() == QStringList{"same"} &&
            staged.table->item(0, 1)->text().contains(QStringLiteral("自动")) &&
            staged.table->item(0, 2)->checkState() == Qt::Unchecked);
    }
    {
        PendingBatchPanel staged;
        const auto webm = DownloadRequests::DownloadRequest::create(exact.url(), values, exact.selection()).value();
        check(staged.appendExact(exact) && staged.append({"removed-before"}) &&
            staged.appendExact(webm) && staged.append({"removed-after"}));
        staged.table->item(0, 2)->setCheckState(Qt::Unchecked);
        staged.table->item(2, 2)->setCheckState(Qt::Unchecked);
        staged.table->selectRow(2);
        staged.requestStart = [&](const QList<PendingDownloadItem>& items) {
            check(items.size() == 2 && items[0].url == "removed-before" && items[1].url == "removed-after");
            staged.setExecutionBusy(true);
            return true;
        };
        staged.startButton->click();
        check(staged.urls() == QStringList({"same", "same"}) && staged.table->rowCount() == 2);
        check(staged.table->selectionModel()->isRowSelected(1, {}) && staged.table->currentRow() == 1);
        check(staged.table->item(0, 2)->checkState() == Qt::Unchecked &&
            staged.table->item(1, 2)->checkState() == Qt::Unchecked);
        check(staged.detail->text().startsWith(QStringLiteral("待执行项目 2/2\n本次下载：未勾选")) &&
            staged.detail->text().contains(QStringLiteral("容器设置：WebM")));
        check(!staged.table->isEnabled() && !staged.removeButton->isEnabled() && !staged.restoreButton->isEnabled());
        staged.setExecutionBusy(false);
        check(staged.table->selectionModel()->isRowSelected(1, {}) && staged.removeButton->isEnabled() &&
            staged.restoreButton->isEnabled() && !staged.startButton->isEnabled());
        staged.table->item(1, 2)->setCheckState(Qt::Checked);
        staged.requestStart = [&](const QList<PendingDownloadItem>& items) {
            check(items.size() == 1 && items.first().exactRequest && items.first().exactRequest->options().container == "webm");
            return true;
        };
        staged.startButton->click();
        check(staged.urls() == QStringList{"same"} && staged.table->item(0, 2)->checkState() == Qt::Unchecked);
        check(staged.table->selectionModel()->selectedRows().isEmpty() && !staged.table->currentIndex().isValid());
        check(staged.detail->text().contains(QStringLiteral("请选择")) && !staged.removeButton->isEnabled() &&
            !staged.restoreButton->isEnabled());

        staged.append({"removed-without-highlight"});
        staged.table->selectRow(0);
        staged.table->clearSelection();
        check(staged.table->currentIndex().isValid());
        staged.requestStart = [&](const QList<PendingDownloadItem>& items) {
            check(items.size() == 1 && items.first().url == "removed-without-highlight");
            return true;
        };
        staged.startButton->click();
        check(staged.urls() == QStringList{"same"} && staged.table->selectionModel()->selectedRows().isEmpty() &&
            !staged.table->currentIndex().isValid() && staged.detail->text().contains(QStringLiteral("请选择")));
    }
    {
        PendingBatchPanel counts;
        const auto expectCounts = [&](int total, int selected, int precise, int rule) {
            check(counts.summary->text().startsWith(QStringLiteral("待执行链接：%1；本次勾选：%2（精确快照：%3；自动规则：%4）")
                .arg(total).arg(selected).arg(precise).arg(rule)));
        };
        expectCounts(0, 0, 0, 0);
        counts.appendExact(exact);
        counts.append({"same"});
        expectCounts(2, 2, 1, 1);
        counts.table->selectRow(0);
        expectCounts(2, 2, 1, 1);
        counts.table->item(0, 2)->setCheckState(Qt::Unchecked);
        expectCounts(2, 1, 0, 1);
        counts.toggleAllChecked();
        expectCounts(2, 2, 1, 1);
        counts.toggleAllChecked();
        expectCounts(2, 0, 0, 0);
        check(!counts.startButton->isEnabled());
        counts.toggleAllChecked();
        counts.confirmAutomatic = [] { return true; };
        counts.restoreSelectedAutomatic();
        expectCounts(2, 2, 0, 2);
        counts.removeSelected();
        expectCounts(1, 1, 0, 1);
        counts.clear();
        expectCounts(0, 0, 0, 0);
    }
    {
        PendingBatchPanel clearMixed;
        check(clearMixed.appendExact(exact) && clearMixed.append({"same"}));
        clearMixed.table->item(1, 2)->setCheckState(Qt::Unchecked);
        clearMixed.table->selectRow(0);
        const auto oldDetail = clearMixed.detail->text();
        const auto oldSummary = clearMixed.summary->text();
        clearMixed.confirmClear = [&](qsizetype count) { check(count == 2); return false; };
        clearMixed.clearButton->click();
        check(clearMixed.urls().size() == 2 && clearMixed.detail->text() == oldDetail &&
            clearMixed.summary->text() == oldSummary &&
            clearMixed.table->selectionModel()->isRowSelected(0, {}));
        int starts = 0;
        clearMixed.requestStart = [&](const QList<PendingDownloadItem>&) { ++starts; return true; };
        clearMixed.confirmClear = [&](qsizetype count) { check(count == 2); return true; };
        clearMixed.clearButton->click();
        check(clearMixed.urls().isEmpty() && clearMixed.table->rowCount() == 0 && starts == 0);
        check(clearMixed.table->selectionModel()->selectedRows().isEmpty() &&
            clearMixed.detail->text().contains(QStringLiteral("请选择")) &&
            clearMixed.table->horizontalHeaderItem(2)->text() == QStringLiteral("下载 0/0"));
    }
    {
        PendingBatchPanel appendPanel;
        check(appendPanel.appendExact(exact) && appendPanel.append({"same"}));
        auto* selection = appendPanel.table->selectionModel();
        check(selection->selectedRows().isEmpty());
        appendPanel.table->selectRow(0);
        appendPanel.table->item(0, 2)->setCheckState(Qt::Unchecked);
        const auto* original = appendPanel.table->item(0, 0);
        auto differentOptions = exact.options();
        differentOptions.container = "webm";
        const auto duplicate = DownloadRequests::DownloadRequest::create(exact.url(), differentOptions, exact.selection()).value();
        check(appendPanel.append({"same", "other"}) && appendPanel.appendExact(duplicate));
        check(selection->isRowSelected(0, {}) && appendPanel.table->item(0, 0) == original &&
            appendPanel.detail->text().contains(QStringLiteral("待执行项目 1/5")) &&
            appendPanel.detail->text().contains(QStringLiteral("容器设置：MKV")));
        check(appendPanel.urls() == QStringList({"same", "same", "same", "other", "same"}) &&
            appendPanel.table->item(0, 2)->checkState() == Qt::Unchecked &&
            appendPanel.table->item(2, 2)->checkState() == Qt::Checked &&
            appendPanel.table->item(4, 2)->checkState() == Qt::Checked);
        appendPanel.table->selectRow(4);
        check(appendPanel.detail->text().contains(QStringLiteral("容器设置：WebM")));
        appendPanel.table->clearSelection();
        check(appendPanel.table->currentIndex().isValid());
        check(appendPanel.append({"other"}) && appendPanel.appendExact(duplicate) &&
            selection->selectedRows().isEmpty() && !appendPanel.removeButton->isEnabled() &&
            appendPanel.detail->text().contains(QStringLiteral("请选择")));
    }
    PendingBatchPanel panel; check(panel.appendExact(exact)); check(panel.append({"same"}));
    check(panel.table->item(0,1)->text().contains(QStringLiteral("精确")));
    for(int r=0;r<2;++r) for(int c=0;c<3;++c)
    {
        const auto roles=panel.table->model()->itemData(panel.table->model()->index(r,c));
        for(auto it=roles.cbegin();it!=roles.cend();++it) check(!it.value().toString().contains("FICTIONAL_PRIVATE"));
    }
    panel.requestStart=[&](const QList<PendingDownloadItem>& items){
        check(items.size()==2 && items[0].exactRequest && !items[1].exactRequest);
        check(items[0].exactRequest->options().container=="mkv");return false;};
    panel.startButton->click(); check(panel.urls().size()==2);
    panel.table->item(1,2)->setCheckState(Qt::Unchecked);
    panel.requestStart=[&](const QList<PendingDownloadItem>& items){check(items.size()==1 && items[0].exactRequest);return true;};
    panel.startButton->click(); check(panel.urls()==QStringList{"same"});
    check(panel.table->item(0,1)->text().contains(QStringLiteral("自动")) && panel.table->item(0,2)->checkState()==Qt::Unchecked);
    check(!panel.appendExact(automatic) && !panel.appendExact(wrong));
    panel.clear(); check(panel.appendExact(exact)); panel.table->selectRow(0); check(panel.removeSelected() && panel.urls().isEmpty());
    check(panel.detail->text().contains(QStringLiteral("请选择")));
    panel.appendExact(exact); panel.append({"same"});
    panel.table->selectRow(0);
    check(panel.detail->text().contains(QStringLiteral("容器设置：MKV")));
    check(panel.detail->text().contains(QStringLiteral("下载模式：视频和音频")));
    check(!panel.detail->text().contains("FICTIONAL_PRIVATE"));
    const auto saved = panel.detail->text();
    panel.setExecutionBusy(true); panel.setExecutionBusy(false);
    check(panel.detail->text() == saved);
    panel.table->item(0,2)->setCheckState(Qt::Unchecked);
    check(panel.detail->text().contains(QStringLiteral("本次下载：未勾选")));
    panel.table->selectRow(1);
    check(panel.detail->text().contains(QStringLiteral("尚未冻结")) && !panel.detail->text().contains(QStringLiteral("MKV")));
    panel.table->clearSelection();
    check(panel.table->currentIndex().isValid() && panel.detail->text().contains(QStringLiteral("请选择")));
    panel.table->selectRow(0);
    panel.requestStart = [](const QList<PendingDownloadItem>&) { return false; };
    panel.startButton->click();
    check(panel.detail->text().contains(QStringLiteral("精确快照")));
    panel.table->selectRow(1); panel.removeSelected();
    check(panel.detail->text().contains(QStringLiteral("请选择")));
    panel.clear(); check(panel.detail->text().contains(QStringLiteral("请选择")));
    for (const auto mode : {DownloadRequests::Mode::VideoAndAudio, DownloadRequests::Mode::VideoOnly, DownloadRequests::Mode::AudioOnly})
    for (const auto& container : {QString("mp4"), QString("mkv"), QString("webm"), QString("MP4"), QString(" mp4"), QString("FICTIONAL_PRIVATE_CONTAINER")})
    for (const bool on : {false, true})
    {
        DownloadRequests::CommonOptions options;
        options.mode=mode; options.container=container;
        options.outputDirectory="FICTIONAL_PRIVATE_PATH"; options.subtitleLanguages="FICTIONAL_PRIVATE_LANGUAGE";
        options.cookieBrowser="FICTIONAL_PRIVATE_SOURCE";
        options.writeSubtitles=options.excludeLiveChat=options.embedMetadata=on;
        options.writeAutoSubtitles=options.embedThumbnail=!on;
        const auto request=DownloadRequests::DownloadRequest::create("FICTIONAL_PRIVATE_URL",options,
            DownloadRequests::ExactSelection{"FICTIONAL_PRIVATE_URL","FICTIONAL_PRIVATE_ID","FICTIONAL_PRIVATE_AUDIO"}).value();
        const auto text=pendingItemDetail({request.url(),request},0,1,on);
        check(!text.contains("FICTIONAL_PRIVATE"));
        check(text.contains(container=="mp4" ? QStringLiteral("容器设置：MP4") : container=="mkv" ? QStringLiteral("容器设置：MKV")
            : container=="webm" ? QStringLiteral("容器设置：WebM") : QStringLiteral("未知（原值隐藏）")));
        check(text.contains(mode==DownloadRequests::Mode::AudioOnly ? QStringLiteral("下载模式：仅音频")
            : mode==DownloadRequests::Mode::VideoOnly ? QStringLiteral("下载模式：仅视频") : QStringLiteral("下载模式：视频和音频")));
        check(text.contains(on ? QStringLiteral("普通开启 / 自动关闭 / 排除弹幕开启") : QStringLiteral("普通关闭 / 自动开启 / 排除弹幕关闭")));
        check(text.contains(on ? QStringLiteral("嵌入封面关闭 / 写入元数据开启") : QStringLiteral("嵌入封面开启 / 写入元数据关闭")));
    }
    check(panel.detail->textFormat()==Qt::PlainText);
    QScrollArea scroll; scroll.setWidgetResizable(true); scroll.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* card=new QWidget; auto* layout=new QVBoxLayout(card); layout->setContentsMargins(24,18,24,18);
    layout->setSizeConstraint(QLayout::SetMinimumSize);
    auto* visual=new PendingBatchPanel(card); layout->addWidget(visual); visual->appendExact(exact); visual->table->selectRow(0);
    scroll.setWidget(card); scroll.show();
    for (const QSize size : {QSize(820,370),QSize(600,250)})
    {
        scroll.resize(size); app.processEvents(); app.processEvents();
        check(card->width()<=scroll.viewport()->width());
        const QRect tableBounds(visual->table->mapTo(visual, QPoint{}), visual->table->size());
        const QRect detailBounds(visual->detail->mapTo(visual, QPoint{}), visual->detail->size());
        check(detailBounds.top() > tableBounds.bottom());
        check(visual->startButton->geometry().bottom()<visual->table->geometry().top());
        check(visual->rect().contains(detailBounds));
        check(visual->detail->height()>=visual->detail->heightForWidth(visual->detail->width()));
    }
    PendingBatchPanel restore;
    restore.appendExact(exact); restore.appendExact(exact); restore.append({"same"});
    check(!restore.restoreButton->isEnabled() && !restore.restoreSelectedAutomatic());
    restore.table->selectRow(2); check(!restore.restoreButton->isEnabled());
    restore.table->selectRow(0); check(restore.restoreButton->isEnabled());
    check(!restore.restoreSelectedAutomatic()); // No confirmation callback grants no consent.
    restore.table->item(0,2)->setCheckState(Qt::Unchecked);
    auto* preservedItem=restore.table->item(0,1);
    int confirmations=0;
    restore.confirmAutomatic=[&] {
        ++confirmations;
        check(!restore.restoreButton->isEnabled() && !restore.table->isEnabled());
        check(!restore.append({"other"}) && !restore.appendExact(exact));
        check(!restore.removeSelected() && !restore.toggleAllChecked() && !restore.restoreSelectedAutomatic());
        restore.clear(); check(restore.urls().size()==3);
        restore.setExecutionBusy(false); check(!restore.restoreButton->isEnabled());
        return false;
    };
    check(!restore.restoreSelectedAutomatic() && confirmations==1);
    check(restore.table->item(0,1)==preservedItem && restore.detail->text().contains(QStringLiteral("MKV")));
    restore.confirmAutomatic=[] {return true;};
    check(restore.restoreSelectedAutomatic());
    check(restore.table->item(0,1)==preservedItem && restore.table->selectionModel()->selectedRows().first().row()==0);
    check(restore.table->item(0,2)->checkState()==Qt::Unchecked && restore.urls()==QStringList({"same","same","same"}));
    check(restore.detail->text().contains(QStringLiteral("尚未冻结")) && !restore.restoreButton->isEnabled());
    restore.table->selectRow(1);
    check(restore.detail->text().contains(QStringLiteral("MKV")) && restore.restoreButton->isEnabled());
    restore.setExecutionBusy(true); check(!restore.restoreSelectedAutomatic()); restore.setExecutionBusy(false);
    restore.confirmAutomatic=[&] {restore.setExecutionBusy(true);return true;};
    check(!restore.restoreSelectedAutomatic()); restore.setExecutionBusy(false);
    check(restore.detail->text().contains(QStringLiteral("MKV")));
    restore.table->clearSelection(); check(restore.table->currentIndex().isValid() && !restore.restoreSelectedAutomatic());
    restore.table->selectRow(1); restore.confirmAutomatic=[] {return true;}; restore.restoreButton->click();
    check(restore.detail->text().contains(QStringLiteral("尚未冻结")));
    restore.table->item(0,2)->setCheckState(Qt::Checked);
    restore.requestStart=[&](const QList<PendingDownloadItem>& items) {
        check(items.size()==3); for(const auto& item:items) check(!item.exactRequest); return true;
    };
    restore.startButton->click(); check(restore.urls().isEmpty());
    // Exercise the production layout with in-memory state only.
    OfflineWorkspace workspace;
    CurrentQueuePanel task(&workspace.model);
    auto* pending = workspace.pending;
    auto* execution = workspace.execution;
    workspace.window.show();
    pending->table->selectRow(0);
    execution->table->selectRow(0);
    task.table->selectRow(1);
    check(pending->detail->text().contains(QStringLiteral("容器设置：MKV")));
    check(!pending->detail->text().contains(QStringLiteral("虚构执行项目一")));
    check(execution->detail->text().contains(QStringLiteral("虚构执行项目一")));
    check(!execution->detail->text().contains(QStringLiteral("MKV")));
    check(!task.detail->text().contains(QStringLiteral("虚构执行项目一")));

    auto* workspaceScroll = workspace.window.scroll;
    for (const QSize size : {QSize(1200, 760), QSize(900, 600)})
    {
        workspace.window.resize(size);
        app.processEvents(); app.processEvents();
        const QRect fixedGeometry = workspace.controls->geometry();
        check(workspace.window.rect().contains(fixedGeometry));
        check(workspaceScroll->geometry().bottom() < fixedGeometry.top());
        check(pending->geometry().bottom() < execution->geometry().top());
        for (const auto* button : {pending->startButton, pending->removeButton, pending->clearButton})
            check(button->geometry().bottom() < pending->table->geometry().top());
        check(workspaceScroll->verticalScrollBar()->maximum() > 0);
        for (auto* widget : QList<QWidget*>{pending->detail, pending->startButton,
                pending->removeButton, pending->clearButton, pending->restoreButton, execution->detail})
        {
            workspaceScroll->ensureWidgetVisible(widget, 0, 0);
            app.processEvents();
            auto* viewport = workspaceScroll->viewport();
            check(viewport->rect().contains(QRect(widget->mapTo(viewport, QPoint{}), widget->size())));
            check(workspace.controls->geometry() == fixedGeometry);
        }
    }
    // Scope text and summary remain visible independently of the collapsed content.
    auto* toggle = workspace.parsed->findChild<QToolButton*>();
    auto* scope = qobject_cast<QLabel*>(workspace.parsed->layout()->itemAt(0)->widget());
    auto* pendingHeading = pending->findChild<QLabel*>(QStringLiteral("sectionTitle"));
    const auto parsedText = workspace.parsedSummary->text();
    check(pendingHeading && pendingHeading->text() == QStringLiteral("所选待执行项目详情"));
    check(scope && scope->isVisible() && scope->text().contains(QStringLiteral("不随待执行列表的高亮变化")));
    check(toggle && toggle->text() == QStringLiteral("当前解析的专业格式"));
    check(workspace.parsedSummary->isVisible() && workspace.parsed->content()->isHidden());
    if (toggle)
    {
        pending->table->selectRow(1);
        check(pending->detail->text().contains(QStringLiteral("尚未冻结")) && workspace.parsedSummary->text() == parsedText);
        toggle->click();
        app.processEvents();
        check(workspace.parsed->content()->isVisible() && workspace.parsedSummary->isVisible());
        check(workspace.parsedSummary->wordWrap() && workspace.parsedSummary->textFormat() == Qt::PlainText);
        check(workspace.parsedSummary->geometry().bottom() < toggle->mapTo(workspace.parsed, QPoint{}).y());
        pending->table->selectRow(0);
        toggle->click();
        check(workspace.parsed->content()->isHidden() && workspace.parsedSummary->text() == parsedText);
        check(pending->detail->text().contains(QStringLiteral("容器设置：MKV")) && pending->urls().size() == 2);
    }
    auto* directHint = workspace.controls->findChild<QLabel*>(QStringLiteral("mutedText"));
    check(directHint && directHint->isVisible() && directHint->wordWrap() &&
        directHint->textFormat() == Qt::PlainText &&
        directHint->text().contains(QStringLiteral("仅处理当前解析选择；不处理待执行列表")));
    bool hasPendingHint = false;
    for (auto* label : pending->findChildren<QLabel*>())
        if (label->text().contains(QStringLiteral("「开始待执行下载…」仅将勾选的项目列入确认")))
            hasPendingHint = label->isVisible() && label->wordWrap() && label->textFormat() == Qt::PlainText;
    check(hasPendingHint);
    const auto executionDetail = execution->detail->text();
    pending->table->item(0, 2)->setCheckState(Qt::Unchecked);
    check(pending->detail->text().contains(QStringLiteral("本次下载：未勾选")));
    int handoffs = 0;
    bool accept = false;
    pending->requestStart = [&](const QList<PendingDownloadItem>& items) {
        ++handoffs;
        check(items.size() == 1 && items.first().url == "fictional-pending-2" && !items.first().exactRequest);
        return accept;
    };
    pending->startButton->click();
    check(handoffs == 1 && pending->urls().size() == 2);
    check(pending->table->selectionModel()->isRowSelected(0, {}));
    accept = true;
    pending->startButton->click();
    check(handoffs == 2 && pending->urls() == QStringList{"fictional-pending-1"});
    check(pending->table->item(0, 2)->checkState() == Qt::Unchecked);
    check(execution->detail->text() == executionDetail && workspace.queue.index() == 0);
    pending->table->selectRow(0);
    const auto pendingDetail = pending->detail->text();
    workspace.queue.settleSuccess();
    workspace.model.refresh(workspace.queue, QStringLiteral("模拟推进"));
    check(execution->detail->text().contains(QStringLiteral("成功")));
    check(task.detail->text().contains(QStringLiteral("模拟推进")));
    workspace.finishExecution();
    check(execution->table->model()->rowCount() == 0 && task.table->model()->rowCount() == 0);
    check(execution->detail->text().contains(QStringLiteral("请选择")));
    check(pending->detail->text() == pendingDetail);

    // Model the fixed entry's single registration/busy projection without a real window controller.
    {
        OfflineWorkspace directRun;
        directRun.finishExecution();
        auto* staged = directRun.pending;
        staged->table->selectRow(1); // A different, checked automatic item is highlighted.
        const auto urls = staged->urls();
        const auto summary = staged->summary->text();
        const auto detail = staged->detail->text();
        const auto stagingUnchanged = [&] {
            return staged->urls() == urls && staged->table->rowCount() == 2 &&
                staged->summary->text() == summary && staged->detail->text() == detail &&
                staged->table->item(0, 2)->checkState() == Qt::Checked &&
                staged->table->item(1, 2)->checkState() == Qt::Checked &&
                staged->table->selectionModel()->isRowSelected(1, {});
        };
        int handoffs = 0;
        staged->requestStart = [&](const QList<PendingDownloadItem>&) { ++handoffs; return true; };
        check(directRun.queue.beginSingle(exact.url()) && directRun.queue.bindCurrentRequest(exact));
        directRun.model.refresh(directRun.queue, QStringLiteral("模拟单项执行"));
        staged->setExecutionBusy(directRun.queue.running());
        check(!directRun.queue.batchMode() && directRun.queue.total() == 1 &&
            directRun.queue.currentUrl() == exact.url() && !directRun.queue.currentPreparedRequest());
        check(directRun.model.rowCount() == 1 && directRun.model.summary().startsWith(QStringLiteral("单视频")) &&
            directRun.model.detail(0).contains(QStringLiteral("精确格式（本项目解析选择）")));
        check(stagingUnchanged() && !staged->table->isEnabled() && !staged->startButton->isEnabled());
        staged->startButton->click();
        check(handoffs == 0 && stagingUnchanged());
        // Simulated engine states; in AwaitingDecision the process is no longer running.
        directRun.model.updateCurrentTitle(directRun.queue, QStringLiteral("虚构原单项"));
        const auto advanceState = [&](DownloadState state, bool processRunning, const QString& label) {
            const bool occupied = YtDlpAdapter::occupiesDownloadSlot(processRunning, state);
            check(occupied);
            staged->setExecutionBusy(directRun.queue.running() || occupied);
            directRun.model.refresh(directRun.queue, label);
            const auto bound = directRun.queue.currentRequest();
            check(directRun.queue.running() && !directRun.queue.batchMode() && directRun.queue.total() == 1 &&
                directRun.queue.index() == 0 && directRun.queue.succeeded() == 0 && directRun.queue.failed() == 0 &&
                bound && bound->url() == exact.url() && bound->options().container == "mkv");
            check(directRun.model.rowCount() == 1 && directRun.model.detail(0).contains(label) &&
                directRun.model.detail(0).contains(QStringLiteral("虚构原单项")));
            staged->startButton->click();
            check(handoffs == 0 && stagingUnchanged() && !staged->table->isEnabled() && !staged->startButton->isEnabled());
        };
        advanceState(DownloadState::StoppingForDecision, true, QStringLiteral("停止中"));
        advanceState(DownloadState::AwaitingDecision, false, QStringLiteral("等待用户决定"));
        advanceState(DownloadState::Preparing, false, QStringLiteral("准备中"));
        advanceState(DownloadState::Downloading, true, QStringLiteral("下载中"));
        check(directRun.queue.settleSuccess() && directRun.queue.exhausted());
        directRun.finishExecution();
        check(directRun.model.rowCount() == 0 && !directRun.queue.running());
        check(handoffs == 0 && stagingUnchanged() && staged->table->isEnabled() && staged->startButton->isEnabled());
    }
    // Compose the same in-memory boundaries as the batch cancellation handler.
    {
        OfflineWorkspace run;
        run.finishExecution();
        auto* staged = run.pending;
        check(staged->append({"fictional-next", "fictional-retained"}));
        staged->table->item(3, 2)->setCheckState(Qt::Unchecked);
        staged->table->selectRow(3);
        BatchDispatchGate dispatch;
        DownloadCompletionGate completion;
        staged->requestStart = [&](const QList<PendingDownloadItem>& items) {
            if (!run.queue.beginPending(items)) return false;
            dispatch.begin();
            staged->setExecutionBusy(true);
            return true;
        };
        staged->startButton->click();
        check(run.queue.batchMode() && run.queue.total() == 3 && run.queue.settleSuccess());
        const auto next = dispatch.schedule(run.queue.index());
        check(next && dispatch.consume(*next, run.queue.index()));
        check(run.queue.currentUrl() == "fictional-pending-2");
        completion.begin();
        run.model.refresh(run.queue, QStringLiteral("等待用户决定"));
        check(run.model.rowCount() == 3 && !staged->table->isEnabled());
        // Inject a pending ticket for the still-unstarted item to exercise invalidation.
        const auto stale = dispatch.schedule(2);
        check(stale && completion.consume());
        const auto report = batchCancellationSummary(run.queue);
        check(report.contains(QStringLiteral("成功：1\n失败：无\n当前取消：2\n未启动：3")) &&
            !report.contains("fictional-"));
        run.queue.end();
        dispatch.end();
        run.model.refresh(run.queue, {});
        staged->setExecutionBusy(false);
        check(!completion.consume() && !dispatch.schedule(2) && stale && !dispatch.consume(*stale, 2));
        check(!run.queue.running() && !run.queue.currentRequest() && run.model.rowCount() == 0);
        check(staged->urls() == QStringList{"fictional-retained"} && staged->table->isEnabled() &&
            staged->table->item(0, 2)->checkState() == Qt::Unchecked &&
            staged->table->selectionModel()->isRowSelected(0, {}) && staged->removeButton->isEnabled() &&
            !staged->startButton->isEnabled());
    }
    std::cout<<"MixedPending: "<<checks<<" checks, "<<failures<<" failures\n"; return failures?1:0;
}
