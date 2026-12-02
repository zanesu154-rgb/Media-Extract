#include "../YtdlpGuiRelease_2.0.h"
#include "../src/infrastructure/BatchHistoryStore.h"
#include "../src/infrastructure/ytdlp/ArchiveRequestEvidence.h"
#include "../core/YtDlpEngine.h"
#include "../core/YtDlpDownloadEngine.h"
#include "../src/presentation/UrlInputEdit.h"
#include "../src/presentation/PendingBatchPanel.h"
#include <QSettings>
#include "../src/application/OfflinePlaylistCandidateRun.h"
#include <QDialog>
#include "../src/infrastructure/ytdlp/PublicPlaylistExpansion.h"
#include <QLineEdit>
#include <QLabel>
#include <QApplication>
#include <QFontDatabase>
#include <QEventLoop>
#include <QFileDialog>
#include <QFileInfo>
#include <QFile>
#include <QDir>
#include <QListWidget>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPushButton>
#include <QToolButton>
#include <QMenu>
#include <QCheckBox>
#include <QComboBox>
#include <QSpinBox>
#include <QRadioButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QProgressBar>
#include <QPixmap>
#include <QShortcut>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTimer>
#include <QTemporaryDir>
#include <memory>
#include <iostream>
#include <QDesktopServices>
#include <QUrl>
#ifdef Q_OS_WIN
#include <windows.h>
#include <wincrypt.h>
#endif

// Capture file URLs instead of starting Explorer in the offscreen test.
class FolderReceiver final : public QObject
{
    Q_OBJECT
public:
    QUrl last;
public slots:
    void capture(const QUrl& url) { last = url; }
};

int main(int argc, char* argv[])
{
#ifdef NDEBUG
    return 77;
#else
    QApplication app(argc, argv);
    const auto arguments = app.arguments();
    if (arguments.size() < 2 || arguments.size() > 3 || !QFileInfo(arguments.at(1)).isFile()) return 1;
    const bool normalPublic = arguments.size() == 3 && arguments.at(2) == "--normal-public";
    const bool regularPublic = normalPublic || (arguments.size() == 3 && arguments.at(2) == "--regular-public");
    if (normalPublic)
    {
        app.setProperty("r08NormalCandidateProgram", arguments.at(1));
        const int fontId = QFontDatabase::addApplicationFont(QCoreApplication::applicationDirPath() + "/resources/fonts/NotoSansSC[wght].ttf");
        const auto families = QFontDatabase::applicationFontFamilies(fontId);
        if (families.isEmpty()) return 1;
        QFont font(families.first(), 10);
        font.setWeight(QFont::Medium);
        app.setFont(font);
    }
    const bool regularMode = regularPublic || (arguments.size() == 3 && arguments.at(2) == "--regular-candidates");
    app.setProperty("r08RegularCandidatePublic", regularPublic && !normalPublic);
    const bool selectedTrial = arguments.size() == 3 && arguments.at(2) == "--public-selected";
    const bool publicMode = selectedTrial || (arguments.size() == 3 && arguments.at(2) == "--public");
    app.setProperty("r08HomePublicCandidateDownload", selectedTrial);
    app.setProperty(regularMode ? "r08RegularCandidateFixture" : "r08HomeExpansionFixture", arguments.at(1));
    app.setProperty("r08HomePublicMetadata", publicMode);
    const bool downloadMode = arguments.size() == 3 && arguments.at(2) == "--candidate-download";
    const bool candidateMode = downloadMode || (arguments.size() == 3 && arguments.at(2) == "--candidates");
    app.setProperty("r08HomeCandidateDownload", downloadMode);
    if (arguments.size() == 3 && !publicMode && !candidateMode && !regularMode) return 1;
    app.setProperty("r08HomeCandidateFixture", candidateMode);
    std::unique_ptr<QTemporaryDir> output;
    if (downloadMode || selectedTrial || regularMode)
    {
        const auto outputBase = qEnvironmentVariable("R08_CTEST_OUTPUT");
        if (!QDir::isAbsolutePath(outputBase) || !QDir().mkpath(outputBase) ||
            QFileInfo(outputBase).canonicalFilePath() != outputBase) return 1;
        output = std::make_unique<QTemporaryDir>(QDir(outputBase).filePath("candidate-run-XXXXXX"));
        if (!output->isValid()) return 1;
        output->setAutoRemove(false);
        app.setProperty("r08CandidateOutputParent", QFileInfo(output->path()).canonicalFilePath());
    }
    if (regularMode)
    {
        const QDir run(output->path());
        app.setOrganizationName("R08RegularCandidateCTest");
        app.setApplicationName("Offline");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, run.filePath("settings"));
        QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, run.filePath("settings-system"));
        app.setProperty("r08OfflineDataDir", run.filePath("profile-data"));
        app.setProperty("r08RegularPublishFixture", !normalPublic);
        if (regularPublic)
        {
            if (!run.mkdir("legacy")) return 1;
            if (normalPublic)
            {
                if (!run.mkdir("candidate-output")) return 1;
                app.setProperty("r08CandidateOutputParent", run.filePath("candidate-output"));
                if (!run.mkdir("history")) return 1;
                app.setProperty("g4BatchHistoryDirectory", run.filePath("history"));
                app.setProperty("g4RegularBatchHistory", true);
            }
            QFile marker(run.filePath("regular-fixture.permission"));
            if (!marker.open(QIODevice::WriteOnly | QIODevice::NewOnly)) return 1;
            QSettings settings;
            settings.setValue("download/directory", run.filePath("legacy"));
            settings.setValue("download/mode", 1);
            settings.setValue("download/allowPlaylist", true);
            settings.setValue("download/playlistLimit", 2);
            settings.sync();
            if (settings.status() != QSettings::NoError) return 1;
        }
    }
    YtdlpGuiRelease_2_0 window;
    window.show();
    QApplication::processEvents();
    if (normalPublic)
    {
        const auto* status = window.findChild<QLabel*>("g4HistoryStatus");
        if (!status || status->text() != QStringLiteral("暂无批次记录。")) return 1;
    }
    const auto check = [](bool ok, const char* message) {
        if (!ok) std::cerr << "FAIL: " << message << '\n';
        return ok;
    };
    auto* pages = window.findChild<QStackedWidget*>("pageContainer");
    auto* navigation = window.findChild<QListWidget*>("navigation");
    auto* scroll = window.findChild<QScrollArea*>("homeScrollArea");
    auto* views = scroll ? scroll->findChild<QStackedWidget*>("workbenchQueueViews") : nullptr;
    auto* pendingTab = scroll ? scroll->findChild<QPushButton*>("workbenchPendingTab") : nullptr;
    auto* executionTab = scroll ? scroll->findChild<QPushButton*>("workbenchExecutionTab") : nullptr;
    auto* executionTable = views ? views->findChild<QTableView*>("taskExecutionTable") : nullptr;
    if (!check(pages && navigation && scroll && scroll->widget() && views && views->count() == 2 &&
        pendingTab && executionTab && executionTable && executionTable->model() &&
        pages->currentIndex() == 0 && views->currentIndex() == 0 && pendingTab->isChecked() && !executionTab->isChecked(),
        "the workbench initially shows Pending and owns the execution view")) return 1;
    const auto selectQueue = [&](int index) {
        auto* tab = index == 0 ? pendingTab : executionTab;
        auto* otherTab = index == 0 ? executionTab : pendingTab;
        if (!tab->isVisible() || !tab->isEnabled()) return false;
        tab->click();
        QApplication::processEvents();
        return pages->currentIndex() == 0 && views->currentIndex() == index && tab->isChecked() && !otherTab->isChecked() &&
            executionTable->isVisible() == (index == 1);
    };
    const auto executionIsEmpty = [&] {
        return selectQueue(1) && executionTable->model()->rowCount() == 0;
    };
    const auto pendingPanel = [](const QWidget& main) -> PendingBatchPanel* {
        for (auto* widget : main.findChildren<QWidget*>())
            if (auto* panel = dynamic_cast<PendingBatchPanel*>(widget)) return panel;
        return nullptr;
    };
    const auto setLinkInputVisible = [](QWidget& main, bool visible) {
        auto* addLinks = main.findChild<QPushButton*>("workbenchAddLinks");
        auto* dialog = main.findChild<QDialog*>("workbenchLinkDialog");
        if (!addLinks || !dialog || !addLinks->isVisible() || !addLinks->isEnabled()) return false;
        if (visible && !dialog->isVisible()) addLinks->click();
        if (!visible && dialog->isVisible()) dialog->reject();
        QApplication::processEvents();
        return dialog->isVisible() == visible;
    };
    const auto boundsIn = [](const QWidget* view, const QWidget* widget) {
        return QRect(widget->mapTo(view, QPoint{}), widget->size());
    };
    const auto fullyVisibleIn = [&boundsIn](const QWidget* view, const QWidget* widget) {
        return widget->isVisible() && view->rect().contains(boundsIn(view, widget));
    };
    QString captureDirectory;
    if (normalPublic && qEnvironmentVariableIsSet("MD_HOME_LAYOUT_CAPTURE"))
    {
        // Only the normal fixture has the isolated profile and fixture-owned capture root.
        const auto requested = QDir::fromNativeSeparators(qEnvironmentVariable("MD_HOME_LAYOUT_CAPTURE"));
        const QFileInfo captureInfo(requested);
        captureDirectory = captureInfo.canonicalFilePath();
        const auto fixtureRoot = QFileInfo(qEnvironmentVariable("R08_CTEST_OUTPUT")).canonicalFilePath();
        if (!check(QDir::isAbsolutePath(requested) && captureInfo.isDir() && !fixtureRoot.isEmpty() &&
            captureDirectory.startsWith(fixtureRoot + '/'), "capture must use a precreated directory inside fixture output")) return 1;
    }
    // Full app crop of the workbench SVG: x=30..1570, y=55..1014, including the bottom status strip.
    const QSize targetCaptureSize(1540, 959);
    const auto capture = [&](const char* name, QSize expectedSize = {}, QWidget* subject = nullptr) {
        if (captureDirectory.isEmpty()) return true;
        const QPixmap pixels = (subject ? subject : &window)->grab();
        if (expectedSize.isValid() && !check(pixels.size() == expectedSize, "capture exact target pixel dimensions"))
            return false;
        QFile image(QDir(captureDirectory).filePath(QString::fromLatin1(name)));
        return check(image.open(QIODevice::WriteOnly | QIODevice::NewOnly) && pixels.save(&image, "PNG"),
            "capture workbench fixture without overwriting an existing file");
    };
    const auto sizeForTargetCapture = [&] {
        window.resize(targetCaptureSize);
        QApplication::processEvents();
        scroll->verticalScrollBar()->setValue(0);
        QApplication::processEvents();
    };
    if (normalPublic)
    {
        if (!check(navigation->count() == 4 && pages->count() == 3 && navigation->currentRow() == 0 &&
            navigation->flow() == QListView::TopToBottom && !(navigation->item(2)->flags() & Qt::ItemIsSelectable),
            "ordinary startup selects the workbench in a three-page sidebar with a nonselectable heading")) return 1;
        const auto originalSize = window.size();
        window.resize(window.minimumSize());
        QApplication::processEvents();
        if (!check(scroll && scroll->widget(), "home workspace has its existing scroll area")) return 1;
        auto* content = scroll->widget();
        auto* linkDialog = window.findChild<QDialog*>("workbenchLinkDialog");
        auto* input = linkDialog ? linkDialog->findChild<QPlainTextEdit*>("urlInputEdit") : nullptr;
        auto* clearLinks = linkDialog ? linkDialog->findChild<QPushButton*>("workbenchClearLinks") : nullptr;
        const auto* options = content->findChild<QWidget*>("homeOptionsBlock");
        const auto* folder = content->findChild<QPushButton*>("openHomeOutputFolder");
        QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        QApplication::processEvents();
        const auto before = boundsIn(content, views);
        if (!check(linkDialog && input && clearLinks && !linkDialog->isVisible() && !scroll->isAncestorOf(input) &&
            setLinkInputVisible(window, true) && linkDialog->isModal() && input->isVisible(),
            "Add Links opens a separate modal with a visible editor")) return 1;
        if (!check(boundsIn(content, views) == before, "opening the modal does not reflow the workbench")) return 1;
        auto* addPending = linkDialog->findChild<QPushButton*>(QStringLiteral("primaryButton"));
        const int originalHeight = linkDialog->height();
        const int editorHeight = input->height();
        const int buttonGap = clearLinks->mapTo(linkDialog, QPoint{}).y() -
            input->mapTo(linkDialog, QPoint{}).y() - editorHeight;
        const auto linkButtons = linkDialog->findChildren<QPushButton*>();
        if (!check(originalHeight == 560 && editorHeight > 280 &&
            addPending && std::none_of(linkButtons.cbegin(), linkButtons.cend(), [](const QPushButton* button) {
                    return button->text() == QStringLiteral("解析视频") ||
                        button->text().contains(QStringLiteral("Cookie 解析"));
                }), "link dialog opens taller without either parse action")) return 1;
        for (int delta : {120, -100, 0})
        {
            linkDialog->resize(linkDialog->width(), originalHeight + delta);
            QApplication::processEvents();
            const int gap = clearLinks->mapTo(linkDialog, QPoint{}).y() -
                input->mapTo(linkDialog, QPoint{}).y() - input->height();
            if (!check(input->height() == editorHeight + delta && gap == buttonGap,
                "only the editor absorbs dialog height changes")) return 1;
        }
        input->setPlainText(QStringLiteral("https://example.invalid/draft"));
        if (!capture("workbench-link-dialog.png", {}, linkDialog)) return 1;
        clearLinks->click();
        if (!check(input->toPlainText().isEmpty() && setLinkInputVisible(window, false) &&
            options && folder && options->isAncestorOf(folder) &&
            boundsIn(content, options).bottom() < boundsIn(content, pendingTab).top(),
            "clearing the dialog draft leaves the workbench geometry intact")) return 1;
        const auto buttonWithText = [content]<typename Button>(const QString& text) -> Button* {
            for (auto* button : content->findChildren<Button*>())
                if (button->text() == text) return button;
            return nullptr;
        };
        auto* sessionDirectory = content->findChild<QPushButton*>("setSessionDownloadDirectory");
        const QDir run(output->path());
        const auto originalDirectory = run.filePath("legacy");
        if (!check(sessionDirectory && sessionDirectory->isEnabled() && run.mkdir("session-output"),
            "home offers an idle session directory picker")) return 1;
        const auto alternateDirectory = run.filePath("session-output");
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        const auto chooseDirectory = [&](const QString& directory) {
            bool opened = false;
            QTimer::singleShot(0, &window, [&] {
                for (auto* widget : QApplication::topLevelWidgets())
                {
                    auto* dialog = qobject_cast<QFileDialog*>(widget);
                    if (!dialog || !dialog->isVisible()) continue;
                    opened = true;
                    if (directory.isEmpty()) dialog->reject();
                    else
                    {
                        dialog->setDirectory(directory);
                        dialog->selectFile(directory);
                        static_cast<QDialog*>(dialog)->accept();
                        if (dialog->isVisible()) dialog->reject();
                    }
                    return;
                }
            });
            sessionDirectory->click();
            return opened;
        };
        if (!check(chooseDirectory({}) && folder->property("outputPath").toString() == originalDirectory &&
            chooseDirectory(alternateDirectory) && folder->property("outputPath").toString() == alternateDirectory &&
            QSettings().value("download/directory").toString() == originalDirectory,
            "cancelling leaves the path alone and choosing changes only the session destination")) return 1;
        {
            YtdlpGuiRelease_2_0 reopened;
            const auto* reopenedFolder = reopened.findChild<QPushButton*>("openHomeOutputFolder");
            if (!check(reopenedFolder && reopenedFolder->property("outputPath").toString() == originalDirectory,
                "a new window uses the persisted directory")) return 1;
        }
        if (!check(chooseDirectory(originalDirectory) && folder->property("outputPath").toString() == originalDirectory,
            "restore the session destination for subsequent fixture downloads")) return 1;
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, false);

        auto* advanced = buttonWithText.operator()<QToolButton>(QStringLiteral("高级选项"));
        auto* subtitle = buttonWithText.operator()<QCheckBox>(QStringLiteral("下载字幕"));
        if (!check(advanced && subtitle && advanced->isVisible() && !subtitle->isVisible() &&
            !buttonWithText.operator()<QToolButton>(QStringLiteral("启动默认设置")),
            "home retains the collapsed session options and moves startup defaults to settings")) return 1;
        for (const auto* button : content->findChildren<QPushButton*>())
            if (!check(!button->text().endsWith(QStringLiteral("设为启动默认")), "home has no startup save commands")) return 1;
        auto* fps = content->findChild<QComboBox*>("workbenchParsedFps");
        auto* playlist = content->findChild<QCheckBox*>("workbenchPlaylistCheck");
        auto* limit = content->findChild<QSpinBox*>("workbenchPlaylistLimit");
        auto* advancedBody = content->findChild<QWidget*>("workbenchAdvancedContent");
        auto* rulesTitle = content->findChild<QLabel*>("workbenchRulesTitle");
        const auto* ruleCard = content->findChild<QWidget*>("homeOptionsBlock");
        if (!check(fps && playlist && limit && advancedBody && rulesTitle && ruleCard && !fps->isVisible(),
            "collapsed rules hide their editable advanced controls")) return 1;
        for (const auto size : {QSize(900, 600), QSize(1200, 760), QSize(1540, 959)})
        {
            window.resize(size);
            QApplication::processEvents();
            QApplication::processEvents();
            const auto align = boundsIn(ruleCard, rulesTitle);
            const auto disclosure = boundsIn(ruleCard, advanced);
            if (!check(qAbs(align.center().y() - disclosure.center().y()) <= 2 &&
                disclosure.left() > align.right(), "rule title and right-hand disclosure align in their first row")) return 1;
            advanced->click();
            QApplication::processEvents();
            QApplication::processEvents();
            for (auto* control : QList<QWidget*>{fps, subtitle, playlist, limit})
            {
                const auto inBody = boundsIn(advancedBody, control);
                const auto inCard = boundsIn(ruleCard, control);
                // Bring the whole control into view; ensureWidgetVisible may target only an editor's caret.
                scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->value() + boundsIn(scroll->viewport(), control).top());
                QApplication::processEvents();
                if (!check(advancedBody->isVisible() && control->isVisible() && control->height() > 0 &&
                    advancedBody->rect().contains(inBody) && ruleCard->rect().contains(inCard) &&
                    fullyVisibleIn(scroll->viewport(), control),
                    "expanded FPS, subtitles and playlist controls have real geometry and are reachable"))
                {
                    std::cerr << size.width() << ": " << control->metaObject()->className() << ' '
                        << control->objectName().toStdString() << " in body " << inBody.x() << ',' << inBody.y() << ' '
                        << inBody.width() << 'x' << inBody.height() << " / " << advancedBody->width() << 'x'
                        << advancedBody->height() << " card " << ruleCard->width() << 'x' << ruleCard->height()
                        << " in viewport " << fullyVisibleIn(scroll->viewport(), control) << '\n';
                    return 1;
                }
            }
            if (!check(!fps->isEnabled(), "FPS is visible but disabled until a video with usable FPS is parsed")) return 1;
            advanced->click();
        }
        window.resize(window.minimumSize());
        QApplication::processEvents();
        advanced->click();
        const bool initialSubtitle = subtitle->isChecked();
        subtitle->setChecked(!initialSubtitle);
        advanced->click();
        advanced->click();
        if (!check(subtitle->isVisible() && subtitle->isChecked() != initialSubtitle,
            "folding preserves the session value")) return 1;
        subtitle->setChecked(initialSubtitle);
        advanced->click();
        QApplication::processEvents();
        auto* formatToggle = buttonWithText.operator()<QToolButton>(QStringLiteral("当前解析的专业格式"));
        const auto* formatSummary = content->findChild<QLabel*>("selectedFormatLabel");
        auto* formatsTable = content->findChild<QTableWidget*>("formatsTable");
        if (!check(formatToggle && formatSummary && formatsTable && formatSummary->wordWrap() &&
            formatSummary->isVisible() && !formatsTable->isVisible(), "format summary remains visible with the table collapsed")) return 1;
        formatToggle->click();
        QApplication::processEvents();
        const auto* selectBest = buttonWithText.operator()<QPushButton>(QStringLiteral("自动选择最佳格式"));
        const auto* addExact = buttonWithText.operator()<QPushButton>(QStringLiteral("应用所选格式到任务"));
        const auto* horizontal = formatsTable->horizontalScrollBar();
        if (!check(selectBest && addExact && selectBest->isVisible() && addExact->isVisible() && formatsTable->isVisible() &&
            formatSummary->mapTo(content, QPoint{}).y() < selectBest->mapTo(content, QPoint{}).y() &&
            selectBest->mapTo(content, QPoint{}).y() < formatsTable->mapTo(content, QPoint{}).y() &&
            formatsTable->minimumHeight() == 240 && formatsTable->columnCount() == 16 &&
            horizontal->isVisible() && horizontal->maximum() > 0,
            "expanded formats keep the summary and actions above a horizontally scrollable table")) return 1;
        formatsTable->horizontalScrollBar()->setValue(horizontal->maximum());
        if (!check(formatsTable->columnViewportPosition(15) + formatsTable->columnWidth(15) <= formatsTable->viewport()->width(),
            "horizontal scrolling exposes the last format column")) return 1;
        formatToggle->click();
        QApplication::processEvents();
        const auto* controls = pages->currentWidget()->findChild<QFrame*>("homeFixedBar");
        const auto* logButton = window.findChild<QPushButton*>("openRuntimeLogButton");
        if (!check(controls && controls->isVisible() && !scroll->isAncestorOf(controls) &&
            controls->findChildren<QPushButton*>().size() == 2 &&
            !controls->findChild<QLabel*>() && !controls->findChild<QProgressBar*>() &&
            logButton && !controls->isAncestorOf(logButton),
            "fixed footer contains only the two batch controls")) return 1;
        const auto controlsPosition = controls->mapTo(&window, QPoint{});
        scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
        if (!check(controls->mapTo(&window, QPoint{}) == controlsPosition, "scrolling does not move fixed download controls")) return 1;
        scroll->verticalScrollBar()->setValue(0);
        const auto first = navigation->visualItemRect(navigation->item(0));
        const auto last = navigation->visualItemRect(navigation->item(3));
        const auto* sidebar = window.findChild<QFrame*>("workbenchSidebar");
        const auto* brandMark = window.findChild<QLabel*>("workbenchMark");
        const auto* homeTitle = pages->currentWidget()->findChild<QLabel*>("pageTitle");
        const auto* workspaceHeading = sidebar ? sidebar->findChild<QLabel*>("workspaceNavHeading") : nullptr;
        const auto* groupItem = navigation->item(2);
        const auto groupBounds = navigation->visualItemRect(groupItem);
        const QFontMetrics groupMetrics(groupItem->font());
        if (!check(workspaceHeading && navigation->viewport()->rect().contains(groupBounds) &&
            groupBounds.height() >= groupMetrics.height() + 13 &&
            groupBounds.width() >= groupMetrics.horizontalAdvance(QStringLiteral("管理与诊断")) + 20 &&
            navigation->viewport()->mapTo(sidebar, groupBounds.topLeft()).x() == boundsIn(sidebar, workspaceHeading).left(),
            "sidebar heading row fits the separator and text at the same inset as Workspace")) return 1;
        if (!check(sidebar && brandMark && homeTitle && sidebar->isAncestorOf(navigation) && brandMark->isVisible() &&
            sidebar->mapTo(&window, QPoint(sidebar->width(), 0)).x() <= pages->mapTo(&window, QPoint{}).x(),
            "shared workbench shell places the grouped sidebar beside the page stack") ||
            !check(first.bottom() < last.top(), "sidebar rows do not overlap") ||
            !check(navigation->viewport()->rect().contains(first) && navigation->viewport()->rect().contains(last),
                "sidebar items fit fully inside the viewport at minimum size")) return 1;
        if (!check(setLinkInputVisible(window, false) && !input->isVisible() && executionIsEmpty() &&
            navigation->currentRow() == 0 && homeTitle->isVisible(),
            "collapsing Add Links and opening Current Execution keep the same workbench page")) return 1;
        const auto* taskExecution = executionTable;
        auto* taskStatusFilter = content->findChild<QComboBox*>("taskStatusFilter");
        auto* taskScroll = views->findChild<QScrollArea*>("taskScrollArea");
        const auto* recentResult = content->findChild<QPushButton*>("recentBatchResultButton");
        const auto* taskCount = content->findChild<QLabel*>("taskQueueVisibleCount");
        const auto* taskEmptyHint = views->findChild<QLabel*>("taskQueueEmptyHint");
        auto* taskDetail = views->findChild<QLabel*>("taskExecutionDetail");
        const auto* taskCard = views->findChild<QFrame*>("taskQueueCard");
        const auto* detailCard = views->findChild<QFrame*>("taskDetailCard");
        QApplication::processEvents();
        if (!check(taskScroll && taskStatusFilter && taskCount && taskEmptyHint && taskCard && detailCard &&
            recentResult && taskDetail && taskCard->isAncestorOf(taskExecution) && detailCard->isAncestorOf(taskDetail) &&
            !recentResult->isEnabled(), "execution renders a distinct read-only detail card and initially disabled recent result")) return 1;
        if (!check(taskCount->isVisible() && taskEmptyHint->isVisible() && taskStatusFilter->isVisible() &&
            taskCount->text() == QStringLiteral("显示 0 / 共 0 项") &&
            taskEmptyHint->text().contains(QStringLiteral("当前队列为空")) &&
            taskCard->isAncestorOf(taskEmptyHint) && recentResult->isVisible() &&
            boundsIn(content, recentResult).bottom() < boundsIn(content, taskExecution).top(),
            "idle execution exposes its filter, count and queue empty state below the toolbar")) return 1;
        auto* taskViewport = taskScroll->viewport();
        const auto taskRect = [taskViewport, &boundsIn](const QWidget* widget) { return boundsIn(taskViewport, widget); };
        if (!check(taskRect(taskCard).bottom() < taskRect(detailCard).top(),
            "minimum-size execution stacks the list before details")) return 1;
        taskScroll->ensureWidgetVisible(taskDetail, 0, 0);
        scroll->ensureWidgetVisible(taskScroll, 0, 0);
        QApplication::processEvents();
        if (!check(fullyVisibleIn(taskViewport, taskDetail), "stacked execution details can be scrolled into view")) return 1;
        taskScroll->verticalScrollBar()->setValue(0);
        window.resize(1200, 760);
        QApplication::processEvents();
        QStringList taskHeaders;
        for (int col = 0; col < taskExecution->model()->columnCount(); ++col)
            taskHeaders.append(taskExecution->model()->headerData(col, Qt::Horizontal).toString());
        if (!check(taskRect(taskCard).right() < taskRect(detailCard).left() &&
            taskHeaders == QStringList{QStringLiteral("项目"), QStringLiteral("类型"), QStringLiteral("格式策略"), QStringLiteral("状态")} &&
            !taskExecution->isColumnHidden(0) && taskExecution->isColumnHidden(1) && taskExecution->isColumnHidden(2) &&
            !taskExecution->isColumnHidden(3),
            "wide execution keeps project and status beside details, with type and strategy rendered as row metadata")) return 1;
        window.resize(window.minimumSize());
        QApplication::processEvents();
        if (!check(selectQueue(0), "Pending can be restored without changing the sidebar page")) return 1;
        scroll->verticalScrollBar()->setValue(0);
        navigation->setFocus();
        QKeyEvent down(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier);
        QApplication::sendEvent(navigation, &down);
        if (!check(navigation->currentRow() == 1 && pages->currentIndex() == 1, "keyboard navigation goes directly to History")) return 1;
        for (const auto [row, index] : {std::pair{2, 1}, std::pair{3, 2}, std::pair{1, 1}, std::pair{0, 0}})
        {
            const auto position = navigation->visualItemRect(navigation->item(row)).center();
            QMouseEvent click(QEvent::MouseButtonPress, position, navigation->viewport()->mapToGlobal(position),
                Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(navigation->viewport(), &click);
            QMouseEvent release(QEvent::MouseButtonRelease, position, navigation->viewport()->mapToGlobal(position),
                Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(navigation->viewport(), &release);
            QApplication::processEvents();
            if (!check(pages->currentIndex() == index && navigation->currentRow() == (row == 2 ? 1 : row),
                "sidebar clicks open the mapped page and leave the heading inert")) return 1;
            if (row == 2) continue;
            const auto* title = pages->currentWidget()->findChild<QLabel*>("pageTitle");
            if (!check(title && title->isVisible() &&
                title->mapTo(&window, QPoint{}) == homeTitle->mapTo(&window, QPoint{}),
                "workbench, history and settings share the visible heading origin")) return 1;
            if (index == 2)
            {
                QApplication::processEvents();
                auto* settingsPage = pages->currentWidget();
                auto* settings = settingsPage->findChild<QScrollArea*>("settingsScrollArea");
                if (!check(settings && settings->widget(), "settings page remains scrollable")) return 1;
                auto* body = settings->widget();
                const auto* directory = body->findChild<QLineEdit*>("settingsDownloadDirectory");
                const auto* cookieStatus = body->findChild<QLineEdit*>("settingsCookieStatus");
                const QPushButton* browse = nullptr;
                const QPushButton* import = nullptr;
                QPushButton* clear = nullptr;
                for (auto* button : body->findChildren<QPushButton*>())
                {
                    if (button->text() == QStringLiteral("选择目录")) browse = button;
                    if (button->text() == QStringLiteral("从文件导入…")) import = button;
                    if (button->text() == QStringLiteral("清除并删除")) clear = button;
                }
                const QLabel* environment = nullptr;
                const QLabel* warning = nullptr;
                for (auto* label : body->findChildren<QLabel*>())
                {
                    if (label->text() == QStringLiteral("运行环境")) environment = label;
                    if (label->text().startsWith(QStringLiteral("⚠ Cookie"))) warning = label;
                }
                if (!check(directory && cookieStatus && browse && import && clear && environment && warning,
                    "settings exposes its existing directory, login and environment controls")) return 1;
                const auto y = [body](const QWidget* widget) { return widget->mapTo(body, QPoint{}).y(); };
                const auto inViewport = [settings](const QWidget* widget) {
                    return settings->viewport()->rect().contains(
                        QRect(widget->mapTo(settings->viewport(), QPoint{}), widget->size()));
                };
                struct Category { const char* buttonName; const char* cardName; QString title; };
                const Category categories[]{
                    {"settingsJumpDirectory", "settingsDirectoryCard", QStringLiteral("默认下载目录")},
                    {"settingsJumpStartup", "settingsStartupCard", QStringLiteral("启动默认设置")},
                    {"settingsJumpLogin", "settingsLoginCard", QStringLiteral("Cookie / 登录")},
                    {"settingsJumpEnvironment", "settingsEnvironmentCard", QStringLiteral("运行环境")}};
                const auto* categoryBar = settingsPage->findChild<QWidget*>("settingsQuickNav");
                if (!check(categoryBar && !settings->isAncestorOf(categoryBar), "settings categories stay outside the scrolling card")) return 1;
                const auto verifyCategory = [&](int selected) {
                    for (int i = 0; i < 4; ++i)
                    {
                        const auto& category = categories[i];
                        const auto* button = categoryBar->findChild<QPushButton*>(category.buttonName);
                        const auto* card = body->findChild<QFrame*>(category.cardName);
                        if (!button || !button->isCheckable() || !button->isEnabled() || !fullyVisibleIn(settingsPage, button) ||
                            button->text() != category.title || button->isChecked() != (i == selected) ||
                            button->width() < button->fontMetrics().horizontalAdvance(button->text()) + 28 ||
                            !card || card->isVisible() != (i == selected)) return false;
                        if (i == selected)
                        {
                            bool headingVisible = false;
                            for (const auto* heading : card->findChildren<QLabel*>("sectionTitle"))
                                if (heading->text() == category.title && inViewport(heading)) headingVisible = true;
                            if (!headingVisible || settings->verticalScrollBar()->value() != 0) return false;
                        }
                    }
                    return true;
                };
                const auto chooseCategory = [&](int index) {
                    auto* button = categoryBar->findChild<QPushButton*>(categories[index].buttonName);
                    if (!button) return false;
                    button->click();
                    QApplication::processEvents();
                    return verifyCategory(index);
                };
                if (!check(verifyCategory(0) && fullyVisibleIn(settings->viewport(), directory) &&
                    fullyVisibleIn(settings->viewport(), browse) && directory->isReadOnly(),
                    "settings opens with only the read-only directory card selected")) return 1;
                if (!capture("settings.png")) return 1;
                if (!check(chooseCategory(2) && cookieStatus->isReadOnly() &&
                    y(cookieStatus) + cookieStatus->height() <= y(warning) && y(warning) < y(import),
                    "the Login card keeps its read-only status above the warning and actions")) return 1;
                settings->ensureWidgetVisible(clear, 0, 0);
                QApplication::processEvents();
                if (!check(inViewport(clear) && inViewport(import), "both login actions fit when scrolled into view")) return 1;
                if (!check(chooseCategory(3) && inViewport(environment) && chooseCategory(1),
                    "Environment and Startup open their own cards")) return 1;
                auto* save = body->findChild<QPushButton*>("saveStartupDefaults");
                auto* mode = body->findChild<QComboBox*>("startupMode");
                auto* quality = body->findChild<QComboBox*>("startupQuality");
                auto* container = body->findChild<QComboBox*>("startupContainer");
                auto* fpsDefault = body->findChild<QComboBox*>("startupParsedFps");
                auto* languages = body->findChild<QLineEdit*>("startupSubtitleLanguages");
                auto* manual = body->findChild<QCheckBox*>("startupSubtitles");
                auto* automatic = body->findChild<QCheckBox*>("startupAutoSubtitles");
                auto* exclude = body->findChild<QCheckBox*>("startupExcludeChat");
                auto* thumbnail = body->findChild<QCheckBox*>("startupThumbnail");
                auto* metadata = body->findChild<QCheckBox*>("startupMetadata");
                auto* playlist = body->findChild<QCheckBox*>("startupPlaylist");
                auto* limit = body->findChild<QSpinBox*>("startupPlaylistLimit");
                if (!check(save && mode && quality && container && languages && manual && automatic && exclude &&
                    thumbnail && metadata && playlist && limit && fpsDefault, "settings exposes all seven startup groups")) return 1;
                if (!check(mode->currentData().toInt() == 1 && playlist->isChecked() && limit->value() == 2,
                    "settings opens with the same legacy fallback as home")) return 1;
                settings->ensureWidgetVisible(save, 0, 0);
                QApplication::processEvents();
                const auto bounds = [body](const QWidget* widget) {
                    return QRect(widget->mapTo(body, QPoint{}), widget->size());
                };
                if (!check(inViewport(save) &&
                    qMax(bounds(languages).bottom(), bounds(limit).bottom()) < y(save),
                    "startup save follows both option groups and is reachable within its card")) return 1;
                settings->ensureWidgetVisible(mode, 0, 0);
                QApplication::processEvents();
                const auto below = [&bounds](const QWidget* first, const QWidget* second) {
                    return bounds(first).bottom() < bounds(second).top();
                };
                if (!check(inViewport(mode) && below(mode, quality) && below(quality, container) &&
                    below(container, fpsDefault) && below(fpsDefault, manual) && below(languages, playlist) &&
                    below(limit, thumbnail) && below(metadata, save) && settings->horizontalScrollBar()->maximum() == 0,
                    "minimum window stacks format, FPS, subtitles, playlist and post-processing in order")) return 1;
                window.resize(1540, 959);
                QApplication::processEvents();
                QApplication::processEvents();
                if (!check(bounds(languages).right() < bounds(playlist).left() && below(limit, thumbnail) &&
                    y(thumbnail) < y(languages) && settings->horizontalScrollBar()->maximum() == 0,
                    "wide startup layout puts post-processing immediately beneath the playlist group")) return 1;
                window.resize(window.minimumSize());
                QApplication::processEvents();
                QApplication::processEvents();
                for (auto* control : QList<QWidget*>{manual, languages, playlist, limit, fpsDefault})
                {
                    settings->verticalScrollBar()->setValue(bounds(control).top());
                    if (!check(inViewport(control), "each startup group is fully reachable by scrolling")) return 1;
                }
                fpsDefault->setCurrentIndex(fpsDefault->findData(60));
                mode->setCurrentIndex(mode->findData(2));
                quality->setCurrentIndex(quality->findData(720));
                container->setCurrentIndex(container->findData(QStringLiteral("mkv")));
                manual->setChecked(true);
                automatic->setChecked(true);
                exclude->setChecked(true);
                languages->setText(QStringLiteral(" ja "));
                thumbnail->setChecked(true);
                metadata->setChecked(true);
                limit->setValue(7);
                playlist->setChecked(false);

                if (!check(chooseCategory(0) && chooseCategory(2) && chooseCategory(3) && chooseCategory(1) &&
                    mode->currentData().toInt() == 2 && quality->currentData().toInt() == 720 &&
                    container->currentData().toString() == QStringLiteral("mkv") && manual->isChecked() &&
                    automatic->isChecked() && exclude->isChecked() && thumbnail->isChecked() && metadata->isChecked() &&
                    languages->text() == QStringLiteral(" ja ") && !playlist->isChecked() && limit->value() == 7,
                    "switching the selected settings card preserves unsaved startup choices")) return 1;
                QSettings stored;
                const auto oldKeys = stored.allKeys();
                if (!check(!limit->isEnabled() && limit->value() == 7 && !stored.contains("download/startupMode"),
                    "editing leaves persistence untouched and disabling playlist preserves its limit")) return 1;
                QComboBox* homeMode = nullptr;
                for (auto* combo : content->findChildren<QComboBox*>("homeParameterCombo"))
                    if (combo->accessibleName() == QStringLiteral("下载类型")) homeMode = combo;
                settings->ensureWidgetVisible(save, 0, 0);
                QApplication::processEvents();
                if (!check(fullyVisibleIn(settings->viewport(), save), "startup save remains reachable after category changes")) return 1;
                save->click();
                stored.sync();
                const auto savedSubtitle = stored.value("download/startupSubtitles").toMap();
                const auto savedPost = stored.value("download/startupPostProcessing").toMap();
                const auto savedPlaylist = stored.value("download/startupPlaylist").toMap();
                if (!check(homeMode && homeMode->currentData().toInt() == 1 && !subtitle->isChecked() &&
                    stored.value("download/startupMode").toString() == QStringLiteral("audio-only") &&
                    stored.value("download/startupMaxHeight").toInt() == 720 &&
                    stored.value("download/startupContainer").toString() == QStringLiteral("mkv") &&
                    savedSubtitle.value("subtitles").toBool() && savedSubtitle.value("autoSubtitles").toBool() &&
                    savedSubtitle.value("excludeLiveChat").toBool() && savedSubtitle.value("languages").toString() == QStringLiteral("ja") &&
                    savedPost.value("embedThumbnail").toBool() && savedPost.value("embedMetadata").toBool() &&
                    !savedPlaylist.value("allowPlaylist").toBool() && savedPlaylist.value("playlistLimit").toInt() == 7 &&
                    stored.value("download/startupParsedFps").toInt() == 60 && fps->currentData().toInt() == 0 &&
                    stored.value("download/mode").toInt() == 1 && stored.allKeys().size() == oldKeys.size() + 7,
                    "save writes all seven keys without applying changes to the active home")) return 1;
                {
                    YtdlpGuiRelease_2_0 reopened;
                    QComboBox* reopenedMode = nullptr;
                    for (auto* combo : reopened.findChildren<QComboBox*>("homeParameterCombo"))
                        if (combo->accessibleName() == QStringLiteral("下载类型")) reopenedMode = combo;
                    const auto* reopenedFps = reopened.findChild<QComboBox*>("startupParsedFps");
                    if (!check(reopenedMode && reopenedMode->currentData().toInt() == 2 &&
                        reopenedFps && reopenedFps->currentData().toInt() == 60,
                        "a new window initializes home with the saved startup values")) return 1;
                }
                for (const auto& key : stored.allKeys())
                    if (!oldKeys.contains(key)) stored.remove(key);
                stored.sync();
                settings->verticalScrollBar()->setValue(0);
            }
            if (index == 1)
            {
                const auto* page = pages->currentWidget();
                const auto* refresh = page->findChild<QPushButton*>("g4RefreshHistory");
                const auto* enabled = page->findChild<QCheckBox*>("g4HistoryEnabled");
                const auto* details = page->findChild<QPushButton*>("g4HistoryDetailsButton");
                const auto* remove = page->findChild<QPushButton*>("g4HistoryDeleteButton");
                const auto* status = page->findChild<QLabel*>("g4HistoryStatus");
                const auto* history = page->findChild<QTableWidget*>("g4HistoryTable");
                const auto* count = page->findChild<QLabel*>("g4HistoryCount");
                const auto* controlsCard = page->findChild<QFrame*>("g4HistoryControlsCard");
                const auto* listCard = page->findChild<QFrame*>("g4HistoryListCard");
                const auto* detailCard = page->findChild<QFrame*>("g4HistoryDetailCard");
                const auto* detailSummary = page->findChild<QLabel*>("g4HistoryDetailSummary");
                const auto* inlineDetails = page->findChild<QTableWidget*>("g4HistoryInlineDetailsTable");
                if (!check(refresh && enabled && details && remove && status && history && count && controlsCard && listCard &&
                    detailCard && detailSummary && inlineDetails, "regular history retains controls, list and inline detail")) return 1;
                if (!check(controlsCard->isAncestorOf(refresh) && controlsCard->isAncestorOf(enabled) &&
                    listCard->isAncestorOf(status) && listCard->isAncestorOf(history) && listCard->isAncestorOf(count) &&
                    detailCard->isAncestorOf(details) && detailCard->isAncestorOf(remove) &&
                    detailCard->isAncestorOf(detailSummary) && detailCard->isAncestorOf(inlineDetails),
                    "history separates global tools, the list and selected-record details")) return 1;
                const auto bounds = [&boundsIn, page](const QWidget* widget) { return boundsIn(page, widget); };
                for (const auto size : {window.minimumSize(), QSize(1200, 760)})
                {
                    window.resize(size);
                    QApplication::processEvents();
                    QApplication::processEvents();
                    for (const auto* widget : QList<const QWidget*>{controlsCard, listCard, detailCard, refresh, enabled,
                        details, remove, status, history, count, detailSummary})
                        if (!check(fullyVisibleIn(page, widget), "history controls fit in both narrow and wide layouts")) return 1;
                    const bool arranged = size.width() == 1200
                        ? bounds(listCard).right() < bounds(detailCard).left() && bounds(listCard).top() == bounds(detailCard).top()
                        : bounds(listCard).bottom() < bounds(detailCard).top();
                    if (!check(arranged && bounds(controlsCard).bottom() < bounds(listCard).top() &&
                        bounds(refresh).right() < bounds(enabled).left() && bounds(details).right() < bounds(remove).left() &&
                        bounds(count).bottom() < bounds(status).top() && bounds(status).bottom() < bounds(history).top() &&
                        bounds(detailSummary).bottom() < qMin(bounds(details).top(), bounds(remove).top()) &&
                        count->text() == QStringLiteral("0 条记录 · 最新优先") &&
                        history->columnCount() == 3 && history->horizontalScrollBar()->maximum() == 0 &&
                        detailSummary->text() == QStringLiteral("选择一条批次记录以查看详情。") &&
                        !inlineDetails->isVisible() && !details->isEnabled() && !remove->isEnabled(),
                        "history reflows its empty list and detail cards and leaves selection actions inactive")) return 1;
                }
                window.resize(window.minimumSize());
                QApplication::processEvents();
            }
        }
        window.resize(originalSize);
        QApplication::processEvents();
    }
    if (regularMode)
    {
        auto* openTrial = window.findChild<QPushButton*>("openRegularCandidateTrial");
        auto* input = dynamic_cast<UrlInputEdit*>(window.findChild<QPlainTextEdit*>("urlInputEdit"));
        auto* pending = pendingPanel(window);
        if (!check(setLinkInputVisible(window, true) && openTrial && openTrial->isVisible() && openTrial->isEnabled() &&
            input && input->isVisible() && input->isEnabled() && pending &&
            views->widget(0)->isAncestorOf(pending), "regular workbench controls remain wired to the pending view")) return 1;
        const QString url = regularPublic ? "https://playlist.example.test/fixture" : "https://example.invalid/regular-pending";
        input->setPlainText(url);
        QPushButton* add = nullptr;
        for (auto* button : window.findChildren<QPushButton*>())
            if (button->text() == QStringLiteral("添加待执行")) add = button;
        if (!check(add && add->isEnabled(), "regular staging available")) return 1;
        add->click();
        if (!check(pending->urls() == QStringList{url}, "normal input stages in normal list")) return 1;
        FolderReceiver receiver;
        if (normalPublic)
        {
            const auto originalSize = window.size();
            auto* footer = window.findChild<QFrame*>("homeFixedBar");
            auto* batchMenu = scroll->findChild<QToolButton*>("workbenchBatchMenu");
            const auto actionFor = [batchMenu](const QPushButton* button) -> QAction* {
                if (batchMenu && batchMenu->menu())
                    for (auto* action : batchMenu->menu()->actions())
                        if (action->text() == button->text()) return action;
                return nullptr;
            };
            auto* removeAction = actionFor(pending->removeButton);
            auto* clearAction = actionFor(pending->clearButton);
            if (!check(footer && batchMenu && removeAction && clearAction &&
                footer->isAncestorOf(pending->startButton) && !scroll->isAncestorOf(pending->startButton) &&
                setLinkInputVisible(window, false) && !input->isVisible() && input->toPlainText() == url,
                "collapsed input retains its text and the staged Start button belongs to the fixed footer")) return 1;
            pending->table->selectRow(0);
            const auto detailText = pending->detail->text();
            for (const auto size : {QSize(1200, 760), QSize(900, 600), QSize(1200, 760)})
            {
                window.resize(size);
                QApplication::processEvents();
                QApplication::processEvents();
                const auto bounds = [pending](const QWidget* widget) {
                    return QRect(widget->mapTo(pending, QPoint{}), widget->size());
                };
                const auto table = bounds(pending->table);
                const auto detail = bounds(pending->detail);
                if (size.width() == 1200)
                {
                    scroll->verticalScrollBar()->setValue(0);
                    auto* viewport = scroll->viewport();
                    auto* row = pending->table;
                    const QRect firstRow = row->visualItemRect(row->item(0, 0));
                    if (!check(fullyVisibleIn(&window, pending->startButton) &&
                        fullyVisibleIn(viewport, batchMenu) &&
                        viewport->rect().contains(QRect(row->viewport()->mapTo(viewport, firstRow.topLeft()), firstRow.size())),
                        "wide workbench shows the staged controls, first row and fixed Start without scrolling")) return 1;
                }
                else if (!capture("workbench-minimum.png")) return 1;
                const bool arranged = size.width() == 1200 ? table.right() < detail.left() && detail.top() < table.bottom()
                                                          : table.bottom() < detail.top();
                if (!arranged || !pending->rect().contains(detail))
                {
                    std::cerr << "requested=" << size.width() << " window=" << window.width() << " panel=" << pending->width()
                        << "x" << pending->height() << " table=" << table.x() << ',' << table.y() << ',' << table.width() << ',' << table.height()
                        << " detail=" << detail.x() << ',' << detail.y() << ',' << detail.width() << ',' << detail.height() << '\n';
                    return check(false, "workspace geometry follows the requested layout") ? 0 : 1;
                }
                if (!check(pending->urls() == QStringList{url} && pending->table->selectionModel()->isRowSelected(0, {}) &&
                    pending->table->item(0, 2)->checkState() == Qt::Checked && pending->detail->text() == detailText,
                    "reflow preserves staged contents, selection and check state")) return 1;
            }
            const auto secondUrl = QStringLiteral("https://landscape.example.invalid/fixture");
            const auto thirdUrl = QStringLiteral("https://audio-notes.example.invalid/fixture");
            if (!check(pending->append({secondUrl, thirdUrl}), "three synthetic inputs for the layout comparison")) return 1;
            pending->table->item(2, 2)->setCheckState(Qt::Unchecked);
            auto* search = scroll->findChild<QLineEdit*>("workbenchTaskSearch");
            if (!check(search && search->isVisible(), "workbench exposes the pending task search")) return 1;
            search->setText(QStringLiteral("LANDSCAPE"));
            if (!check(pending->table->isRowHidden(0) && !pending->table->isRowHidden(1) && pending->table->isRowHidden(2) &&
                pending->urls() == QStringList{url, secondUrl, thirdUrl} &&
                pending->table->item(0, 2)->checkState() == Qt::Checked && pending->table->item(2, 2)->checkState() == Qt::Unchecked,
                "case-insensitive pending search matches a source hostname without changing order or checks")) return 1;
            search->setText(QStringLiteral("/fixture"));
            if (!check(pending->table->isRowHidden(0) && pending->table->isRowHidden(1) && pending->table->isRowHidden(2),
                "pending search does not match raw URL paths")) return 1;
            search->clear();
            if (!check(!pending->table->isRowHidden(0) && !pending->table->isRowHidden(2),
                "clearing search restores all pending rows")) return 1;
            pending->table->selectRow(0);
            pending->table->setFocus();
            QApplication::processEvents();
            scroll->verticalScrollBar()->setValue(0);
            if (!capture("workbench.png")) return 1;
            if (!captureDirectory.isEmpty())
            {
                const auto previousSize = window.size();
                sizeForTargetCapture();
                if (!check(pending->table->rowCount() == 3 && pending->table->selectionModel()->isRowSelected(0, {}),
                    "target crop has three synthetic pending rows with the first selected") ||
                    !capture("workbench-target-pending.png", targetCaptureSize)) return 1;
                window.resize(previousSize);
                QApplication::processEvents();
                QApplication::processEvents();
            }
            QToolButton* formats = nullptr;
            for (auto* toggle : scroll->findChildren<QToolButton*>())
                if (toggle->text() == QStringLiteral("当前解析的专业格式")) formats = toggle;
            if (!formats) return 1;
            // Flush pending relayouts from staging/search (and optional screenshot resize) before the baseline.
            QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
            QApplication::processEvents();
            QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
            const auto queueSize = views->size();
            const auto tableSize = pending->table->size();
            const auto oldFooter = footer->mapTo(&window, QPoint{});
            formats->click();
            QApplication::processEvents();
            if (views->size() != queueSize || pending->table->size() != tableSize)
                std::cerr << "format reflow: queue " << queueSize.width() << 'x' << queueSize.height() << " -> "
                          << views->width() << 'x' << views->height() << ", table " << tableSize.width() << 'x' << tableSize.height()
                          << " -> " << pending->table->width() << 'x' << pending->table->height() << '\n';
            if (!check(formats->isChecked() && views->size() == queueSize && pending->table->size() == tableSize &&
                footer->mapTo(&window, QPoint{}) == oldFooter && pending->table->selectionModel()->isRowSelected(0, {}),
                "opening professional formats preserves task block geometry, selection and fixed footer")) return 1;
            if (!capture("workbench-formats-open.png")) return 1;
            formats->click();
            QApplication::processEvents();
            scroll->verticalScrollBar()->setValue(0);
            const auto* viewport = scroll->viewport();
            if (!check(fullyVisibleIn(viewport, pendingTab) && fullyVisibleIn(viewport, executionTab) &&
                fullyVisibleIn(viewport, pending->detail), "both queue tabs and staged details fit in the wide first screen")) return 1;
            const auto checkStagedPosition = [&](QWidget* anchor, const auto& click) {
                const bool fixed = anchor == pending->startButton;
                if (!fixed) scroll->ensureWidgetVisible(anchor, 0, 0);
                QApplication::processEvents();
                const auto before = scroll->verticalScrollBar()->value();
                const auto position = anchor->mapTo(&window, QPoint{});
                click();
                QApplication::processEvents();
                return scroll->verticalScrollBar()->value() == qMin(before, scroll->verticalScrollBar()->maximum()) &&
                    fullyVisibleIn(fixed ? footer : viewport, anchor) && (!fixed || anchor->mapTo(&window, QPoint{}) == position);
            };
            const auto triggerBatchMenuAction = [batchMenu](QAction* action) {
                // Let the real menu refresh its actions, then choose one without a desktop mouse.
                QTimer::singleShot(0, batchMenu, [batchMenu, action] {
                    batchMenu->menu()->close();
                    if (action->isEnabled()) action->trigger();
                });
                batchMenu->showMenu();
            };
            const auto chooseParse = [&](const char* button, bool cookieAvailable, const auto& action) {
                bool sawChoice = false;
                QTimer answer;
                QObject::connect(&answer, &QTimer::timeout, &window, [&] {
                    auto* dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
                    if (!dialog || dialog->objectName() != QStringLiteral("pendingInspectionLogin")) return;
                    auto* anonymous = dialog->findChild<QPushButton*>("pendingInspectionAnonymous");
                    auto* imported = dialog->findChild<QPushButton*>("pendingInspectionImported");
                    sawChoice = anonymous && anonymous->isEnabled() && imported && imported->isEnabled() == cookieAvailable;
                    answer.stop();
                    auto* selected = button ? dialog->findChild<QPushButton*>(button) : dialog->button(QMessageBox::Cancel);
                    if (selected && selected->isEnabled()) selected->click();
                    else dialog->reject();
                });
                answer.start(10);
                action();
                return sawChoice;
            };
            {
                pending->clear();
                const QStringList tasks{"https://example.invalid/issue1-slow", "https://example.invalid/issue1-first",
                    "https://example.invalid/issue1-second", "https://example.invalid/issue1-failure",
                    "https://example.invalid/issue1-unchecked"};
                if (!check(setLinkInputVisible(window, true), "link dialog opens for parse fixture")) return 1;
                input->setPlainText(tasks.join(u'\n'));
                add->click();
                if (!check(!input->isVisible() && pending->urls() == tasks &&
                    setLinkInputVisible(window, true), "dialog stages all links and closes")) return 1;
                window.findChild<QPushButton*>("workbenchClearLinks")->click();
                if (!check(input->toPlainText().isEmpty() && pending->urls() == tasks &&
                    setLinkInputVisible(window, false), "clearing the link draft leaves staged rows intact")) return 1;

                pending->table->item(4, 2)->setCheckState(Qt::Unchecked);
                pending->table->selectRow(1);
                const auto checkBoxCell = pending->table->visualItemRect(pending->table->item(0, 2));
                pending->table->selectRow(0);
                if (!check(checkBoxCell == pending->table->visualItemRect(pending->table->item(0, 2)) &&
                    pending->table->horizontalHeader()->visualIndex(2) == 0,
                    "pending highlight preserves checkbox geometry in the first column")) return 1;
                auto* tableViewport = pending->table->viewport();
                const QPoint center = checkBoxCell.center();
                const auto clickCell = [&](const QPoint& center) {
                    QMouseEvent click(QEvent::MouseButtonPress, center, tableViewport->mapToGlobal(center),
                        Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QApplication::sendEvent(tableViewport, &click);
                    QMouseEvent release(QEvent::MouseButtonRelease, center, tableViewport->mapToGlobal(center),
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                    QApplication::sendEvent(tableViewport, &release);
                };
                clickCell(center);
                if (!check(pending->table->item(0, 2)->checkState() == Qt::Unchecked,
                    "the centered indicator toggles the checkbox via mouse input")) return 1;
                clickCell(center);
                for (int column : {0, 1})
                {
                    const auto* item = pending->table->item(1, column);
                    const auto rect = pending->table->visualItemRect(item);
                    clickCell(QPoint(rect.left() + 7, rect.center().y()));
                    if (!check(!item->flags().testFlag(Qt::ItemIsUserCheckable) &&
                        !item->data(Qt::CheckStateRole).isValid() && pending->selectedRow() == 1 &&
                        pending->table->item(1, 2)->checkState() == Qt::Checked,
                        "text cells select the row without check indicators or check changes")) return 1;
                }
                pending->table->selectRow(0);
                const auto* menu = batchMenu->menu();
                QAction* parse = nullptr;
                for (auto* action : menu->actions())
                    if (action->text() == QStringLiteral("解析所选视频")) parse = action;
                if (!check(parse, "batch menu has parse action")) return 1;
                if (!check(chooseParse(nullptr, false, [&] { pending->precheckButton->click(); }) &&
                    pending->inspection(0)->state == PendingBatchPanel::ParseState::Unparsed,
                    "cancel and unavailable Cookie leave pending rows untouched")) return 1;
                if (!check(chooseParse("pendingInspectionAnonymous", false, [&] { triggerBatchMenuAction(parse); }),
                    "batch action offers anonymous parsing")) return 1;
                using State = PendingBatchPanel::ParseState;
                if (!check(pending->inspection(0)->state == State::Parsing && pending->cancelCheckButton->isEnabled() && !openTrial->isEnabled(),
                    "checked parsing starts in table order")) return 1;
                pending->table->selectRow(1);
                if (!check(!pending->cancelCheckButton->isEnabled(), "stop is scoped to the active row")) return 1;
                pending->table->selectRow(0);
                pending->cancelCheckButton->click();
                const auto awaitParse = [&](int row, State state, bool idle = true) {
                    QEventLoop loop;
                    QTimer poll;
                    QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
                        if (pending->inspection(row)->state == state && (!idle || pending->precheckButton->isEnabled())) loop.quit();
                    });
                    QTimer::singleShot(4000, &loop, &QEventLoop::quit);
                    poll.start(10);
                    loop.exec();
                    return pending->inspection(row)->state == state && (!idle || pending->precheckButton->isEnabled());
                };
                if (!check(awaitParse(3, State::Failed) && pending->inspection(0)->state == State::Stopped &&
                    pending->inspection(1)->state == State::Parsed && pending->inspection(2)->state == State::Parsed &&
                    pending->inspection(4)->state == State::Unparsed && executionTable->model()->rowCount() == 0 && openTrial->isEnabled(),
                    "batch parse continues after a stopped item and leaves unchecked links and execution untouched")) return 1;
                auto* formatTable = window.findChild<QTableWidget*>("formatsTable");
                const auto matchesFormat = [&](const QString& id) {
                    return formatTable && formatTable->rowCount() == 1 && formatTable->item(0, 0)->text() == id;
                };
                pending->table->selectRow(1);
                if (!check(matchesFormat("first") && pending->formatButton->isEnabled(), "first task loads its own formats")) return 1;
                if (!capture("workbench-parse-status.png")) return 1;
                pending->table->selectRow(2);
                if (!check(matchesFormat("second"), "switching tasks loads the second task's formats")) return 1;
                pending->table->selectRow(4);
                if (!check(formatTable->rowCount() == 0 && !pending->formatButton->isEnabled(),
                    "unparsed selection cannot use previous formats")) return 1;
                pending->table->selectRow(1);
                if (!chooseParse("pendingInspectionAnonymous", false, [&] { pending->precheckButton->click(); })) return 1;
                if (!check(awaitParse(1, State::Parsed) && matchesFormat("first"), "detail parse refreshes only the selected task")) return 1;
                auto* allowPlaylist = window.findChild<QCheckBox*>("workbenchPlaylistCheck");
                if (!check(allowPlaylist && allowPlaylist->isChecked(), "ordinary playlist rule remains on")) return 1;
                for (auto* button : scroll->findChildren<QPushButton*>())
                    if (button->text() == QStringLiteral("应用所选格式到任务")) button->click();
                if (!check(pending->urls() == tasks && pending->exactFormatId(1) == "first" &&
                    pending->exactFormatId(2).isEmpty() && allowPlaylist->isChecked(),
                    "applying a single-video format updates the task without changing the general playlist rule")) return 1;
                const QStringList categories{QStringLiteral("网络错误或超时"), QStringLiteral("需要登录或权限不足"),
                    QStringLiteral("无可用格式"), QStringLiteral("原因未确认")};
                const auto taskShowsFailure = [&](int row, const QString& category) {
                    pending->table->selectRow(row);
                    return pending->inspection(row)->state == State::Failed &&
                        pending->detail->text().endsWith(QStringLiteral("失败原因：") + category) &&
                        pending->detail->toolTip().contains(category) &&
                        !pending->detail->toolTip().contains("issue9-fictional");
                };
                const auto noCredentialInLog = [&] {
                    const auto* log = window.findChild<QPlainTextEdit*>("runtimeLogOutput");
                    if (!log) return false;
                    const auto text = log->toPlainText();
                    return text.contains(categories.at(1)) && !text.contains("issue9-fictional") &&
                        !text.contains("fixture-borrowed-path") && !text.contains("[返回/解析 stderr]");
                };
                pending->table->selectRow(0);
                if (!check(pending->detail->text().contains(QStringLiteral("已停止")) &&
                    !pending->detail->text().contains(QStringLiteral("失败原因")), "stopped row has no failure diagnosis")) return 1;

                const QStringList diagnosisTasks{"https://example.invalid/issue9-network", "https://example.invalid/issue9-login",
                    "https://example.invalid/issue9-formats", "https://example.invalid/issue9-unknown", tasks.at(1)};
                pending->clear();
                if (!pending->append(diagnosisTasks)) return 1;
                for (int row = 0; row < categories.size(); ++row)
                {
                    pending->table->selectRow(row);
                    if (!check(chooseParse("pendingInspectionAnonymous", false, [&] { pending->precheckButton->click(); }) &&
                        awaitParse(row, State::Failed) && taskShowsFailure(row, categories.at(row)),
                        "manual single task displays its typed, credential-free failure")) return 1;
                }
                pending->clear();
                if (!pending->append(diagnosisTasks)) return 1;
                pending->table->selectRow(0);
                if (!check(chooseParse("pendingInspectionAnonymous", false, [&] { triggerBatchMenuAction(parse); }) &&
                    awaitParse(4, State::Parsed), "checked batch settles mixed failures and success")) return 1;
                for (int row : {2, 0, 3, 1})
                    if (!check(taskShowsFailure(row, categories.at(row)), "switching rows shows each original batch result")) return 1;
                pending->table->selectRow(4);
                if (!check(matchesFormat("first") && !pending->detail->text().contains(QStringLiteral("失败原因")) &&
                    noCredentialInLog(), "successful row and runtime log do not expose failed tool output")) return 1;
#ifdef Q_OS_WIN
                // Legacy DPAPI format is accepted by production. The fixture uses no real account or network.
                QByteArray plain("issue3-fictional-jar");
                DATA_BLOB payload{static_cast<DWORD>(plain.size()), reinterpret_cast<BYTE*>(plain.data())};
                DATA_BLOB encrypted{};
                if (!CryptProtectData(&payload, L"Offline fixture", nullptr, nullptr, nullptr,
                    CRYPTPROTECT_UI_FORBIDDEN, &encrypted)) return 1;
                const QByteArray ciphertext(reinterpret_cast<const char*>(encrypted.pbData), encrypted.cbData);
                LocalFree(encrypted.pbData);
                QFile fixtureCookie(QSettings().value("cookies/dataFile").toString());
                if (!fixtureCookie.open(QIODevice::WriteOnly | QIODevice::NewOnly) ||
                    fixtureCookie.write(ciphertext) != ciphertext.size()) return 1;
                fixtureCookie.close();

                pending->clear();
                if (!pending->append({"https://example.invalid/issue3-first", "http://example.invalid/issue3-http",
                    "https://example.invalid/issue3-second", "https://example.invalid/issue3-slow"})) return 1;
                pending->table->selectRow(0);
                if (!check(chooseParse("pendingInspectionImported", true, [&] { pending->precheckButton->click(); }) &&
                    awaitParse(0, State::Parsed) && pending->inspection(0)->cookieRevision.has_value() &&
                    matchesFormat("cookie-first") && !QSettings().contains("cookies/tempDir"),
                    "single login parse uses a temporary Cookie and records its provenance")) return 1;
                for (auto* button : scroll->findChildren<QPushButton*>())
                    if (button->text() == QStringLiteral("应用所选格式到任务")) button->click();
                const auto requestStart = pending->requestStart;
                bool exactKeepsLogin = false;
                pending->requestStart = [&](const QList<PendingDownloadItem>& items) {
                    if (items.isEmpty() || !items.first().exactRequest) return false;
                    const auto exact = std::get<DownloadRequests::ExactSelection>(items.first().exactRequest->selection());
                    exactKeepsLogin = exact.formatId == "cookie-first" &&
                        exact.importedCookieRevision == pending->inspection(0)->cookieRevision;
                    return false;
                };
                pending->startButton->click();
                pending->requestStart = requestStart;
                if (!check(exactKeepsLogin, "exact format snapshot carries the selected row's Cookie revision")) return 1;
                if (!check(chooseParse("pendingInspectionImported", true, [&] { triggerBatchMenuAction(parse); }) &&
                    awaitParse(3, State::Parsing, false) &&
                    pending->inspection(1)->state == State::Failed && pending->inspection(2)->state == State::Parsed &&
                    pending->inspection(2)->cookieRevision.has_value() && pending->inspection(3)->state == State::Parsing,
                    "Cookie batch visits HTTPS rows and rejects HTTP without downgrade")) return 1;
                pending->table->selectRow(3);
                const auto activeTemp = QSettings().value("cookies/tempDir").toString();
                if (!check(!activeTemp.isEmpty() && QDir(activeTemp).exists(), "Cookie survives until active child stops")) return 1;
                pending->cancelCheckButton->click();
                if (!check(awaitParse(3, State::Stopped) && !QDir(activeTemp).exists() &&
                    !QSettings().contains("cookies/tempDir"), "stop removes the temporary Cookie")) return 1;
                if (!pending->append({"https://example.invalid/issue9-login"})) return 1;
                pending->table->selectRow(4);
                if (!check(chooseParse("pendingInspectionImported", true, [&] { pending->precheckButton->click(); }) &&
                    awaitParse(4, State::Failed) && taskShowsFailure(4, categories.at(1)) && noCredentialInLog() &&
                    !QSettings().contains("cookies/tempDir"), "imported Cookie failure remains typed and private after cleanup")) return 1;
                pending->table->selectRow(0);
                if (!check(chooseParse("pendingInspectionAnonymous", true, [&] { pending->precheckButton->click(); }) &&
                    awaitParse(0, State::Parsed) && !pending->inspection(0)->cookieRevision &&
                    matchesFormat("anonymous-first") && fixtureCookie.remove(),
                    "anonymous choice ignores the saved Cookie and replaces only the selected row result")) return 1;
#endif
                pending->clear();
                if (!check(pending->append({url, secondUrl, thirdUrl}), "restore ordinary staging fixture")) return 1;
                pending->table->item(2, 2)->setCheckState(Qt::Unchecked);
                input->setPlainText(url);
                scroll->verticalScrollBar()->setValue(0);
            }
            for (int row : {2, 1})
            {
                pending->table->selectRow(row);
                const auto previousCount = pending->urls().size();
                if (!check(checkStagedPosition(batchMenu, [&] { triggerBatchMenuAction(removeAction); }) &&
                    pending->urls().size() == previousCount - 1,
                    "removing staged rows through the batch menu does not jump away from the staging actions")) return 1;
            }
            const auto stagedBefore = pending->urls();
            const auto confirmClear = pending->confirmClear;
            bool dismissedClear = false;
            pending->confirmClear = [&dismissedClear](qsizetype) { dismissedClear = true; return false; };
            const bool stayedOnClear = checkStagedPosition(batchMenu, [&] { triggerBatchMenuAction(clearAction); });
            pending->confirmClear = confirmClear;
            bool dismissedStart = false;
            const bool stayedOnStart = checkStagedPosition(pending->startButton, [&] {
                QTimer::singleShot(0, &window, [&] {
                    if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget()))
                    {
                        dismissedStart = true;
                        dialog->reject();
                    }
                });
                pending->startButton->click();
            });
            if (!check(stayedOnClear && dismissedClear && stayedOnStart && dismissedStart && pending->urls() == stagedBefore,
                "cancelling clear or batch confirmation retains the staged rows and viewport")) return 1;
            pending->table->clearSelection();
            window.resize(originalSize);
            if (!check(setLinkInputVisible(window, true) && input->toPlainText() == url,
                "reopening Add Links restores the editor for further work")) return 1;
            if (!setLinkInputVisible(window, false)) return 1;
            auto* folder = window.findChild<QPushButton*>("openHomeOutputFolder");
            if (!check(folder && folder->isEnabled(), "existing ordinary output can be opened")) return 1;
            QDesktopServices::setUrlHandler("file", &receiver, "capture");
            folder->click();
            QDesktopServices::unsetUrlHandler("file");
            if (!check(receiver.last.isLocalFile() && receiver.last.toLocalFile() == QDir(output->path()).filePath("legacy"),
                "home sends its displayed ordinary output to the file manager")) return 1;
        }
        bool completed = false;
        QTimer::singleShot(0, &window, [&] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dialog) return;
            auto* expand = dialog->findChild<QPushButton*>("expandPlaylistFixture");
            auto* confirm = dialog->findChild<QPushButton*>("confirmPlaylistSnapshot");
            auto* preview = dialog->findChild<QPushButton*>("previewPlaylistCandidates");
            auto* rows = dialog->findChild<QTableWidget*>("playlistFixtureRows");
            if (!expand || !confirm || !preview || !rows || !dialog->isModal()) { dialog->reject(); return; }
            if (regularPublic)
            {
                auto* input = dialog->findChild<QLineEdit*>("publicPlaylistExpansionUrl");
                if (!input) { dialog->reject(); return; }
                input->setText("https://space.bilibili.com/123/lists/459?type=season");
                QTimer::singleShot(0, dialog, [] {
                    if (auto* modal = QApplication::activeModalWidget())
                        if (auto* allow = modal->findChild<QPushButton*>("allowPublicPlaylistExpansion")) allow->click();
                });
            }
            expand->click();
            auto* wait = new QTimer(dialog);
            QObject::connect(wait, &QTimer::timeout, dialog, [&, dialog, wait, confirm, preview, rows] {
                if (regularPublic ? rows->rowCount() != 3 : !confirm->isEnabled()) return;
                wait->stop();
                if (regularPublic) rows->item(2, 0)->setCheckState(Qt::Checked);
                else for (int i = 1; i < rows->rowCount(); ++i) rows->item(i, 0)->setCheckState(Qt::Unchecked);
                QTimer::singleShot(0, dialog, [] {
                    if (auto* modal = QApplication::activeModalWidget())
                        if (auto* accept = modal->findChild<QPushButton*>("acceptPlaylistSnapshotPreview")) accept->click();
                });
                confirm->click();
                QTimer::singleShot(0, dialog, [&] {
                    auto* execution = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                    if (!execution || execution == dialog) return;
                    auto* start = execution->findChild<QPushButton*>("startCandidateDownload");
                    auto* results = execution->findChild<QTableWidget*>("candidateDownloadRows");
                    auto* folder = execution->findChild<QLabel*>("candidateDownloadFolder");
                    auto* openFolder = execution->findChild<QPushButton*>("openCandidateOutputFolder");
                    if (!start || !results || !folder || !openFolder || openFolder->isEnabled() || results->rowCount() != 1)
                    { execution->reject(); return; }
                    start->click();
                    auto* observe = new QTimer(execution);
                    QObject::connect(observe, &QTimer::timeout, execution, [&, execution, results, folder, openFolder] {
                        if (results->item(0, 3)->text() != QStringLiteral("已保存")) return;
                        const QDir batch(folder->text());
                        receiver.last = QUrl{};
                        QDesktopServices::setUrlHandler("file", &receiver, "capture");
                        openFolder->click();
                        QDesktopServices::unsetUrlHandler("file");
                        completed = openFolder->isEnabled() && receiver.last.isLocalFile() &&
                            receiver.last.toLocalFile() == batch.absolutePath() && QFileInfo(batch.absolutePath()).canonicalPath() == app.property("r08CandidateOutputParent").toString() &&
                            batch.exists(regularPublic ? QStringLiteral("final/试用片段 [BV0000000002].mp4") :
                                QStringLiteral("final/Synthetic [BV1234567890].mp4")) && !batch.exists("attempt-2");
                        execution->reject();
                    });
                    observe->start(20);
                    QTimer::singleShot(5000, execution, &QDialog::reject);
                });
                preview->click();
                dialog->reject();
            });
            wait->start(20);
            QTimer::singleShot(8000, dialog, &QDialog::reject);
        });
        openTrial->click();
        if (!check(completed && pending->urls() == QStringList{url} && add->isEnabled(), "trial preserves normal pending item and can only save to its own directory")) return 1;
        if (!check(executionIsEmpty(), "trial does not enter the regular execution queue")) return 1;
        auto* recent = pages->currentWidget()->findChild<QPushButton*>("recentBatchResultButton");
        if (!check(recent && recent->isVisible() && !recent->isEnabled(), "R08 candidate alone does not produce a recent batch result")) return 1;
        if (!check(selectQueue(0) && pending->table->isVisible() && pending->urls() == QStringList{url},
            "returning to Pending retains the ordinary staged input")) return 1;
        if (!regularPublic) return 0;
        QPushButton* stage = nullptr;
        for (auto* button : window.findChildren<QPushButton*>())
            if (button->text() == QStringLiteral("添加待执行")) stage = button;
        if (!setLinkInputVisible(window, true)) return 1;
        input->setPlainText(QStringLiteral("https://playlist.example.test/g4-partial"));
        if (!stage || !stage->isEnabled()) return 1;
        stage->click();
        auto* batch = pending->startButton;
        if (!check(batch->isVisible() && batch->isEnabled(), "staging enables Start in the fixed footer")) return 1;
        const QDir run(output->path());
        const QDir candidates(app.property("r08CandidateOutputParent").toString());
        const auto before = candidates.entryList({"MediaDownloader-R08-*"}, QDir::Dirs);
        bool busyDisabled = false;
        bool showedExecution = false;
        bool executionSelectionStable = false;
        bool success = false;
        const bool captureExecution = !captureDirectory.isEmpty();
        const auto beforeExecutionCapture = window.size();
        if (captureExecution)
        {
            if (!check(setLinkInputVisible(window, false), "collapse link input for running fixture crop")) return 1;
            sizeForTargetCapture();
        }
        bool executionCaptureAttempted = false, executionCaptureSaved = false;
        QEventLoop batchLoop;
        QTimer monitor;
        QObject::connect(&monitor, &QTimer::timeout, &batchLoop, [&] {
            if (!openTrial->isEnabled()) busyDisabled = true;
            if (views->currentIndex() == 1 && executionTab->isChecked() && executionTable->model()->rowCount() > 0)
            {
                showedExecution = true;
                if (!executionSelectionStable && !QApplication::activeModalWidget())
                {
                    const auto cell = executionTable->model()->index(0, 0);
                    const QRect before = executionTable->visualRect(cell);
                    executionTable->selectRow(0);
                    executionSelectionStable = before.isValid() && before == executionTable->visualRect(cell);
                    executionTable->clearSelection();
                    executionSelectionStable &= before == executionTable->visualRect(cell);
                }
                if (captureExecution && !executionCaptureAttempted && !QApplication::activeModalWidget())
                {
                    // Capture only after the production UI has consumed the controlled process progress record.
                    const auto* status = window.findChild<QLabel*>("downloadStatusLabel");
                    for (const auto* engine : window.findChildren<YtDlpDownloadEngine*>())
                    {
                        if (engine->state() != DownloadState::Downloading || !status || !status->text().endsWith(QStringLiteral("42%"))) continue;
                        executionCaptureAttempted = true;
                        executionTable->selectRow(0);
                        executionCaptureSaved = capture("workbench-target-execution.png", targetCaptureSize);
                        break;
                    }
                }
            }
            if (auto* modal = QApplication::activeModalWidget())
            {
                if (auto* box = qobject_cast<QMessageBox*>(modal))
                {
                    success = box->windowTitle() == QStringLiteral("批量下载结束") &&
                        box->text().contains(QStringLiteral("成功 1 个，失败 1 个")) &&
                        box->text().contains(QStringLiteral("成功：1\n失败：2")) &&
                        box->text().contains(QStringLiteral("成功链接记录路径 2 条")) &&
                        box->text().contains(QStringLiteral("失败链接中有 1 个报告过最终路径，记录 1 条")) &&
                        box->text().contains(QStringLiteral("有报告 1 个，无报告 0 个")) &&
                        box->text().contains(QStringLiteral("本地路径核对：找到 3 条，未找到 0 条，未核对 0 条。找到不代表本次新建。")) &&
                        !box->text().contains(QStringLiteral("Legacy [video1].mp4")) && !box->text().contains(url);
                    box->accept();
                    batchLoop.quit();
                }
                else for (auto* button : modal->findChildren<QPushButton*>())
                    if (button->text() == QStringLiteral("开始下载") && button->isEnabled()) { button->click(); break; }
            }
        });
        monitor.start(5);
        QTimer::singleShot(8000, &batchLoop, &QEventLoop::quit);
        batch->click();
        if (!success) batchLoop.exec();
        monitor.stop();
        if (captureExecution)
        {
            if (!check(executionCaptureSaved, "target crop was saved while the controlled batch was downloading")) return 1;
            window.resize(beforeExecutionCapture);

        }
        if (!check(showedExecution && executionSelectionStable && selectQueue(1) && recent->isVisible() && recent->isEnabled(),
            "execution selection preserves cell geometry and completion enables its read-only result")) return 1;
        const auto verifyRecent = [&] {
            bool verified = false;
            QTimer::singleShot(0, &window, [&] {
                auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (!dialog) return;
                const auto* table = dialog->findChild<QTableWidget*>("recentBatchResultTable");
                const auto text = [table](int r, int c) { const auto* cell = table->item(r, c); return cell ? cell->text() : QString{}; };
                verified = table && table->rowCount() == 2 && table->columnCount() == 6 &&
                    table->editTriggers() == QAbstractItemView::NoEditTriggers && dialog->windowTitle().contains("#1") &&
                    text(0, 0) == "1" && text(0, 1) == QStringLiteral("成功") && text(0, 2) == "2" && text(0, 3) == "2" &&
                    text(1, 0) == "2" && text(1, 1) == QStringLiteral("失败") && text(1, 2) == "1" && text(1, 3) == "1";
                dialog->accept();
            });
            recent->click();
            return verified;
        };
        if (!check(verifyRecent() && verifyRecent(), "read-only rows remain available after queue release and reopening")) return 1;
        if (normalPublic)
        {
            const auto verifyHistory = [&](YtdlpGuiRelease_2_0& main) {
                const auto* table = main.findChild<QTableWidget*>("g4HistoryTable");
                return table && table->rowCount() == 1 && table->item(0, 0) && table->item(0, 1) &&
                    table->item(0, 0)->text() == "1" && table->item(0, 1)->text() == "1" &&
                    table->editTriggers() == QAbstractItemView::NoEditTriggers;
            };
            if (!check(verifyHistory(window), "one ordinary mixed batch is recorded")) return 1;
            YtdlpGuiRelease_2_0 reopened;
            const auto* recentAfterReload = reopened.findChild<QPushButton*>("recentBatchResultButton");
            if (!check(verifyHistory(reopened) && recentAfterReload && !recentAfterReload->isEnabled(), "history reload is separate from recent result")) return 1;
            auto* history = window.findChild<QTableWidget*>("g4HistoryTable");
            auto* refresh = window.findChild<QPushButton*>("g4RefreshHistory");
            if (!check(refresh && BatchHistory::append(run.filePath("history"), {2, 0}).status == BatchHistory::Status::Ok,
                "independent writer appends a history record")) return 1;
            navigation->setCurrentRow(1);
            QApplication::processEvents();
            const auto* status = window.findChild<QLabel*>("g4HistoryStatus");
            const auto* count = window.findChild<QLabel*>("g4HistoryCount");
            if (!check(history->rowCount() == 2 && history->item(0, 0)->text() == "2" && status && !status->isVisible() &&
                count && count->isVisible() && count->text() == QStringLiteral("2 条记录 · 最新优先"),
                "successful history refresh shows newest-first rows and count without a busy notice")) return 1;
            if (!run.mkdir("invalid-history")) return 1;
            QFile invalidHistory(run.filePath("invalid-history/batch-history.json"));
            if (!invalidHistory.open(QIODevice::WriteOnly | QIODevice::NewOnly) || invalidHistory.write("{") != 1) return 1;
            invalidHistory.close();
            app.setProperty("g4BatchHistoryDirectory", run.filePath("invalid-history"));
            refresh->click();
            const bool reportsReadError = history->rowCount() == 0 && !count->isVisible() && status->isVisible() &&
                status->text() == QStringLiteral("历史数据损坏，已保留原记录。");
            app.setProperty("g4BatchHistoryDirectory", run.filePath("history"));
            refresh->click();
            if (!check(reportsReadError && count->isVisible() && !status->isVisible() && history->rowCount() == 2,
                "read error hides the count and successful refresh restores the list")) return 1;
            auto* details = window.findChild<QPushButton*>("g4HistoryDetailsButton");
            const auto* inlineDetails = window.findChild<QTableWidget*>("g4HistoryInlineDetailsTable");
            const auto* detailSummary = window.findChild<QLabel*>("g4HistoryDetailSummary");
            if (!check(details && !details->isEnabled() && detailSummary && inlineDetails && !inlineDetails->isVisible() &&
                inlineDetails->rowCount() == 0, "refresh clears detail selection and its inline rows")) return 1;
            history->setCurrentCell(0, 0);
            if (!check(history->item(0, 2)->text() == QStringLiteral("仅摘要") && !details->isEnabled() &&
                detailSummary->text() == QStringLiteral("成功 2 · 失败 0 · 仅摘要") && !inlineDetails->isVisible(),
                "summary-only row shows counts without per-link detail or a detail action")) return 1;
            history->setCurrentCell(1, 0);
            const auto verifyDetails = [](const QTableWidget* table) {
                if (!table || table->rowCount() != 2 || table->columnCount() != 6 ||
                    table->editTriggers() != QAbstractItemView::NoEditTriggers) return false;
                const auto text = [table](int r, int c) { const auto* cell = table->item(r, c); return cell ? cell->text() : QString{}; };
                return text(0, 0) == "1" && text(0, 1) == QStringLiteral("成功") && text(0, 2) == "2" && text(0, 3) == "2" &&
                    text(1, 0) == "2" && text(1, 1) == QStringLiteral("失败") && text(1, 2) == "1" && text(1, 3) == "1";
            };
            const auto originalSize = window.size();
            for (const auto size : {QSize(1200, 760), window.minimumSize()})
            {
                window.resize(size);
                QApplication::processEvents();
                QApplication::processEvents();
                if (!check(details->isEnabled() && fullyVisibleIn(pages->currentWidget(), inlineDetails) &&
                    inlineDetails->viewport()->height() > 0 && detailSummary->text() == QStringLiteral("成功 1 · 失败 1") &&
                    verifyDetails(inlineDetails), "selected batch retains the visible read-only per-link details across reflow")) return 1;
                if (size.width() == 1200 && !capture("history.png")) return 1;
            }
            window.resize(originalSize);
            QApplication::processEvents();
            bool hasDetails = false;
            QTimer::singleShot(0, &window, [&] {
                auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (!dialog) return;
                const auto* table = dialog->findChild<QTableWidget*>("g4HistoryDetailsTable");
                hasDetails = verifyDetails(table);
                dialog->accept();
            });
            details->click();
            if (!check(hasDetails, "history detail preserves per-link counts")) return 1;
            auto* enabled = window.findChild<QCheckBox*>("g4HistoryEnabled");
            auto* remove = window.findChild<QPushButton*>("g4HistoryDeleteButton");
            if (!check(enabled && enabled->isChecked() && remove && remove->isEnabled(),
                "history starts enabled and selected row can be removed")) return 1;
            const auto answerDelete = [&](QMessageBox::StandardButton answer) {
                QTimer::singleShot(0, &window, [answer] {
                    if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
                        if (auto* button = box->button(answer)) button->click();
                });
                remove->click();
            };
            answerDelete(QMessageBox::No);
            if (!check(history->rowCount() == 2, "cancel preserves history")) return 1;
            history->setCurrentCell(0, 0);
            answerDelete(QMessageBox::Yes);
            if (!check(history->rowCount() == 1 && history->item(0, 0)->text() == "1" &&
                count->text() == QStringLiteral("1 条记录 · 最新优先") &&
                !remove->isEnabled() && run.exists("legacy/Legacy [video1].mp4"),
                "confirmed deletion removes only the selected entry")) return 1;
            enabled->click();
            if (!check(!enabled->isChecked() && history->rowCount() == 1, "disabling keeps existing history")) return 1;
            const auto pausedHistory = BatchHistory::read(run.filePath("history"));

            {
                YtdlpGuiRelease_2_0 acFunWindow;
                acFunWindow.show();
                auto* queue = pendingPanel(acFunWindow);
                auto* tab = acFunWindow.findChild<QPushButton*>("workbenchPendingTab");
                auto* playlist = acFunWindow.findChild<QCheckBox*>("workbenchPlaylistCheck");
                auto* formats = acFunWindow.findChild<QTableWidget*>("formatsTable");
                auto* summary = acFunWindow.findChild<QLabel*>("selectedFormatLabel");
                auto* fps = acFunWindow.findChild<QComboBox*>("workbenchParsedFps");
                const auto choose = [&](const QString& value) {
                    const auto* viewport = acFunWindow.findChild<QScrollArea*>("homeScrollArea");
                    for (auto* box : viewport->findChildren<QComboBox*>())
                    {
                        const int index = box->findText(value);
                        if (index >= 0) { box->setCurrentIndex(index); return true; }
                    }
                    return false;
                };
                if (!queue || !tab || !playlist || !formats || !summary || !fps ||
                    !choose(QStringLiteral("视频和音频")) || !choose(QStringLiteral("最高画质（自动选择）")) ||
                    !choose(QStringLiteral("MP4"))) return 1;
                playlist->setChecked(false);

                const auto finish = [&](bool download, const QString& expected, const auto& start) {
                    QEventLoop loop;
                    QTimer poll;
                    bool ok = false;
                    QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
                        if (auto* modal = qobject_cast<QDialog*>(QApplication::activeModalWidget()))
                        {
                            if (modal->objectName() == QStringLiteral("pendingInspectionLogin"))
                            {
                                modal->findChild<QPushButton*>("pendingInspectionAnonymous")->click();
                                return;
                            }
                            if (auto* message = qobject_cast<QMessageBox*>(modal))
                            {
                                ok = download && message->windowTitle() == QStringLiteral("批量下载结束") &&
                                    message->text().contains(expected);
                                message->accept();
                                loop.quit();
                                return;
                            }
                            for (auto* button : modal->findChildren<QPushButton*>())
                                if (button->text() == QStringLiteral("开始下载") && button->isEnabled())
                                { button->click(); return; }
                        }
                        else if (!download && queue->inspection(0) &&
                            queue->inspection(0)->state == PendingBatchPanel::ParseState::Parsed)
                        {
                            ok = true;
                            loop.quit();
                        }
                    });
                    QTimer::singleShot(6500, &loop, &QEventLoop::quit);
                    poll.start(10);
                    start();
                    if (!ok) loop.exec();
                    return ok;
                };
                const auto outputIs = [&](const QString& name, const QByteArray& selector) {
                    QFile file(run.filePath(QStringLiteral("legacy/issue5-%1.mp4").arg(name)));
                    return file.open(QIODevice::ReadOnly) && file.readAll() == selector;
                };
                if (!check(queue->append({"https://example.invalid/issue5-acfun-single"}) &&
                    finish(true, QStringLiteral("成功 1 个，失败 0 个"), [&] { queue->startButton->click(); }) &&
                    outputIs("acfun-single", "4"), "unparsed AcFun single uses its best original ID end to end")) return 1;

                tab->click();
                if (!queue->append({"https://example.invalid/issue5-acfun-mixed", "https://example.invalid/issue5-known"})) return 1;
                queue->table->selectRow(0);
                if (!check(finish(false, {}, [&] { queue->precheckButton->click(); }),
                    "AcFun metadata is parsed with the production pending entry")) return 1;
                fps->setCurrentIndex(0);
                const auto selected = formats->selectionModel()->selectedRows();
                if (!check(selected.size() == 1 && formats->item(selected.first().row(), 0)->text() == "4" &&
                    summary->text().contains(QStringLiteral("音轨待确认")) && queue->exactFormatId(0).isEmpty(),
                    "parsing auto-selects the original HLS ID while the queued request stays automatic")) return 1;
                if (!check(finish(true, QStringLiteral("成功 2 个，失败 0 个"), [&] { queue->startButton->click(); }) &&
                    outputIs("acfun-mixed", "4") && outputIs("known", "known-av"),
                    "mixed batch resolves AcFun and the verified source independently")) return 1;
            }

            QFile savedCookie(run.filePath("fictional-cookie.dat"));
            if (!savedCookie.open(QIODevice::WriteOnly | QIODevice::NewOnly) || savedCookie.write("fictional") != 9) return 1;
            savedCookie.close();
            QFile permission(run.filePath("legacy/r07-fixture.permission"));
            if (!permission.open(QIODevice::WriteOnly | QIODevice::NewOnly)) return 1;
            permission.close();
            QSettings settings;
            settings.setValue("cookies/dataFile", savedCookie.fileName());
            settings.setValue("download/allowPlaylist", false);
            settings.setValue("download/cookieBrowser", 1);
            settings.sync();
            YtdlpGuiRelease_2_0 anonymousWindow;
            auto* anonymousInput = anonymousWindow.findChild<QPlainTextEdit*>("urlInputEdit");
            const auto buttonByText = [&](const QString& text) -> QPushButton* {
                for (auto* button : anonymousWindow.findChildren<QPushButton*>())
                    if (button->text() == text) return button;
                return nullptr;
            };
            auto* anonymousStage = buttonByText(QStringLiteral("添加待执行"));
            auto* anonymousPendingTab = anonymousWindow.findChild<QPushButton*>("workbenchPendingTab");
            auto* anonymousPending = pendingPanel(anonymousWindow);
            if (!anonymousInput || !anonymousStage || !anonymousPendingTab || !anonymousPending) return 1;
            auto* anonymousBatch = anonymousPending->startButton;
            const auto* reopenedToggle = anonymousWindow.findChild<QCheckBox*>("g4HistoryEnabled");
            if (!check(reopenedToggle && !reopenedToggle->isChecked(), "new window reads disabled preference")) return 1;
            anonymousWindow.show();
            if (!check(setLinkInputVisible(anonymousWindow, true) && anonymousStage->isVisible() && anonymousBatch->isVisible(),
                "the fresh offline fixture stages through the visible workbench controls")) return 1;
            anonymousInput->setPlainText(QStringLiteral("https://example.invalid/r07-anonymous\nhttps://example.invalid/g4-archive-repeat"));
            anonymousStage->click();
            bool anonymousConfirmed = false, anonymousSucceeded = false;
            QString batchSummary;
            QEventLoop anonymousLoop;
            QTimer authenticate;
            QObject::connect(&authenticate, &QTimer::timeout, &anonymousLoop, [&] {
                auto* modal = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (!modal || modal->objectName() == QStringLiteral("workbenchLinkDialog")) return;
                if (auto* box = qobject_cast<QMessageBox*>(modal))
                {
                    batchSummary = box->text();
                    anonymousSucceeded = box->windowTitle() == QStringLiteral("批量下载结束") &&
                        box->text().contains(QStringLiteral("成功 2 个，失败 0 个")) &&
                        box->text().contains(QStringLiteral("不同媒体 1 个，重复出现 1 次"));
                    box->accept();
                    anonymousLoop.quit();
                    return;
                }
                auto* choice = modal->findChild<QRadioButton*>("batchAnonymous");
                for (auto* button : modal->findChildren<QPushButton*>())
                    if (button->text() == QStringLiteral("开始下载") && button->isEnabled() && choice && choice->isChecked())
                    {
                        anonymousConfirmed = true;
                        button->click();
                        return;
                    }
                modal->reject();
            });
            authenticate.start(10);
            QTimer anonymousTimeout;
            anonymousTimeout.setSingleShot(true);
            QObject::connect(&anonymousTimeout, &QTimer::timeout, &anonymousLoop, &QEventLoop::quit);
            anonymousTimeout.start(6000);
            anonymousBatch->click();
            if (anonymousConfirmed && !anonymousSucceeded) anonymousLoop.exec();
            anonymousTimeout.stop();
            if (!check(anonymousConfirmed && anonymousSucceeded && run.exists("legacy/anonymous.mp4") &&
                savedCookie.open(QIODevice::ReadOnly) && savedCookie.readAll() == "fictional",
                "anonymous batch uses credential-free inspection and transfer while retaining the imported file")) return 1;
            const auto afterPausedBatch = BatchHistory::read(run.filePath("history"));
            const auto* recentWhilePaused = anonymousWindow.findChild<QPushButton*>("recentBatchResultButton");
            if (!check(pausedHistory.status == BatchHistory::Status::Ok && afterPausedBatch.status == BatchHistory::Status::Ok &&
                !pausedHistory.revision.isEmpty() && afterPausedBatch.revision == pausedHistory.revision &&
                recentWhilePaused && recentWhilePaused->isEnabled(), "paused batch keeps history and still has a session result")) return 1;
            enabled->click();
            if (!check(enabled->isChecked() && !batchSummary.contains(QStringLiteral("跨批归档预览")),
                "history can be enabled again; paused run shows only in-batch preview")) return 1;
            savedCookie.close();
            const auto runAgain = [&](int expectedMatches) {
                anonymousConfirmed = anonymousSucceeded = false;
                batchSummary.clear();
                anonymousPendingTab->click();
                QApplication::processEvents();
                if (!anonymousPendingTab->isChecked() || !anonymousPending->table->isVisible() ||
                    !setLinkInputVisible(anonymousWindow, true)) return false;
                anonymousInput->setPlainText(QStringLiteral("https://example.invalid/r07-anonymous\nhttps://example.invalid/g4-archive-repeat"));
                anonymousStage->click();
                if (!anonymousBatch->isEnabled()) return false;
                QTimer timeout;
                timeout.setSingleShot(true);
                QObject::connect(&timeout, &QTimer::timeout, &anonymousLoop, &QEventLoop::quit);
                timeout.start(6000);
                anonymousBatch->click();
                if (anonymousConfirmed && batchSummary.isEmpty()) anonymousLoop.exec();
                return anonymousConfirmed && anonymousSucceeded && batchSummary.contains(
                    QStringLiteral("跨批归档预览：同一保存目录命中历史媒体 %1 个").arg(expectedMatches));
            };
            const auto* log = anonymousWindow.findChild<QPlainTextEdit*>("runtimeLogOutput");
            const auto hint = QStringLiteral("同一保存目录有历史媒体记录；记录请求一致。未核验成品内容，仍按原流程下载。");
            const auto noScope = QStringLiteral("当前保存目录无归档证据");
            if (!check(log && !log->toPlainText().contains(QStringLiteral("[跨批归档诊断]")) &&
                runAgain(0) && !log->toPlainText().contains(hint) && log->toPlainText().count(noScope) == 2,
                "paused history is silent and first saved batch logs why neither item matched")) return 1;
            const auto logSize = log->toPlainText().size();
            if (!check(runAgain(1), "second saved batch executes both inputs and matches one historical medium")) return 1;
            const auto newLog = log->toPlainText().mid(logSize);
            const auto launch = QStringLiteral("开始新的下载操作。");
            const auto firstHint = newLog.indexOf(hint);
            const auto firstLaunch = newLog.indexOf(launch);
            const auto secondHint = newLog.lastIndexOf(hint);
            const auto secondLaunch = newLog.lastIndexOf(launch);
            if (!check(newLog.count(hint) == 2 && newLog.count(launch) == 2 &&
                firstHint >= 0 && firstHint < firstLaunch && firstLaunch < secondHint && secondHint < secondLaunch,
                "both archive hints precede their respective download dispatches")) return 1;
            const auto archiveHistory = BatchHistory::read(run.filePath("history"));
            if (!check(archiveHistory.status == BatchHistory::Status::Ok && archiveHistory.version == 5 &&
                archiveHistory.entries.size() == 3 && archiveHistory.entries.last().archive.size() == 1 &&
                CrossBatchArchive::isDigest(archiveHistory.entries.last().archive.first().request),
                "regular window persists one archive record for the two repeated inputs")) return 1;

            DownloadOptions evidence;
            evidence.mode = DownloadMode::VideoOnly;
            evidence.mergeAudioVideo = false;
            evidence.formatId = "r07-video";
            const auto recorded = YtDlpAdapter::archiveRequestEvidence(evidence);
            if (!check(!recorded.isEmpty() && recorded == archiveHistory.entries.last().archive.first().request,
                "persisted request represents the selected format")) return 1;
            evidence.formatId = "other-format";
            if (!check(!YtDlpAdapter::archiveRequestEvidence(evidence).isEmpty() &&
                YtDlpAdapter::archiveRequestEvidence(evidence) != recorded, "different exact format has different evidence")) return 1;
            evidence.formatId = "bestvideo";
            if (!check(YtDlpAdapter::archiveRequestEvidence(evidence).isEmpty(), "selector is not exact format evidence")) return 1;
            QCheckBox* subtitles = nullptr;
            const auto* anonymousHome = anonymousWindow.findChild<QScrollArea*>("homeScrollArea");
            if (!check(anonymousHome, "anonymous batch uses the session workbench")) return 1;
            for (auto* box : anonymousHome->findChildren<QCheckBox*>())
                if (box->text() == QStringLiteral("下载字幕")) subtitles = box;
            if (!check(subtitles, "subtitle switch is present")) return 1;
            subtitles->setChecked(true);
            const auto beforeSubtitles = log->toPlainText().size();
            const bool subtitleBatchSucceeded = runAgain(1);
            const auto subtitleEvidenceCount = log->toPlainText().mid(beforeSubtitles).count(QStringLiteral("请求证据不足，无法确认"));
            if (!subtitleBatchSucceeded || subtitleEvidenceCount != 2)
                std::cerr << "Subtitle fixture: batch=" << subtitleBatchSucceeded << ", evidence=" << subtitleEvidenceCount
                    << ", checked=" << subtitles->isChecked() << '\n';
            if (!check(subtitleBatchSucceeded && subtitleEvidenceCount == 2,
                "subtitle request remains unverified while both downloads execute")) return 1;

            QFile malformed(run.filePath("history/batch-history.json"));
            if (!malformed.open(QIODevice::WriteOnly | QIODevice::Truncate) || malformed.write("{broken") != 7) return 1;
            malformed.close();
            refresh->click();
            if (!check(history->rowCount() == 0 && !remove->isEnabled() && status && status->text().contains(QStringLiteral("历史数据损坏")),
                "refresh exposes malformed history without stale rows or delete action")) return 1;
        }
        return check(success && busyDisabled && openTrial->isEnabled() && run.exists("legacy/Legacy [video1].mp4") &&
            run.exists("legacy/Legacy [video2].mp4") && run.exists("legacy/Partial [video3].mp4") &&
            candidates.entryList({"MediaDownloader-R08-*"}, QDir::Dirs) == before, "regular batch disables entry then restores it without changing candidate outputs") ? 0 : 1;
    }
    auto* panel = scroll ? scroll->findChild<QWidget*>("offlinePlaylistExpansionPanel") : nullptr;
    if (!check(pages && navigation && panel && pages->currentWidget() == scroll->parentWidget() &&
            panel->isVisible() && !panel->isWindow(), "preview is embedded in the actual home page")) return 1;
    auto* input = static_cast<UrlInputEdit*>(window.findChild<QPlainTextEdit*>("urlInputEdit"));
    if (!check(input && !input->isEnabled(),
            "ordinary input is inert and has no inspection shortcut")) return 1;
    if (!check(pages->count() == 2 && navigation->count() == 4 && !(navigation->item(3)->flags() & Qt::ItemIsEnabled) &&
            !scroll->findChild<QPushButton*>("workbenchAddLinks")->isVisible() &&
            window.findChildren<QShortcut*>().isEmpty(), "isolated mode hides Add Links and has no settings or credential shortcut")) return 1;
    for (auto* button : window.findChildren<QPushButton*>())
        if (button->text() == QStringLiteral("开始下载") || button->text() == QStringLiteral("开始待执行下载…"))
            if (!check(!button->isEnabled(), "ordinary download disabled")) return 1;
    auto* expand = panel->findChild<QPushButton*>("expandPlaylistFixture");
    auto* confirm = panel->findChild<QPushButton*>("confirmPlaylistSnapshot");
    auto* rows = panel->findChild<QTableWidget*>("playlistFixtureRows");
    auto* snapshot = panel->findChild<QTableWidget*>("playlistConfirmedRows");
    if (!check(expand && confirm && rows && snapshot && !confirm->isEnabled(), "inline controls present with no initial selection")) return 1;
    auto* preview = panel->findChild<QPushButton*>("previewPlaylistCandidates");
    if (!check((preview != nullptr) == (candidateMode || selectedTrial), "candidate button confined to its own mode")) return 1;
    if (candidateMode)
    {
        if (!check(!preview->isEnabled() && !panel->findChild<QLineEdit*>("publicPlaylistExpansionUrl"), "no preview or live URL before confirmation")) return 1;
        expand->click();
        QEventLoop loop;
        QTimer poll;
        QObject::connect(&poll, &QTimer::timeout, &loop, [&] { if (confirm->isEnabled()) loop.quit(); });
        QTimer::singleShot(8000, &loop, &QEventLoop::quit);
        poll.start(10);
        loop.exec();
        poll.stop();
        if (!check(rows->rowCount() == 4 && confirm->isEnabled() && !preview->isEnabled(), "expansion is not confirmation")) return 1;
        using OfflinePlaylistExpansion::Occurrence;
        const Occurrence sample{"https://space.bilibili.com/123/lists/456?type=season", "sample", {3, {"BiliBili", "BV1234567890"}, {}}};
        auto invalid = sample;
        invalid.entry.sourcePosition = 4;
        invalid.entry.video.id = "BV1234567890?x";
        if (!check(!PlaylistCandidatePreview::fromConfirmed({}) && !PlaylistCandidatePreview::fromConfirmed({sample, sample}) &&
            !PlaylistCandidatePreview::fromConfirmed({sample, invalid}), "candidate conversion rejects empty, ambiguous and invalid snapshots")) return 1;
        const auto handleConfirmation = [&](bool accept) {
            QTimer::singleShot(0, panel, [accept] {
                if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget()))
                    accept ? dialog->accept() : dialog->reject();
            });
            confirm->click();
        };
        rows->item(3, 0)->setCheckState(Qt::Unchecked);
        rows->selectRow(3);
        handleConfirmation(false);
        if (!check(!preview->isEnabled() && snapshot->rowCount() == 0, "cancel before first confirmation does not create candidates")) return 1;
        handleConfirmation(true);
        if (!check(preview->isEnabled() && snapshot->rowCount() == 3, "accepted snapshot enables preview")) return 1;
        if (downloadMode)
        {
            // Current checks may change without changing the accepted execution input.
            rows->item(0, 0)->setCheckState(Qt::Unchecked);
            const auto exercise = [&](bool cancel) {
                bool ok = false;
                QTimer::singleShot(0, panel, [&] {
                    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                    if (!dialog) return;
                    auto* start = dialog->findChild<QPushButton*>("startCandidateDownload");
                    auto* stop = dialog->findChild<QPushButton*>("stopCandidateDownload");
                    auto* table = dialog->findChild<QTableWidget*>("candidateDownloadRows");
                    auto* folder = dialog->findChild<QLabel*>("candidateDownloadFolder");
                    if (!start || !stop || !table || !folder || table->rowCount() != 3 || stop->isEnabled()) { dialog->reject(); return; }
                    start->click();
                    const QDir root(folder->text());
                    if (QFileInfo(root.absolutePath()).canonicalPath() != app.property("r08CandidateOutputParent").toString())
                    { dialog->reject(); return; }
                    const auto read = [root](const QString& relative) {
                        QFile file(root.filePath(relative));
                        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
                    };
                    auto* observe = new QTimer(dialog);
                    QObject::connect(observe, &QTimer::timeout, dialog, [&, dialog, stop, table, root, read] {
                        if (cancel && table->item(0, 3)->text() == QStringLiteral("正在执行") && read("attempt-1/dispatched.txt") == "456/1")
                            stop->click();
                        if (stop->isEnabled() || table->item(0, 3)->text() == QStringLiteral("正在停止…")) return;
                        const QString name = QStringLiteral("Synthetic [BV1234567890].mp4");
                        ok = read("attempt-1/dispatched.txt") == "456/1" && !root.exists("attempt-4");
                        if (cancel)
                            ok = ok && table->item(0, 3)->text() == QStringLiteral("已停止") &&
                                table->item(1, 3)->text() == QStringLiteral("未派发") && table->item(2, 3)->text() == QStringLiteral("未派发") &&
                                !root.exists("attempt-2") && !root.exists("final/" + name);
                        else
                            ok = ok && table->item(0, 3)->text() == QStringLiteral("已保存") &&
                                table->item(1, 3)->text() == QStringLiteral("同名已保留") && table->item(2, 3)->text() == QStringLiteral("同名已保留") &&
                                read("final/" + name) == "456/1" && read("attempt-2/" + name) == "456/3" && read("attempt-3/" + name) == "458/1";
                        dialog->reject();
                    });
                    observe->start(25);
                    QTimer::singleShot(11000, dialog, &QDialog::reject);
                });
                preview->click();
                return ok;
            };
            if (!check(exercise(false), "real engine dispatches selected occurrences and publisher keeps original bytes")) return 1;
            if (!check(exercise(true), "stop kills a dispatched child without publishing or dispatching later items")) return 1;
            return check(executionIsEmpty(), "test batch stays outside production queue") ? 0 : 1;
        }
        const auto inspect = [&](const QStringList& parents, const QStringList& positions) {
            bool ok = false;
            QTimer::singleShot(0, panel, [&] {
                auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (!dialog) return;
                const auto* table = dialog->findChild<QTableWidget*>("playlistExecutionCandidates");
                ok = table && table->rowCount() == parents.size();
                for (int i = 0; ok && i < parents.size(); ++i)
                    ok = table->item(i, 0)->text() == parents.at(i) && table->item(i, 1)->text() == positions.at(i) &&
                        table->item(i, 2)->text() == "BV1234567890" && table->item(i, 3)->text() == "https://www.bilibili.com/video/BV1234567890";
                dialog->reject();
            });
            preview->click();
            return ok;
        };
        const auto a = QStringLiteral("B站合集 123_456"), b = QStringLiteral("B站合集 123_458");
        if (!check(inspect({a, a, b}, {"1", "3", "1"}), "repeated BV and different parents retain their occurrences")) return 1;
        rows->item(0, 0)->setCheckState(Qt::Unchecked);
        handleConfirmation(false);
        if (!check(inspect({a, a, b}, {"1", "3", "1"}), "cancel retains prior confirmed candidates")) return 1;
        handleConfirmation(true);
        if (!check(inspect({a, b}, {"3", "1"}), "replacement uses only newly confirmed rows")) return 1;
        using namespace OfflinePlaylistCandidateRun;
        auto second = sample;
        second.parentUrl = "https://space.bilibili.com/123/lists/458?type=season";
        Run model(*PlaylistCandidatePreview::fromConfirmed({sample, second}));
        if (!check(model.start() && !model.start() && model.states().at(1) == State::Waiting, "only one item dispatched initially")) return 1;
        model.completeCurrent();
        model.stop();
        model.completeCurrent();
        if (!check(!model.running() && !model.start() && model.states() == QList<State>{State::Completed, State::Stopped},
            "stop preserves completed items and ignores late completions")) return 1;
        bool stopped = false;
        QTimer::singleShot(0, panel, [&] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dialog) return;
            auto* start = dialog->findChild<QPushButton*>("startOfflineCandidateRun");
            auto* stop = dialog->findChild<QPushButton*>("stopOfflineCandidateRun");
            auto* table = dialog->findChild<QTableWidget*>("playlistExecutionCandidates");
            if (start && stop && table && table->rowCount() == 2 && !stop->isEnabled())
            {
                start->click();
                const bool running = stop->isEnabled() && table->item(0, 4)->text() == QStringLiteral("模拟执行中") &&
                    table->item(1, 4)->text() == QStringLiteral("等待派发");
                stop->click();
                stopped = running && !start->isEnabled() && !stop->isEnabled() &&
                    table->item(0, 4)->text() == QStringLiteral("已停止") && table->item(1, 4)->text() == QStringLiteral("未派发");
            }
            dialog->reject();
        });
        preview->click();
        if (!check(stopped, "stopping the dialog leaves later confirmed item undispatched")) return 1;
        bool completed = false;
        QTimer::singleShot(0, panel, [&] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dialog) return;
            auto* start = dialog->findChild<QPushButton*>("startOfflineCandidateRun");
            auto* stop = dialog->findChild<QPushButton*>("stopOfflineCandidateRun");
            auto* table = dialog->findChild<QTableWidget*>("playlistExecutionCandidates");
            if (!start || !stop || !table || table->rowCount() != 2) { dialog->reject(); return; }
            start->click();
            auto* observe = new QTimer(dialog);
            QObject::connect(observe, &QTimer::timeout, dialog, [&, dialog, stop, table] {
                if (stop->isEnabled()) return;
                completed = table->item(0, 4)->text() == QStringLiteral("模拟完成") && table->item(1, 4)->text() == QStringLiteral("模拟完成");
                dialog->reject();
            });
            observe->start(25);
            QTimer::singleShot(6000, dialog, &QDialog::reject);
        });
        preview->click();
        if (!check(completed, "new preview completes the two confirmed occurrences")) return 1;
        return check(executionIsEmpty(), "simulation has no queue effects") ? 0 : 1;
    }
    if (publicMode)
    {
        auto* url = panel->findChild<QLineEdit*>("publicPlaylistExpansionUrl");
        auto* status = panel->findChild<QLabel*>("playlistExpansionStatus");
        if (!url || !status) return 1;
        const auto clickWithConsent = [&](const QString& link, bool allow) {
            url->setText(link);
            bool reached = false;
            QTimer::singleShot(0, panel, [&] {
                if (auto* modal = QApplication::activeModalWidget())
                    if (auto* button = modal->findChild<QPushButton*>(allow ? "allowPublicPlaylistExpansion" : "cancelPublicPlaylistExpansion"))
                    {
                        reached = true;
                        button->click();
                    }
            });
            expand->click();
            return reached;
        };
        const QString urlPrefix = "https://www.youtube.com/playlist?list=";
        const auto job = PublicPlaylistExpansion::job(urlPrefix + "PLsynthetic");
        const QByteArray valid = R"({"_type":"playlist","extractor_key":"YoutubeTab","id":"PLsynthetic","webpage_url":"https://www.youtube.com/playlist?list=PLsynthetic","entries":[{"_type":"url","ie_key":"Youtube","id":"abcdefghijk","playlist_index":1}]})";
        if (!check(job && job->parse(job->request, valid).parent.has_value(), "missing title gets a safe fallback")) return 1;
        for (const auto& bad : {QByteArray(valid).replace("\"playlist_index\":1", "\"playlist_index\":6"),
            QByteArray(valid).replace("\"playlist_index\":1", "\"playlist_index\":null"),
            QByteArray(valid).replace("\"extractor_key\":\"YoutubeTab\"", "\"extractor_key\":\"Generic\""),
            QByteArray(valid).replace("ie_key", "unexpected"), valid.chopped(1)})
            if (!check(!job->parse(job->request, bad).parent, "wrong schema or unknown original position rejected")) return 1;
        for (const auto& bad : {urlPrefix + "PLok&si=token", QString("http://www.youtube.com/playlist?list=PLok"),
            QString("https://www.youtube.com.evil.test/playlist?list=PLok"), QString("https://www.youtube.com/watch?v=abcdefghijk")})
            if (!check(!PublicPlaylistExpansion::job(bad), "noncanonical or non-playlist URL rejected")) return 1;
        url->setText("https://www.youtube.com/watch?v=abcdefghijk");
        expand->click();
        if (!check(status->text().contains(QStringLiteral("未联网")) && expand->isEnabled(), "invalid UI input does not start")) return 1;
        if (!selectedTrial && !check(clickWithConsent(urlPrefix + "PLsynthetic", false) && rows->rowCount() == 0 &&
            status->text() == QStringLiteral("已取消，未联网。") && expand->isEnabled(), "no start until consent")) return 1;
        const auto waitFinished = [&] {
            QEventLoop loop;
            QTimer poll;
            QObject::connect(&poll, &QTimer::timeout, &loop, [&] { if (expand->isEnabled()) loop.quit(); });
            QTimer::singleShot(5000, &loop, &QEventLoop::quit);
            poll.start(10);
            loop.exec();
            return expand->isEnabled();
        };
        if (selectedTrial)
        {
            const QString link = "https://space.bilibili.com/123/lists/459?type=season";
            url->setText(urlPrefix + "PLsynthetic");
            expand->click();
            if (!check(status->text().contains(QStringLiteral("未联网")), "selected trial refuses YouTube")) return 1;
            if (!check(clickWithConsent(link, false) && rows->rowCount() == 0 && !preview->isEnabled(), "cancel before metadata")) return 1;
            if (!check(clickWithConsent(link, true) && waitFinished() && rows->rowCount() == 3 && !confirm->isEnabled(), "three positions; no implicit selection")) return 1;
            rows->item(2, 0)->setCheckState(Qt::Checked);
            rows->item(0, 0)->setCheckState(Qt::Checked);
            QTimer::singleShot(0, panel, [] {
                if (auto* modal = QApplication::activeModalWidget())
                    if (auto* button = modal->findChild<QPushButton*>("acceptPlaylistSnapshotPreview")) button->click();
            });
            confirm->click();
            if (!check(snapshot->rowCount() == 2 && preview->isEnabled(), "two confirmed occurrences")) return 1;
            rows->item(0, 0)->setCheckState(Qt::Unchecked);
            rows->item(1, 0)->setCheckState(Qt::Checked);
            const QDir outputParent(app.property("r08CandidateOutputParent").toString());
            const auto batches = [&] { return outputParent.entryList({"MediaDownloader-R08-public-candidates-*"}, QDir::Dirs); };
            const auto exercise = [&](int mode) {
                bool ok = false;
                QTimer::singleShot(0, panel, [&] {
                    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                    if (!dialog) return;
                    auto* start = dialog->findChild<QPushButton*>("startCandidateDownload");
                    auto* stop = dialog->findChild<QPushButton*>("stopCandidateDownload");
                    auto* table = dialog->findChild<QTableWidget*>("candidateDownloadRows");
                    auto* folder = dialog->findChild<QLabel*>("candidateDownloadFolder");
                    if (!start || !stop || !table || !folder || table->rowCount() != 2 || stop->isEnabled() ||
                        table->item(0, 1)->text() != "1" || table->item(1, 1)->text() != "5") { dialog->reject(); return; }
                    if (mode == 0) { ok = true; dialog->reject(); return; }
                    start->click();
                    const QDir root(folder->text());
                    if (QFileInfo(root.absolutePath()).canonicalPath() != app.property("r08CandidateOutputParent").toString())
                    { dialog->reject(); return; }
                    const auto read = [root](const QString& path) {
                        QFile file(root.filePath(path));
                        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
                    };
                    auto* observe = new QTimer(dialog);
                    QObject::connect(observe, &QTimer::timeout, dialog, [&, dialog, stop, table, root, read] {
                        if (mode == 2 && stop->isEnabled() && read("attempt-1/dispatched.txt") == "BV1234567890") stop->click();
                        if (stop->isEnabled() || table->item(0, 3)->text() == QStringLiteral("正在停止…")) return;
                        ok = read("attempt-1/dispatched.txt") == "BV1234567890" && !root.exists("attempt-3");
                        if (mode == 2)
                            ok = ok && table->item(0, 3)->text() == QStringLiteral("已停止") &&
                                table->item(1, 3)->text() == QStringLiteral("未派发") && !root.exists("attempt-2") && QDir(root.filePath("final")).isEmpty();
                        else
                            ok = ok && table->item(0, 3)->text() == QStringLiteral("已保存") && table->item(1, 3)->text() == QStringLiteral("已保存") &&
                                read("attempt-2/dispatched.txt") == "BV0000000002" && read(QStringLiteral("final/试用片段 [BV1234567890].mp4")) == "BV1234567890" &&
                                read(QStringLiteral("final/试用片段 [BV0000000002].mp4")) == "BV0000000002" && QDir(root.filePath("final")).entryList(QDir::Files).size() == 2;
                        dialog->reject();
                    });
                    observe->start(15);
                    QTimer::singleShot(5000, dialog, &QDialog::reject);
                });
                preview->click();
                return ok;
            };
            const auto original = batches();
            if (!check(exercise(0) && batches() == original, "preview cancellation creates no output directory") ||
                !check(exercise(1), "only previously confirmed BV URLs launch and publish") ||
                !check(exercise(2), "stop terminates current transfer and leaves next item undispatched")) return 1;
            url->setText(link + "&extra=1");
            if (!check(!preview->isEnabled() && snapshot->rowCount() == 0 && rows->rowCount() == 0, "changed input cannot run old snapshot")) return 1;
            return check(executionIsEmpty(), "selected trial cannot enter daily queue") ? 0 : 1;
        }
        if (!check(clickWithConsent(urlPrefix + "PLsynthetic", true) && !expand->isEnabled() && waitFinished() &&
            rows->rowCount() == 2 && rows->item(0, 1)->text() == "PLsynthetic" && rows->item(0, 2)->text() == "1" &&
            rows->item(1, 2)->text() == "3" && rows->item(1, 4)->text() == rows->item(0, 4)->text() && confirm->isEnabled(),
            "real argument contract and flat output handoff preserve positions and duplicate IDs")) return 1;
        rows->item(0, 0)->setCheckState(Qt::Unchecked);
        QTimer::singleShot(0, panel, [] {
            if (auto* modal = QApplication::activeModalWidget())
                if (auto* button = modal->findChild<QPushButton*>("acceptPlaylistSnapshotPreview")) button->click();
        });
        confirm->click();
        if (!check(snapshot->rowCount() == 1 && snapshot->item(0, 1)->text() == "3", "public result confirms checked row only")) return 1;
        for (const auto& rejected : {QString("PLmismatch"), QString("PLfailed")})
            if (!check(clickWithConsent(urlPrefix + rejected, true) && waitFinished() && rows->rowCount() == 0 &&
                !confirm->isEnabled() && snapshot->rowCount() == 1 && status->text().contains(rejected == "PLmismatch"
                    ? QStringLiteral("输出校验失败") : QStringLiteral("进程退出失败")), "failed retry cannot import any rows or replace the snapshot")) return 1;
        const QString bili = "https://space.bilibili.com/123/lists/456?type=season";
        for (const auto& rejected : {QString("https://space.bilibili.com/123/lists/456?type=series"),
            QString("https://space.bilibili.com/123/favlist?fid=456"), QString("https://b23.tv/abc"),
            QString("https://space.bilibili.com.example.invalid/123/lists/456?type=season"), bili + "&extra=1"})
            if (!check(!PublicPlaylistExpansion::job(rejected), "reject series, favorites, short links and noncanonical collection URLs")) return 1;
        const auto biliJob = PublicPlaylistExpansion::job(bili);
        const QByteArray flat = R"({"_type":"playlist","extractor_key":"BilibiliCollectionList","id":"123_456","webpage_url":"https://space.bilibili.com/123/lists/456?type=season","entries":[{"_type":"url","ie_key":"BiliBili","id":"BV1234567890","url":"https://www.bilibili.com/video/BV1234567890","playlist_index":3}]})";
        using Issue = OfflinePlaylistExpansion::OutputIssue;
        if (!check(biliJob && PublicPlaylistExpansion::parse(biliJob->request, flat).parent.has_value(), "accept documented collection schema without title")) return 1;
        const QList<std::pair<QByteArray, Issue>> failures{
            {flat + QByteArray(PublicPlaylistExpansion::outputLimit, ' '), Issue::Size},
            {flat.chopped(1), Issue::Json}, {"[]", Issue::Json},
            {QByteArray(flat).replace("\"_type\":\"playlist\"", "\"_type\":\"video\""), Issue::RootKind},
            {QByteArray(flat).replace("BilibiliCollectionList", "BilibiliSeriesList"), Issue::RootExtractor},
            {QByteArray(flat).replace("123_456", "124_456"), Issue::ParentId},
            {QByteArray(flat).replace("/123/lists/", "/124/lists/"), Issue::ParentUrl},
            {QByteArray(flat).replace("type=season", "type=series"), Issue::ParentUrl},
            {QByteArray(flat).replace("\"entries\"", "\"unknown\""), Issue::Entries},
            {QByteArray(flat).replace("ie_key", "unknown"), Issue::EntryKind},
            {QByteArray(flat).replace("\"playlist_index\":3", "\"playlist_index\":0"), Issue::Position},
            {QByteArray(flat).replace("\"id\":\"BV1234567890\"", "\"id\":\"not-a-bvid\""), Issue::VideoId},
            {QByteArray(flat).replace("/video/BV1234567890", "/video/BV0000000000"), Issue::VideoUrl},
        };
        for (const auto& [output, issue] : failures)
        {
            const auto parsed = PublicPlaylistExpansion::parse(biliJob->request, output);
            if (!check(!parsed.parent && parsed.issue == issue, "fixed diagnostic and no admitted rows")) return 1;
        }
        if (!check(biliJob->parse({"https://example.invalid", {}}, flat).issue == Issue::Request, "invalid request diagnosed")) return 1;
        const auto unnumbered = QByteArray(flat).replace(",\"playlist_index\":3", "");
        const QByteArray positionFrame = "R08-POS " R"({"id":"BV1234567890","ie_key":"BiliBili","url":"https://www.bilibili.com/video/BV1234567890","playlist_id":"123_456","playlist_webpage_url":"https://space.bilibili.com/123/lists/456?type=season","playlist_index":3})" "\r\n";
        const auto enriched = biliJob->parse(biliJob->request, positionFrame + unnumbered);
        if (!check(enriched.parent && enriched.parent->entries.first().sourcePosition == 3,
            "use explicit tool position instead of row index")) return 1;
        for (const auto& bad : {unnumbered, positionFrame + positionFrame + unnumbered,
            QByteArray(positionFrame).replace("\"playlist_index\":3", "\"playlist_index\":6") + unnumbered,
            QByteArray(positionFrame).replace("\"playlist_index\":3", "\"playlist_index\":2") + flat,
            QByteArray(positionFrame).replace("BV1234567890", "BV0000000000") + unnumbered,
            QByteArray("R08-POS invalid\n") + unnumbered})
            if (!check(biliJob->parse(biliJob->request, bad).issue == Issue::Position, "ambiguous or invalid position stream rejected")) return 1;
        if (!check(biliJob->parse(biliJob->request, QByteArray(positionFrame).replace("123_456", "124_456") + unnumbered).issue == Issue::ParentId &&
            biliJob->parse(biliJob->request, QByteArray(positionFrame).replace("/123/lists/", "/124/lists/") + unnumbered).issue == Issue::ParentUrl,
            "frame attribution must match the verified root")) return 1;
        if (!check(clickWithConsent(bili, false) && rows->rowCount() == 0 && status->text() == QStringLiteral("已取消，未联网。"),
            "collection cancellation leaves candidate table empty")) return 1;
        if (!check(clickWithConsent(bili, true) && waitFinished() && rows->rowCount() == 2 &&
            rows->item(1, 1)->text() == QStringLiteral("B站合集 123_456") && rows->item(1, 2)->text() == "3" &&
            rows->item(1, 3)->text() == QStringLiteral("（未提供标题）") && rows->item(1, 4)->text() == "BV1234567890",
            "collection reaches shared home table with source position, fallback and BV identifier")) return 1;
        rows->item(0, 0)->setCheckState(Qt::Unchecked);
        QTimer::singleShot(0, panel, [] {
            if (auto* modal = QApplication::activeModalWidget())
                if (auto* button = modal->findChild<QPushButton*>("acceptPlaylistSnapshotPreview")) button->click();
        });
        confirm->click();
        if (!check(snapshot->rowCount() == 1 && snapshot->item(0, 0)->text() == QStringLiteral("B站合集 123_456") &&
            snapshot->item(0, 1)->text() == "3", "collection snapshot replaces earlier snapshot without admission to downloads")) return 1;
        if (!check(clickWithConsent(QString(bili).replace("/456?", "/457?"), true) && waitFinished() &&
            status->text() == QStringLiteral("展开结束：0 项可勾选。\n公开列表：输出校验失败：P06 父列表 ID 缺失或不符（未纳入）") &&
            rows->rowCount() == 0 && !confirm->isEnabled() && snapshot->rowCount() == 1,
            "collection failure displays only fixed diagnostic, without requested or returned identifiers")) return 1;
        return check(executionIsEmpty(), "public selection never enters download queue") ? 0 : 1;
    }
    expand->click();
    QEventLoop loop;
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &loop, [&] { if (confirm->isEnabled()) loop.quit(); });
    QTimer::singleShot(10000, &loop, &QEventLoop::quit);
    poll.start(10);
    loop.exec();
    poll.stop();
    if (!check(rows->rowCount() == 5 && confirm->isEnabled(), "successful rows admitted to inline panel")) return 1;
    rows->item(0, 0)->setCheckState(Qt::Unchecked);
    rows->item(4, 0)->setCheckState(Qt::Unchecked);
    rows->selectRow(4);
    const auto respond = [&](bool accept) {
        QTimer::singleShot(0, panel, [&, accept] {
            if (auto* modal = QApplication::activeModalWidget())
                if (auto* button = modal->findChild<QPushButton*>(accept ? "acceptPlaylistSnapshotPreview" : "cancelPlaylistSnapshotPreview"))
                    button->click();
        });
        confirm->click();
    };
    respond(true);
    if (!check(snapshot->rowCount() == 3 && snapshot->item(0, 1)->text() == "3" &&
            snapshot->item(1, 1)->text() == "5" && snapshot->item(2, 0)->text() == QStringLiteral("列表 B") &&
            snapshot->item(2, 1)->text() == "1", "only checked rows reached the snapshot")) return 1;
    rows->item(1, 0)->setCheckState(Qt::Unchecked);
    respond(false);
    if (!check(snapshot->rowCount() == 3 && rows->item(1, 0)->checkState() == Qt::Unchecked,
            "cancel keeps snapshot and current checks")) return 1;
    if (!check(executionIsEmpty(), "confirmed snapshot never enters the workbench execution queue")) return 1;
    return check(selectQueue(0) && panel->isVisible() && snapshot->rowCount() == 3 &&
        rows->item(1, 0)->checkState() == Qt::Unchecked,
        "returning to Pending preserves the in-memory snapshot and current checks") ? 0 : 1;
#endif
}

#include "OfflinePlaylistHomeTests.moc"
