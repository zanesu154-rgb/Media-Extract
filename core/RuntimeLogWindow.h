#pragma once
#include <QDialog>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QLabel>
#include <QFrame>
#include <QTextCursor>
#include <QTextOption>
#include <QRegularExpression>
#include <deque>
#include <QMessageBox>
#include <QDateTime>
#include <QFileDialog>
#include <QSaveFile>
#include "LogSanitizer.h"
#include <QPushButton>
#include <QPlainTextEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFontDatabase>
#include <QScrollBar>
#include <QShowEvent>
#include <QHideEvent>
#include <QTimer>
#include "LogHighlighter.h"
#include "../src/presentation/OpenOutputFolder.h"

// Persistent, modeless viewer. Closing/Escape hides; parent owns its lifetime.
// The export action uses only the viewer's bounded text buffer.
class RuntimeLogWindow final : public QDialog
{
public:
    explicit RuntimeLogWindow(QWidget* parent = nullptr) : QDialog(parent, Qt::Window)
    {
        setObjectName("runtimeLogWindow");
        setWindowTitle(QStringLiteral("运行日志（只读）"));
        setModal(false);
        setAttribute(Qt::WA_DeleteOnClose, false);
        setMinimumSize(560, 340);
        resize(960, 520);
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(12, 10, 12, 10);
        layout->setSpacing(8);

        auto* tools = new QFrame(this);
        tools->setObjectName("runtimeLogTools");
        auto* toolsLayout = new QVBoxLayout(tools);
        toolsLayout->setContentsMargins(10, 8, 10, 8);
        toolsLayout->setSpacing(6);
        layout->addWidget(tools);

        auto* heading = new QLabel(QStringLiteral("独立只读窗口 · 无命令输入"), tools);
        heading->setObjectName("runtimeLogHeading");
        toolsLayout->addWidget(heading);

        auto* console = new QWidget(this);
        auto* consoleLayout = new QVBoxLayout(console);
        consoleLayout->setContentsMargins(0, 0, 0, 0);
        consoleLayout->setSpacing(0);
        auto* consoleHeading = new QWidget(console);
        consoleHeading->setObjectName("runtimeLogConsoleHeading");
        consoleHeading->setFixedHeight(fontMetrics().height() + 12);
        consoleLayout->addWidget(consoleHeading);
        m_output = new QPlainTextEdit(console);
        m_output->setObjectName("runtimeLogOutput");
        m_output->setAccessibleName(QStringLiteral("只读日志正文"));
        m_output->setReadOnly(true);
        m_output->setPlaceholderText(QStringLiteral("暂无运行日志"));
        m_output->setUndoRedoEnabled(false);
        m_output->setMaximumBlockCount(LogCapacity);
        m_output->setLineWrapMode(QPlainTextEdit::NoWrap);
        m_output->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        m_output->document()->setDocumentMargin(10);
        const auto metrics = m_output->fontMetrics();
        const auto columnWidth = [&](const QString& sample, const QString& label) {
            return qMax(metrics.horizontalAdvance(sample), consoleHeading->fontMetrics().horizontalAdvance(label)) + 16;
        };
        const QStringList headings{QStringLiteral("时间"), QStringLiteral("级别"), QStringLiteral("来源"),
            QStringLiteral("操作"), QStringLiteral("内容（显示前脱敏）")};
        const QList<int> widths{columnWidth("[00:00:00.000]", headings[0]), columnWidth("[COMMAND]", headings[1]),
            columnWidth(QStringLiteral("[跨批归档诊断]"), headings[2]), columnWidth("[D000000]", headings[3])};
        QList<QTextOption::Tab> stops;
        QList<QLabel*> labels;
        QList<int> offsets;
        int offset = 0;
        for (qsizetype i = 0; i < headings.size(); ++i)
        {
            auto* label = new QLabel(headings[i], consoleHeading);
            label->adjustSize();
            labels.append(label);
            offsets.append(offset);
            if (i < widths.size())
            {
                offset += widths[i];
                stops.append(QTextOption::Tab(offset, QTextOption::LeftTab));
            }
        }
        auto textOption = m_output->document()->defaultTextOption();
        textOption.setTabs(stops);
        m_output->document()->setDefaultTextOption(textOption);
        const auto alignHeading = [this, consoleHeading, labels, offsets] {
            const int left = m_output->viewport()->mapTo(m_output, QPoint{}).x() + 10;
            for (qsizetype i = 0; i < labels.size(); ++i)
            {
                labels[i]->adjustSize();
                labels[i]->move(left + offsets[i] - m_output->horizontalScrollBar()->value(),
                    (consoleHeading->height() - labels[i]->height()) / 2);
            }
        };
        connect(m_output->horizontalScrollBar(), &QScrollBar::valueChanged, consoleHeading, alignHeading);
        new LogHighlighter(m_output->document());
        consoleLayout->addWidget(m_output, 1);
        layout->addWidget(console, 1);

        auto* wrap = new QCheckBox(QStringLiteral("自动换行"), tools);
        wrap->setObjectName("runtimeLogWrap");
        auto* clear = new QPushButton(QStringLiteral("清空日志…"), tools);
        clear->setObjectName("runtimeLogClear");
        clear->setEnabled(false);
        auto* exportLog = new QPushButton(QStringLiteral("导出日志…"), tools);
        exportLog->setObjectName("runtimeLogExport");
        exportLog->setEnabled(false);
        m_levelFilter = new QComboBox(tools);
        m_levelFilter->setObjectName("runtimeLogLevel");
        m_levelFilter->setAccessibleName(QStringLiteral("日志级别"));
        m_levelFilter->addItem(QStringLiteral("全部级别"), QString{});
        for (const auto* level : {"INFO", "WARN", "ERROR", "DEBUG", "COMMAND", "RESULT"})
            m_levelFilter->addItem(QString::fromLatin1(level), QString::fromLatin1(level));
        auto* operationFilter = new QLineEdit(tools);
        operationFilter->setObjectName("runtimeLogOperation");
        operationFilter->setAccessibleName(QStringLiteral("操作编号"));
        operationFilter->setPlaceholderText(QStringLiteral("编号，如 P001"));
        operationFilter->setMaxLength(24);
        operationFilter->setFixedWidth(qMax(118, operationFilter->fontMetrics().horizontalAdvance(operationFilter->placeholderText()) + 22));
        auto* resetFilters = new QPushButton(QStringLiteral("重置筛选"), tools);
        resetFilters->setObjectName("runtimeLogResetFilters");
        resetFilters->setEnabled(false);
        auto* keywordFilter = new QLineEdit(tools);
        keywordFilter->setObjectName("runtimeLogKeyword");
        keywordFilter->setAccessibleName(QStringLiteral("正文关键词"));
        keywordFilter->setPlaceholderText(QStringLiteral("筛选正文关键词"));
        keywordFilter->setClearButtonEnabled(true);
        m_exportScope = new QComboBox(tools);
        m_exportScope->setObjectName("runtimeLogExportScope");
        m_exportScope->setAccessibleName(QStringLiteral("日志导出范围"));
        m_exportScope->addItem(QStringLiteral("导出范围：当前筛选"), false);
        m_exportScope->addItem(QStringLiteral("导出范围：全部保留日志"), true);
        auto* filters = new QHBoxLayout;
        filters->setSpacing(8);
        filters->addWidget(m_levelFilter);
        filters->addWidget(operationFilter);
        filters->addWidget(keywordFilter, 1);
        filters->addWidget(resetFilters);
        toolsLayout->addLayout(filters);

        auto* outputActions = new QHBoxLayout;
        outputActions->setSpacing(8);
        outputActions->addWidget(wrap);
        outputActions->addStretch();
        outputActions->addWidget(m_exportScope);
        outputActions->addWidget(exportLog);
        outputActions->addWidget(clear);
        toolsLayout->addLayout(outputActions);

        auto* status = new QFrame(this);
        status->setObjectName("runtimeLogStatus");
        auto* statusLayout = new QVBoxLayout(status);
        statusLayout->setContentsMargins(10, 6, 10, 6);
        statusLayout->setSpacing(4);
        m_count = new QLabel(status);
        m_count->setObjectName("runtimeLogCount");
        auto* latest = new QPushButton(QStringLiteral("跳到最新日志"), status);
        latest->setObjectName("runtimeLogLatest");
        auto* footer = new QHBoxLayout;
        footer->setSpacing(8);
        footer->addWidget(m_count);
        footer->addStretch();
        auto* followLatest = new QCheckBox(QStringLiteral("跟随最新日志"), status);
        followLatest->setObjectName("runtimeLogFollow");
        followLatest->setChecked(true);
        footer->addWidget(followLatest);
        footer->addWidget(latest);
        statusLayout->addLayout(footer);
        auto* footerHint = new QLabel(QStringLiteral("关闭窗口只隐藏日志，不会停止任务；日志不会自动保存。"), status);
        footerHint->setObjectName("runtimeLogFooterHint");
        footerHint->setWordWrap(true);
        statusLayout->addWidget(footerHint);
        layout->addWidget(status);
        applyVisualStyle();
        alignHeading();
        QTimer::singleShot(0, consoleHeading, alignHeading);

        // Widget construction order differs from the visual rows.
        QWidget::setTabOrder({m_levelFilter, operationFilter, keywordFilter, resetFilters, wrap,
            m_exportScope, exportLog, clear, m_output, followLatest, latest});

        auto* vertical = m_output->verticalScrollBar();
        const auto updateLatest = [this, vertical, latest] {
            latest->setEnabled(!m_followEnabled || vertical->value() < vertical->maximum());
        };
        connect(vertical, &QScrollBar::valueChanged, latest, updateLatest);
        connect(vertical, &QScrollBar::rangeChanged, latest, updateLatest);
        connect(followLatest, &QCheckBox::toggled, this, [this, vertical, updateLatest](bool enabled) {
            m_followEnabled = enabled;
            m_followOnShow = enabled;
            m_positionOnShow = vertical->value();
            if (enabled) vertical->setValue(vertical->maximum());
            updateLatest();
        });
        connect(latest, &QPushButton::clicked, this, [this, vertical, followLatest] {
            followLatest->setChecked(true);
            m_followOnShow = true;
            vertical->setValue(vertical->maximum());
        });
        updateLatest();
        updateCount();
        m_clear = clear;
        m_export = exportLog;
        exportLog->setToolTip(QStringLiteral("按所选范围保存为 UTF-8 文本。分享前请检查文件内容。"));
        connect(m_exportScope, &QComboBox::currentIndexChanged, this, [this] { updateActions(); });
        const auto applyFilters = [this, operationFilter, keywordFilter, resetFilters] {
            const auto level = m_levelFilter->currentData().toString();
            const auto operation = operationFilter->text().trimmed().toUpper();
            const auto keyword = keywordFilter->text().trimmed();
            resetFilters->setEnabled(m_levelFilter->currentIndex() != 0 || !operationFilter->text().isEmpty() ||
                !keywordFilter->text().isEmpty());
            if (level == m_filter && operation == m_operation && keyword == m_keyword) return;
            m_filter = level;
            m_operation = operation;
            m_keyword = keyword;
            rebuildView();
        };
        connect(m_levelFilter, &QComboBox::currentIndexChanged, this, applyFilters);
        connect(operationFilter, &QLineEdit::textChanged, this, applyFilters);
        connect(keywordFilter, &QLineEdit::textChanged, this, applyFilters);
        connect(resetFilters, &QPushButton::clicked, this, [this, operationFilter, keywordFilter, applyFilters] {
            const QSignalBlocker levelBlocker(m_levelFilter);
            const QSignalBlocker operationBlocker(operationFilter);
            const QSignalBlocker keywordBlocker(keywordFilter);
            m_levelFilter->setCurrentIndex(0);
            operationFilter->clear();
            keywordFilter->clear();
            applyFilters();
        });
        connect(exportLog, &QPushButton::clicked, this, [this] { exportCurrentLog(); });
        connect(clear, &QPushButton::clicked, this, [this] {
            if (QMessageBox::question(this, QStringLiteral("清空运行日志"),
                    QStringLiteral("要清空当前会话的全部日志吗？这也会清除被筛选隐藏的日志。清空后无法恢复。"),
                    QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
                return;

            m_followOnShow = true;
            m_positionOnShow = 0;
            m_entries.clear();
            m_output->clear();
            updateActions();
        });
        connect(wrap, &QCheckBox::toggled, this, [this](bool enabled) {
            auto* vertical = m_output->verticalScrollBar();
            const auto position = vertical->value();
            const bool follow = m_followEnabled && position >= vertical->maximum();
            m_output->setLineWrapMode(enabled ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
            m_output->horizontalScrollBar()->setValue(m_output->horizontalScrollBar()->minimum());
            vertical->setValue(follow ? vertical->maximum() : position);
        });
    }
    void appendLine(const QString& level, QString text, const QString& operation = {}, qsizetype bodyStart = 0)
    {
        // Keep one document block per retained entry, including tool-supplied text.
        text.replace(u'\r', u' ').replace(u'\n', u' ').replace(QChar(0x2029), u' ');
        auto* scroll = m_output->verticalScrollBar();
        const int position = scroll->value();
        const bool follow = m_followEnabled && position >= scroll->maximum();
        if (m_entries.size() == LogCapacity)
        {
            if ((!m_filter.isEmpty() || !m_operation.isEmpty() || !m_keyword.isEmpty()) && matches(m_entries.front()))
            {
                QTextCursor cursor(m_output->document());
                cursor.movePosition(QTextCursor::NextBlock, QTextCursor::KeepAnchor);
                if (!cursor.hasSelection()) cursor.select(QTextCursor::Document);
                cursor.removeSelectedText();
            }
            m_entries.pop_front();
        }
        m_entries.push_back({level, text, operation, bodyStart});
        if (matches(m_entries.back())) m_output->appendPlainText(displayText(m_entries.back()));
        scroll->setValue(follow ? scroll->maximum() : position);
        updateActions();
    }
    void showLog()
    {
        if (isMinimized()) showNormal();
        else show();
        // Every open action should expose the prefix (timestamp/level), even
        // when the viewer was already visible and horizontally scrolled.
        m_output->horizontalScrollBar()->setValue(m_output->horizontalScrollBar()->minimum());
        raise();
        activateWindow();
    }
protected:
    void hideEvent(QHideEvent* event) override
    {
        // Hidden QTextEdit layout/scroll ranges may lag incoming blocks. Keep
        // the user's intent at the visibility boundary, not the stale range.
        if (!m_restorePending)
        {
            auto* scroll = m_output->verticalScrollBar();
            m_followOnShow = m_followEnabled && scroll->value() >= scroll->maximum();
            m_positionOnShow = scroll->value();
        }
        QDialog::hideEvent(event);
    }
    void showEvent(QShowEvent* event) override
    {
        QDialog::showEvent(event);
        m_restorePending = true;
        QTimer::singleShot(0, this, [this]
        {
            if (!isVisible()) return;
            auto* scroll = m_output->verticalScrollBar();
            scroll->setValue(m_followEnabled && m_followOnShow ? scroll->maximum() : m_positionOnShow);
            m_output->horizontalScrollBar()->setValue(m_output->horizontalScrollBar()->minimum());
            m_restorePending = false;
        });
    }
private:
    void applyVisualStyle()
    {
        setStyleSheet(R"(
            QDialog#runtimeLogWindow { background-color: #f6f8fc; }
            QFrame#runtimeLogTools, QFrame#runtimeLogStatus {
                background-color: #ffffff; border: 1px solid #dce3ee; border-radius: 8px;
            }
            QLabel#runtimeLogHeading {
                color: #26374e; font-weight: bold; padding-left: 8px;
                border-left: 3px solid #2563eb;
            }
            QLabel#runtimeLogCount { color: #26374e; font-weight: bold; }
            QLabel#runtimeLogFooterHint { color: #526176; }
            #runtimeLogTools QCheckBox, #runtimeLogStatus QCheckBox { color: #26374e; }
            #runtimeLogTools QLineEdit, #runtimeLogTools QComboBox,
            #runtimeLogTools QPushButton, #runtimeLogStatus QPushButton {
                background-color: #ffffff; color: #26374e;
                border: 1px solid #dce3ee; border-radius: 6px; padding: 4px 8px;
            }
            #runtimeLogTools QLineEdit { placeholder-text-color: #526176; }
            #runtimeLogTools QComboBox { padding-right: 22px; }
            #runtimeLogTools QComboBox QAbstractItemView {
                background-color: #ffffff; color: #26374e;
                selection-background-color: #e9f0ff; selection-color: #26374e;
            }
            #runtimeLogTools QPushButton:enabled:hover, #runtimeLogStatus QPushButton:enabled:hover {
                background-color: #f6f8fc; border-color: #9eb4d2;
            }
            #runtimeLogTools QPushButton:enabled:pressed, #runtimeLogStatus QPushButton:enabled:pressed {
                background-color: #e9f0ff; border-color: #2563eb;
            }
            #runtimeLogTools QPushButton#runtimeLogExport { font-weight: bold; }
            #runtimeLogTools QPushButton#runtimeLogExport:enabled {
                background-color: #edf3ff; color: #174aa6; border-color: #9ebbf0;
            }
            #runtimeLogTools QPushButton#runtimeLogExport:enabled:hover { background-color: #e0ebff; }
            #runtimeLogTools QPushButton#runtimeLogExport:enabled:pressed { background-color: #d1e2ff; }
            #runtimeLogTools QPushButton:disabled, #runtimeLogStatus QPushButton:disabled {
                background-color: #f1f4f8; color: #64758b;
            }
            #runtimeLogTools QLineEdit:focus, #runtimeLogTools QComboBox:focus,
            #runtimeLogTools QPushButton:enabled:focus, #runtimeLogStatus QPushButton:enabled:focus,
            #runtimeLogTools QPushButton#runtimeLogExport:enabled:focus { border-color: #2563eb; }
            QWidget#runtimeLogConsoleHeading {
                background-color: #1c2534;
                border-top-left-radius: 8px; border-top-right-radius: 8px;
            }
            QWidget#runtimeLogConsoleHeading QLabel { color: #afbdd2; background: transparent; }
            QPlainTextEdit#runtimeLogOutput {
                background-color: #151c28; color: #d6deeb;
                border: 1px solid #263246;
                border-bottom-left-radius: 8px; border-bottom-right-radius: 8px;
                selection-background-color: #315d89; selection-color: #ffffff;
                placeholder-text-color: #9caeca;
            }
            QPlainTextEdit#runtimeLogOutput:focus { border-color: #8bb7ff; }
        )");
    }

    static constexpr int LogCapacity = 20000;
    struct Entry { QString level; QString text; QString operation; qsizetype bodyStart; };
    bool matches(const Entry& entry) const
    {
        return (m_filter.isEmpty() || entry.level == m_filter) &&
               (m_operation.isEmpty() || entry.operation == m_operation) &&
               (m_keyword.isEmpty() || QStringView(entry.text).mid(entry.bodyStart).contains(m_keyword, Qt::CaseInsensitive));
    }
    static QString displayText(const Entry& entry)
    {
        if (entry.bodyStart <= 0 || entry.bodyStart > entry.text.size()) return entry.text;
        static const QRegularExpression prefix(QStringLiteral(R"(^(\[[0-9:.]+\]) (\[[A-Z]+\]) (\[[^\]\t]+\]) (\[[A-Z0-9-]+\]) $)"));
        const auto match = prefix.match(entry.text.left(entry.bodyStart));
        if (!match.hasMatch()) return entry.text;
        return match.captured(1) + u'\t' + match.captured(2) + u'\t' + match.captured(3) + u'\t' +
            match.captured(4) + u'\t' + entry.text.mid(entry.bodyStart);
    }
    void rebuildView()
    {
        QStringList visible;
        for (const auto& entry : m_entries)
            if (matches(entry)) visible.append(displayText(entry));
        m_output->setPlainText(visible.join(u'\n'));
        m_output->horizontalScrollBar()->setValue(0);
        m_output->verticalScrollBar()->setValue(m_output->verticalScrollBar()->maximum());
        m_followOnShow = true;
        m_positionOnShow = 0;
        updateActions();
    }
    void updateActions()
    {
        const bool hasEntries = !m_entries.empty();
        m_clear->setEnabled(hasEntries);
        m_export->setEnabled(exportAllRetained() ? hasEntries : !m_output->document()->isEmpty());
        const auto hint = hasEntries ? QStringLiteral("没有匹配的日志。可调整条件或点击「重置筛选」。")
                                     : QStringLiteral("暂无运行日志");
        if (m_output->placeholderText() != hint)
            m_output->setPlaceholderText(hint);
        updateCount();
    }
    void updateCount()
    {
        const int shown = m_output->document()->isEmpty() ? 0 : m_output->blockCount();
        const auto text = QStringLiteral("显示 %1 / 保留 %2 条").arg(shown).arg(m_entries.size());
        if (m_count->text() != text) m_count->setText(text);
    }

    QLabel* m_count = nullptr;
    std::deque<Entry> m_entries;
    QString m_filter;
    QString m_operation;
    QString m_keyword;
    QComboBox* m_levelFilter = nullptr;
    QPushButton* m_clear = nullptr;
    QPushButton* m_export = nullptr;
    QComboBox* m_exportScope = nullptr;

    bool exportAllRetained() const { return m_exportScope->currentData().toBool(); }

    void exportCurrentLog()
    {
        const bool allRetained = exportAllRetained();
        const int visibleCount = m_output->document()->isEmpty() ? 0 : m_output->blockCount();
        const auto recordCount = allRetained ? static_cast<qsizetype>(m_entries.size()) : visibleCount;
        if (recordCount == 0) return;

        // Tab alignment is presentation only. Export the original retained text in either scope.
        QStringList lines;
        lines.reserve(recordCount);
        for (const auto& entry : m_entries)
            if (allRetained || matches(entry)) lines.append(entry.text);
        const auto text = LogSanitizer::sanitize(lines.join(u'\n')).toUtf8();
        if (text.isEmpty()) return;

        const auto scope = allRetained ? QStringLiteral("全部保留日志") : QStringLiteral("当前筛选");
        auto prompt = QStringLiteral("将导出「%1」，共 %2 条记录。").arg(scope).arg(recordCount);
        if (allRetained && recordCount > visibleCount)
            prompt += QStringLiteral("\n其中 %1 条被当前筛选隐藏。").arg(recordCount - visibleCount);
        prompt += QStringLiteral("\n分享前请检查导出文件中的本地路径和媒体标题。");
        QMessageBox confirmation(QMessageBox::Question, QStringLiteral("确认导出日志"), prompt,
            QMessageBox::Yes | QMessageBox::Cancel, this);
        confirmation.button(QMessageBox::Yes)->setText(QStringLiteral("继续导出"));
        confirmation.setDefaultButton(QMessageBox::Cancel);
        if (confirmation.exec() != QMessageBox::Yes) return;

        const auto name = QStringLiteral("MediaDownloader-log-%1.txt")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
        QFileDialog dialog(this, QStringLiteral("导出运行日志"), QString{}, QStringLiteral("文本文件 (*.txt)"));
        dialog.setAcceptMode(QFileDialog::AcceptSave);
        dialog.setDefaultSuffix(QStringLiteral("txt"));
        dialog.selectFile(name);
        if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) return;

        QSaveFile file(dialog.selectedFiles().first());
        if (!file.open(QIODevice::WriteOnly) || file.write(text) != text.size() || !file.commit())
        {
            QMessageBox::warning(this, QStringLiteral("导出失败"),
                QStringLiteral("无法保存日志。请选择可写的位置并重试。"));
            return;
        }
        const QFileInfo savedFile(file.fileName());
        QMessageBox completion(QMessageBox::Information, QStringLiteral("导出完成"),
            QStringLiteral("日志已保存为 UTF-8 文本。分享前请检查内容，包括本地路径和媒体标题。"),
            QMessageBox::Ok, this);
        completion.setTextFormat(Qt::PlainText);
        completion.setDetailedText(QDir::toNativeSeparators(savedFile.absoluteFilePath()));
        auto* openFolder = completion.addButton(QStringLiteral("打开保存文件夹"), QMessageBox::ActionRole);
        completion.setDefaultButton(QMessageBox::Ok);
        completion.setEscapeButton(QMessageBox::Ok);
        completion.exec();
        if (completion.clickedButton() == openFolder)
            OpenOutputFolder::open(this, savedFile.absolutePath());
    }

    bool m_followEnabled = true;
    bool m_followOnShow = true;
    bool m_restorePending = false;
    int m_positionOnShow = 0;
    QPlainTextEdit* m_output = nullptr;
};
