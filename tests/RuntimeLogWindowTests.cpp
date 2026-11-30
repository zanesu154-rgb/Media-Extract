#include <QApplication>
#include <QUrl>
#include <QPointer>
#include <QFile>
#include <QTemporaryDir>
#include <QProcess>
#include <QTimer>
#include <iostream>

class LogFolderReceiver final : public QObject
{
    Q_OBJECT
public:
    QList<QUrl> opened;
public slots:
    void capture(const QUrl& url) { opened.append(url); }
};

#include "../core/RuntimeLogWindow.h"

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    if (app.arguments().contains("--exit-probe"))
    {
        QWidget main;
        RuntimeLogWindow log(&main);
        main.show(); log.showLog();
        QTimer::singleShot(0, &main, &QWidget::close);
        QTimer::singleShot(2000, &app, [&] { app.exit(9); });
        return app.exec(); // Must quit on main close despite visible child viewer.
    }
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* label)
    { ++checks; if (!ok) { ++failures; std::cout << "FAIL: " << label << '\n'; } };
    {
        RuntimeLogWindow columns;
        auto* output = columns.findChild<QPlainTextEdit*>("runtimeLogOutput");
        const QString prefix = QStringLiteral("[12:34:56.789] [INFO] [系统] [-] ");
        columns.appendLine("INFO", prefix + QStringLiteral("synthetic body"), "-", prefix.size());
        auto* header = columns.findChild<QWidget*>("runtimeLogConsoleHeading");
        check(output && header && header->findChildren<QLabel*>().size() == 5 &&
              output->document()->defaultTextOption().tabs().size() == 4 &&
              output->toPlainText() == QStringLiteral("[12:34:56.789]\t[INFO]\t[系统]\t[-]\tsynthetic body"),
              "structured production log prefix shares tab stops with five headers");
    }
    QPointer<RuntimeLogWindow> retained;
    {
        QWidget parent;
        auto* log = new RuntimeLogWindow(&parent);
        retained = log;
        auto* output = log->findChild<QPlainTextEdit*>("runtimeLogOutput");
        check(log->isWindow() && !log->isModal() && !log->isVisible(), "independent modeless viewer initially hidden");
        check(output->isReadOnly() && !output->isUndoRedoEnabled(), "read-only no undo");
        check(output->maximumBlockCount() == 20000 && output->lineWrapMode() == QPlainTextEdit::NoWrap,
              "existing capacity and no-wrap retained");
        log->appendLine("INFO", "fictional first log");
        log->showLog();
        app.processEvents();
        check(log->isVisible(), "open action shows viewer");
        log->close();
        app.processEvents();
        check(retained && !log->isVisible(), "close hides without deleting");
        log->appendLine("INFO", "fictional hidden log");
        log->showLog();
        app.processEvents();
        check(output == log->findChild<QPlainTextEdit*>("runtimeLogOutput") && output->toPlainText().contains("fictional hidden log") &&
              output->toPlainText().contains("fictional first log"), "reopen preserves same buffer with hidden updates");
        for (int i = 0; i < 150; ++i) log->appendLine("INFO", QString("visible line %1").arg(i));
        app.processEvents();
        auto* scroll = output->verticalScrollBar();
        scroll->setValue(scroll->maximum());
        log->close();
        const auto appendLikeProduction = [&](const QString& line)
        {
            log->appendLine("INFO", line);
        };
        for (int i = 0; i < 150; ++i) appendLikeProduction(QString("hidden line %1").arg(i));
        log->showLog();
        app.processEvents(); app.processEvents();
        check(scroll->maximum() > 0 && scroll->value() == scroll->maximum(),
              "tail-follow intent survives hidden append and layout on reopen");
        scroll->setValue(scroll->maximum() / 3);
        const int history = scroll->value();
        log->close();
        for (int i = 0; i < 80; ++i) appendLikeProduction(QString("later hidden line %1").arg(i));
        log->showLog();
        app.processEvents(); app.processEvents();
        check(scroll->value() == history && scroll->value() < scroll->maximum(),
              "history position survives hidden append without forced tail");
        auto* latest = log->findChild<QPushButton*>("runtimeLogLatest");
        if (!latest) return 1;
        check(latest->isEnabled(), "jump is available while reading history");
        latest->click();
        check(scroll->value() == scroll->maximum() && !latest->isEnabled(), "jump reaches the latest entry");
        appendLikeProduction("fictional entry after jumping");
        check(scroll->value() == scroll->maximum() && !latest->isEnabled(), "new entries follow the latest position");
        auto* follow = log->findChild<QCheckBox*>("runtimeLogFollow");
        if (!follow) return 1;
        check(follow->isChecked(), "follow is enabled by default");
        follow->click();
        const int pausedPosition = scroll->value();
        for (int i = 0; i < 20; ++i) appendLikeProduction(QString("paused entry %1").arg(i));
        check(scroll->value() == pausedPosition && scroll->maximum() > pausedPosition && latest->isEnabled(),
              "pausing at the bottom holds the reading position as new entries arrive");
        log->close();
        appendLikeProduction("entry while paused and hidden");
        log->showLog();
        app.processEvents();
        check(!follow->isChecked() && scroll->value() == pausedPosition, "reopening preserves the paused position");
        latest->click();
        appendLikeProduction("entry after resuming follow");
        check(follow->isChecked() && scroll->value() == scroll->maximum() && !latest->isEnabled(),
              "jumping to the latest resumes follow");
        appendLikeProduction(QString("[12:34:56.789] [INFO] ") + QString(2000, QChar('W')));
        app.processEvents();
        auto* horizontal = output->horizontalScrollBar();
        check(horizontal->maximum() > 0, "long fictional line enables horizontal scrolling");
        scroll->setValue(scroll->maximum());
        horizontal->setValue(horizontal->maximum());
        log->close();
        appendLikeProduction("[12:34:57.000] [INFO] hidden short line");
        log->showLog();
        app.processEvents(); app.processEvents();
        check(horizontal->value() == horizontal->minimum() && scroll->value() == scroll->maximum(),
              "reopen exposes timestamp prefix and retains vertical tail-follow");
        scroll->setValue(scroll->maximum() / 3);
        const int horizontalHistory = scroll->value();
        horizontal->setValue(horizontal->maximum());
        log->close();
        appendLikeProduction("[12:34:58.000] [INFO] hidden history line");
        log->showLog();
        app.processEvents(); app.processEvents();
        check(horizontal->value() == horizontal->minimum() && scroll->value() == horizontalHistory,
              "horizontal reset does not force vertical history to tail");
        horizontal->setValue(horizontal->maximum());
        log->showLog();
        check(horizontal->value() == horizontal->minimum(), "open visible viewer also restores line prefixes");
        auto* wrap = log->findChild<QCheckBox*>("runtimeLogWrap");
        check(log->minimumSize() == QSize(560, 340), "configured viewer minimum is unchanged");
        log->resize(log->minimumSize());
        app.processEvents();
        const auto boundsInLog = [log](const QWidget* widget) {
            return QRect(widget->mapTo(log, QPoint{}), widget->size());
        };
        const auto fitsRow = [log, &boundsInLog](std::initializer_list<const char*> names, int top, int bottom) {
            int right = -1;
            for (const auto* name : names)
            {
                const auto* widget = log->findChild<QWidget*>(name);
                if (!widget || !widget->isVisible()) return false;
                const auto bounds = boundsInLog(widget);
                if (!log->rect().contains(bounds) || bounds.left() <= right || bounds.top() <= top || bounds.bottom() >= bottom)
                    return false;
                right = bounds.right();
            }
            return true;
        };
        const auto* heading = log->findChild<QLabel*>("runtimeLogHeading");
        const auto* consoleHeading = log->findChild<QWidget*>("runtimeLogConsoleHeading");
        const auto* hint = log->findChild<QLabel*>("runtimeLogFooterHint");
        const auto* reset = log->findChild<QPushButton*>("runtimeLogResetFilters");
        check(heading && consoleHeading && hint && reset && wrap && !wrap->isChecked() &&
              fitsRow({"runtimeLogLevel", "runtimeLogOperation", "runtimeLogKeyword", "runtimeLogResetFilters"},
                  boundsInLog(heading).bottom(), boundsInLog(wrap).top()) &&
              fitsRow({"runtimeLogWrap", "runtimeLogExportScope", "runtimeLogExport", "runtimeLogClear"},
                  boundsInLog(reset).bottom(), boundsInLog(consoleHeading).top()) &&
              fitsRow({"runtimeLogConsoleHeading"}, boundsInLog(wrap).bottom(), boundsInLog(output).top()) &&
              fitsRow({"runtimeLogCount", "runtimeLogFollow", "runtimeLogLatest"},
                  boundsInLog(output).bottom(), boundsInLog(hint).top()) &&
              log->rect().contains(boundsInLog(hint)) && output->viewport()->height() >= 100,
              "minimum-size viewer separates filters, output actions, console and footer without clipping");
        check(!output->accessibleName().isEmpty() && output->focusPolicy() != Qt::NoFocus,
              "console keeps an accessible label and keyboard focus");
        if (wrap)
        {
            const auto text = output->toPlainText();
            scroll->setValue(scroll->maximum());
            wrap->click();
            app.processEvents();
            check(output->lineWrapMode() == QPlainTextEdit::WidgetWidth && horizontal->maximum() == 0 &&
                  scroll->value() == scroll->maximum() && output->toPlainText() == text,
                  "wrapping removes horizontal overflow without changing text or tail intent");
            log->close();
            log->showLog();
            app.processEvents();
            check(wrap->isChecked() && output->lineWrapMode() == QPlainTextEdit::WidgetWidth,
                  "reopening the same viewer preserves wrap choice");
            wrap->click();
            app.processEvents();
            check(output->lineWrapMode() == QPlainTextEdit::NoWrap && horizontal->maximum() > 0 &&
                  horizontal->value() == horizontal->minimum() && output->toPlainText() == text,
                  "disabling wrap restores horizontal reading without changing the buffer");
        }
        auto* exportLog = log->findChild<QPushButton*>("runtimeLogExport");
        QTemporaryDir exportDir;
        check(exportLog && exportLog->isEnabled() && exportDir.isValid() &&
              boundsInLog(exportLog).bottom() < boundsInLog(output).top(), "export fits above the narrow viewer");
        if (exportLog && exportDir.isValid())
        {
            auto* filter = log->findChild<QComboBox*>("runtimeLogLevel");
            check(filter && filter->currentData().toString().isEmpty(), "default view includes every level");
            if (!filter) return 1;
            filter->setCurrentIndex(filter->findData(QStringLiteral("WARN")));
            check(output->document()->isEmpty() && !exportLog->isEnabled(), "no matching entries disables export");
            log->appendLine("WARN", QStringLiteral("启动日志"));
            log->appendLine("WARN", QStringLiteral("https://example.invalid/?q=fictional-url"));
            log->appendLine("WARN", QStringLiteral("Authorization: fictional-header"));
            log->appendLine("INFO", QStringLiteral("hidden by level"));
            log->close();
            log->showLog();
            app.processEvents();
            const auto original = output->toPlainText();
            check(filter->currentData().toString() == "WARN" && !original.contains("hidden by level") &&
                  !original.contains("fictional first log"), "reopen retains the exact-level filter");
            auto* scope = log->findChild<QComboBox*>("runtimeLogExportScope");
            if (!scope) return 1;
            check(scope->currentIndex() == 0, "export defaults to the filtered view");
            const auto path = exportDir.filePath(QStringLiteral("运行日志"));
            QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
            LogFolderReceiver receiver;
            QDesktopServices::setUrlHandler("file", &receiver, "capture");
            const auto exportTo = [&](const QString& destination, bool save, bool proceed = true, bool openFolder = false) {
                const auto previousOpenCount = receiver.opened.size();
                bool confirmed = false;
                bool pickerOpened = false;
                bool completionShown = false;
                const bool all = scope->currentIndex() == 1;
                const auto* count = log->findChild<QLabel*>("runtimeLogCount");
                const auto expected = all ? count->text().section(QStringLiteral("保留 "), 1) : QStringLiteral("3 条");
                QTimer driver;
                QObject::connect(&driver, &QTimer::timeout, log, [&] {
                    auto* modal = QApplication::activeModalWidget();
                    if (auto* message = qobject_cast<QMessageBox*>(modal))
                    {
                        if (!confirmed && message->button(QMessageBox::Yes))
                        {
                            confirmed = true;
                            check(message->defaultButton() == message->button(QMessageBox::Cancel) &&
                                  message->text().contains(expected) && message->text().contains(
                                      all ? QStringLiteral("全部保留日志") : QStringLiteral("当前筛选")) &&
                                  message->text().contains(QStringLiteral("被当前筛选隐藏")) == all,
                                  "confirmation shows the scope, count and hidden records with cancel as default");
                            if (all && proceed) log->appendLine("INFO", "arrived after export click");
                            message->button(proceed ? QMessageBox::Yes : QMessageBox::Cancel)->click();
                        }
                        else
                        {
                            completionShown = message->windowTitle() == QStringLiteral("导出完成");
                            if (completionShown)
                            {
                                check(message->detailedText() == QDir::toNativeSeparators(destination + ".txt") &&
                                      message->defaultButton() == message->button(QMessageBox::Ok),
                                      "completion shows the actual path and defaults to OK");
                                if (openFolder)
                                {
                                    for (auto* button : message->buttons())
                                    {
                                        if (button->text() != QStringLiteral("打开保存文件夹")) continue;
                                        button->click();
                                        return;
                                    }
                                    check(false, "completion offers the saved folder action");
                                }
                            }
                            message->accept();
                        }
                    }
                    else if (auto* picker = qobject_cast<QFileDialog*>(modal))
                    {
                        pickerOpened = true;
                        if (save && proceed)
                        {
                            picker->selectFile(destination);
                            static_cast<QDialog*>(picker)->accept();
                            if (picker->isVisible()) picker->reject();
                        }
                        else picker->reject();
                    }
                });
                driver.start(20);
                exportLog->click();
                check(confirmed && pickerOpened == proceed && completionShown == (save && proceed),
                      "cancelling confirmation skips the picker and saving reports completion");
                check(receiver.opened.size() == previousOpenCount + (openFolder ? 1 : 0),
                      "only the explicit folder action opens a local URL");
                if (openFolder && receiver.opened.size() > previousOpenCount)
                    check(receiver.opened.last() == QUrl::fromLocalFile(QFileInfo(destination).absolutePath()),
                          "the folder action opens the parent of the saved log");
            };
            exportTo(path, false, false);
            check(!QFile::exists(path + ".txt"), "cancelling confirmation creates no file");
            exportTo(path, false);
            check(!QFile::exists(path + ".txt"), "cancelling export creates no file");
            exportTo(path, true);
            QFile saved(path + ".txt");
            check(saved.open(QIODevice::ReadOnly) && saved.readAll() ==
                  QStringLiteral("启动日志\n[链接已隐藏]\n[敏感凭证信息已隐藏]").toUtf8(),
                  "export writes filtered UTF-8 text with the default extension");
            check(output->toPlainText() == original, "export preserves the viewer contents");
            filter->setCurrentIndex(filter->findData(QStringLiteral("ERROR")));
            scope->setCurrentIndex(1);
            check(exportLog->isEnabled() && output->document()->isEmpty(),
                  "all retained logs can be exported even when the filter has no matches");
            const auto allPath = exportDir.filePath(QStringLiteral("全部日志"));
            exportTo(allPath, true, true, true);
            QDesktopServices::unsetUrlHandler("file");
            QFile allSaved(allPath + ".txt");
            const auto allText = allSaved.open(QIODevice::ReadOnly) ? allSaved.readAll() : QByteArray{};
            check(allText.contains("fictional first log") && allText.contains("hidden by level") &&
                  allText.contains(QStringLiteral("[敏感凭证信息已隐藏]").toUtf8()) &&
                  !allText.contains("fictional-header") && !allText.contains("fictional-url") &&
                  !allText.contains("arrived after export click"),
                  "all retained export includes filtered-out records and still applies redaction");
            check(output->document()->isEmpty() && filter->currentData().toString() == "ERROR",
                  "all retained export preserves the active filter");
            scope->setCurrentIndex(0);
            check(!exportLog->isEnabled(), "restoring filtered export disables it for an empty view");
            QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, false);
            filter->setCurrentIndex(0);
            check(output->toPlainText().contains("hidden by level") && output->toPlainText().contains("fictional first log"),
                  "switching to all levels restores retained history");
            filter->setCurrentIndex(filter->findData(QStringLiteral("ERROR")));
            check(output->toPlainText().isEmpty() && output->placeholderText() ==
                  QStringLiteral("没有匹配的日志。可调整条件或点击「重置筛选」。"),
                  "the no-match hint is separate from the exportable log text");
        }
        auto* clear = log->findChild<QPushButton*>("runtimeLogClear");
        check(clear && clear->isEnabled() &&
              clear->mapTo(log, QPoint(0, clear->height())).y() <= output->mapTo(log, QPoint{}).y(),
              "clear action fits above a narrow viewer with log text");
        if (clear && wrap)
        {
            wrap->setChecked(true);
            const auto before = output->toPlainText();
            const auto respond = [&](QMessageBox::StandardButton response) {
                QTimer::singleShot(0, log, [&, response] {
                    auto* prompt = log->findChild<QMessageBox*>();
                    check(prompt && prompt->defaultButton() == prompt->button(QMessageBox::Cancel),
                          "confirmation defaults to cancel");
                    if (prompt) prompt->button(response)->click();
                });
                clear->click();
            };
            respond(QMessageBox::Cancel);
            check(output->toPlainText() == before, "cancel preserves the log buffer");
            respond(QMessageBox::Yes);
            check(output->placeholderText() == QStringLiteral("暂无运行日志"),
                  "clearing replaces the no-match hint with the empty buffer hint");
            const auto* count = log->findChild<QLabel*>("runtimeLogCount");
            check(count && count->text() == QStringLiteral("显示 0 / 保留 0 条"), "clearing resets both counts");
            check(output->document()->isEmpty() && !clear->isEnabled() && wrap->isChecked(),
                  "confirm clears text and preserves wrapping");
            auto* filter = log->findChild<QComboBox*>("runtimeLogLevel");
            filter->setCurrentIndex(0);
            check(output->document()->isEmpty(), "clearing a filtered view also clears hidden history");
            appendLikeProduction("fictional log after clearing");
            log->close();
            log->showLog();
            app.processEvents();
            check(clear->isEnabled() && output->toPlainText() == QStringLiteral("fictional log after clearing"),
                  "new text arrives and remains after reopening");
        }
        log->reject();
        app.processEvents();
        check(retained && !log->isVisible(), "escape reject hides without deleting");
    }
    check(retained.isNull(), "parent teardown owns viewer lifetime");
    {
        RuntimeLogWindow log;
        auto* filter = log.findChild<QComboBox*>("runtimeLogLevel");
        auto* output = log.findChild<QPlainTextEdit*>("runtimeLogOutput");
        const auto* count = log.findChild<QLabel*>("runtimeLogCount");
        if (!count) return 1;
        check(count->text() == QStringLiteral("显示 0 / 保留 0 条"), "new viewer shows zero counts");
        filter->setCurrentIndex(filter->findData(QStringLiteral("WARN")));
        log.appendLine("WARN", "expired warning");
        for (int i = 0; i < 19998; ++i) log.appendLine("INFO", "background entry");
        log.appendLine("WARN", "retained warning");
        log.appendLine("INFO", "new background entry");
        check(count->text() == QStringLiteral("显示 1 / 保留 20000 条"), "counts reflect shared capacity and a filtered eviction");
        check(output->toPlainText() == QStringLiteral("retained warning"),
              "a hidden append evicts the oldest visible entry at capacity");
        filter->setCurrentIndex(0);
        check(count->text() == QStringLiteral("显示 20000 / 保留 20000 条"), "all levels show the full retained count");
        check(output->blockCount() == 20000 && !output->toPlainText().contains("expired warning"),
              "restoring all levels respects the shared capacity");
    }
    {
        RuntimeLogWindow log;
        auto* operation = log.findChild<QLineEdit*>("runtimeLogOperation");
        auto* level = log.findChild<QComboBox*>("runtimeLogLevel");
        auto* output = log.findChild<QPlainTextEdit*>("runtimeLogOutput");
        auto* reset = log.findChild<QPushButton*>("runtimeLogResetFilters");
        auto* wrap = log.findChild<QCheckBox*>("runtimeLogWrap");
        auto* count = log.findChild<QLabel*>("runtimeLogCount");
        if (!operation || !level || !output || !reset || !wrap || !count) return 1;
        check(!reset->isEnabled(), "reset is disabled with default filters");
        operation->setText(QStringLiteral(" "));
        check(reset->isEnabled(), "reset can remove whitespace from the operation field");
        reset->click();
        check(operation->text().isEmpty() && !reset->isEnabled(), "reset clears whitespace and disables itself");
        log.showLog();
        app.processEvents();
        log.appendLine("INFO", "first inspection", "P001");
        log.appendLine("WARN", "second inspection mentions P001", "P002");
        log.appendLine("WARN", "download", "D001");
        operation->setText(QStringLiteral(" p001 "));
        check(output->toPlainText() == QStringLiteral("first inspection"),
              "operation matching uses the exact tag, ignoring case and surrounding spaces");
        level->setCurrentIndex(level->findData(QStringLiteral("WARN")));
        check(output->document()->isEmpty(), "operation and level filters both apply");
        log.close();
        log.appendLine("WARN", "first inspection warning", "P001");
        log.appendLine("WARN", "other inspection warning", "P002");
        log.showLog();
        app.processEvents();
        check(output->toPlainText() == QStringLiteral("first inspection warning"),
              "reopening retains the combined filters and their matching updates");
        operation->clear();
        check(output->toPlainText() == QStringLiteral("second inspection mentions P001\ndownload\nfirst inspection warning\nother inspection warning"),
              "clearing operation input restores all operations at the selected level");
        wrap->setChecked(true);
        operation->setText(QStringLiteral("P002"));
        check(reset->isEnabled(), "reset is enabled with combined filters");
        reset->click();
        check(level->currentIndex() == 0 && operation->text().isEmpty() && !reset->isEnabled() && wrap->isChecked(),
              "reset restores both defaults and preserves wrapping");
        check(output->toPlainText().startsWith(QStringLiteral("first inspection\n")) &&
              count->text() == QStringLiteral("显示 5 / 保留 5 条"), "reset restores all five entries and updates the count");
    }
    {
        RuntimeLogWindow log;
        auto* keyword = log.findChild<QLineEdit*>("runtimeLogKeyword");
        auto* operation = log.findChild<QLineEdit*>("runtimeLogOperation");
        auto* level = log.findChild<QComboBox*>("runtimeLogLevel");
        auto* output = log.findChild<QPlainTextEdit*>("runtimeLogOutput");
        auto* reset = log.findChild<QPushButton*>("runtimeLogResetFilters");
        auto* count = log.findChild<QLabel*>("runtimeLogCount");
        if (!keyword || !operation || !level || !output || !reset || !count) return 1;
        log.appendLine("INFO", "[WARN] other text", "P001", 7);
        log.appendLine("WARN", "[WARN] wArN [ready]", "P001", 7);
        log.appendLine("WARN", "[WARN] WARN pending", "P002", 7);
        keyword->setText(QStringLiteral(" warn "));
        check(output->blockCount() == 2 && !output->toPlainText().contains("other text"),
              "keyword matches body case-insensitively and excludes the prefix");
        operation->setText(QStringLiteral("P001"));
        level->setCurrentIndex(level->findData(QStringLiteral("WARN")));
        keyword->setText(QStringLiteral("[ready]"));
        log.appendLine("INFO", "[ready] other level", "P001");
        log.appendLine("WARN", "[ready] other operation", "P002");
        log.appendLine("WARN", "[ready] matching update", "P001");
        check(output->toPlainText() == QStringLiteral("[WARN] wArN [ready]\n[ready] matching update") &&
              count->text() == QStringLiteral("显示 2 / 保留 6 条"), "literal keyword combines with level and operation");
        reset->click();
        check(keyword->text().isEmpty() && operation->text().isEmpty() && level->currentIndex() == 0 &&
              count->text() == QStringLiteral("显示 6 / 保留 6 条"), "reset restores all entries");
    }
    QProcess probe;
    probe.start(QCoreApplication::applicationFilePath(), {"--exit-probe"});
    const bool started = probe.waitForStarted(3000);
    const bool ended = started && (probe.state() == QProcess::NotRunning || probe.waitForFinished(5000));
    if (!ended) { probe.kill(); probe.waitForFinished(3000); }
    check(ended && probe.exitStatus() == QProcess::NormalExit && probe.exitCode() == 0,
          "closing main window quits event loop while log is visible");
    std::cout << "RuntimeLogWindow: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}

#include "RuntimeLogWindowTests.moc"
