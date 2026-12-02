#pragma once
#include "../application/PendingDownloadItem.h"
#include "PendingItemDetail.h"
#include "WorkbenchTaskVisuals.h"
#include "../../core/YtDlpEngine.h"
#ifndef Q_MOC_RUN
#include "../../core/LogSanitizer.h"
#endif
#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QStringList>
#include <QTableWidget>
#include <QHeaderView>
#include <QSignalBlocker>
#include <QUrl>
#include <QResizeEvent>
#include <QFrame>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <algorithm>
#include <climits>
#include <functional>

// Session-local inputs only. No parsing, settings, credentials, process or file I/O.
class PendingBatchPanel final : public QWidget
{
    class PendingRowDelegate final : public QStyledItemDelegate
    {
    public:
        using QStyledItemDelegate::QStyledItemDelegate;

        void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
        {
            QStyledItemDelegate::paint(painter, option, index);
            if (index.column() == 0 && option.state.testFlag(QStyle::State_Selected))
                painter->fillRect(QRect(option.rect.topLeft(), QSize(3, option.rect.height())), QColor(24, 91, 193));
        }
    };

public:
    enum class ParseState { Unparsed, Parsing, Parsed, Failed, Stopped };
    struct Inspection
    {
        ParseState state = ParseState::Unparsed;
        std::optional<VideoInfo> video;
        std::optional<quint64> cookieRevision;
        InspectionFailure failure = InspectionFailure::Unconfirmed;
    };

    explicit PendingBatchPanel(QWidget* parent = nullptr, bool compact = false) : QWidget(parent), m_compact(compact)
    {
        auto* layout = new QVBoxLayout(this);
        layout->setSizeConstraint(QLayout::SetMinimumSize);
        summary = new QLabel(this); summary->setTextFormat(Qt::PlainText); summary->setWordWrap(true);
        m_columns = new QBoxLayout(QBoxLayout::TopToBottom);
        QWidget* paneParent = this;
        if (m_compact)
        {
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(6);
            m_compactHeading = new QLabel(QStringLiteral("待执行链接"), this);
            m_compactHeading->setObjectName("sectionTitle");
            summary->setObjectName("mutedText");
            summary->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_compactHeader = new QHBoxLayout;
            m_compactHeader->addWidget(m_compactHeading);
            m_compactHeader->addWidget(summary, 1);
            layout->addLayout(m_compactHeader);

            auto* frame = new QFrame(this);
            frame->setObjectName("pendingWorkspaceFrame");
            frame->setStyleSheet(QStringLiteral(
                "QFrame#pendingWorkspaceFrame { background: white; border: 1px solid #CDD8E6; border-radius: 7px; }"
                "QFrame#pendingWorkspaceDivider { background: #D8E0EA; border: none; }"));
            m_columns->setContentsMargins(1, 1, 1, 1);
            m_columns->setSpacing(0);
            frame->setLayout(m_columns);
            layout->addWidget(frame);
            paneParent = frame;
        }
        else
        {
            layout->addWidget(summary);
            m_columns->setSpacing(14);
            layout->addLayout(m_columns);
        }
        auto* listPane = new QWidget(paneParent);
        auto* detailPane = new QWidget(paneParent);
        auto* listLayout = new QVBoxLayout(listPane);
        auto* detailLayout = new QVBoxLayout(detailPane);
        listLayout->setContentsMargins(0, 0, 0, 0);
        detailLayout->setContentsMargins(0, 0, 0, 0);
        m_columns->addWidget(listPane, m_compact ? 0 : 3);
        if (m_compact)
        {
            listLayout->setContentsMargins(9, 7, 9, 7);
            detailLayout->setContentsMargins(12, 9, 12, 9);
            m_divider = new QFrame(paneParent);
            m_divider->setObjectName("pendingWorkspaceDivider");
            m_divider->setFixedHeight(1);
            m_columns->addWidget(m_divider);
        }
        m_detailIndex = m_columns->count();
        m_columns->addWidget(detailPane, m_compact ? 0 : 2);
        auto* hint = new QLabel(QStringLiteral("「开始待执行下载…」仅将勾选的项目列入确认；高亮用于查看详情或移除。自动项开始时读取设置，精确项使用添加时的参数快照。\n未勾选项继续暂存；关闭程序不保留；移除/清空不删除文件。"), this);
        hint->setTextFormat(Qt::PlainText);
        hint->setWordWrap(true);
        if (m_compact)
        {
            hint->setToolTip(hint->text());
            hint->setText(QStringLiteral("勾选决定本次下载范围，高亮用于查看详情或移除。"));
            hint->setObjectName("mutedText");
        }
        m_actionRow = new QHBoxLayout;
        startButton = new QPushButton(QStringLiteral("开始待执行下载…"), this);
        startButton->setObjectName("primaryButton");
        clearButton = new QPushButton(QStringLiteral("清空待执行"), this);
        removeButton = new QPushButton(QStringLiteral("移除所选"), this);
        removeButton->setToolTip(QStringLiteral("仅移除当前高亮暂存项，不删除文件；剩余项重新编号"));
        m_actionRow->addWidget(startButton);
        m_actionRow->addWidget(removeButton);
        m_actionRow->addWidget(clearButton);
        m_actionRow->addStretch();
        listLayout->addLayout(m_actionRow);
        table = new QTableWidget(0, 3, this);
        table->setHorizontalHeaderLabels({QStringLiteral("输入序号"), QStringLiteral("检查状态"), QStringLiteral("下载")});
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->setSortingEnabled(false);
        table->verticalHeader()->hide();
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        if (m_compact)
        {
            listPane->setMinimumWidth(360);
            detailPane->setMinimumWidth(220);
            table->setFrameShape(QFrame::NoFrame);
            table->setShowGrid(false);
            table->setItemDelegate(new PendingRowDelegate(table));
            table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
            table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
            table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
            table->setStyleSheet(QStringLiteral(
                "QTableWidget { selection-background-color: #EBF3FF; selection-color: #26374C; }"
                "QTableWidget::item { padding-left: 7px; border-bottom: 1px solid #E0E7F0; }"
                "QTableWidget::item:selected { background-color: #EBF3FF; color: #26374C; }"
                "QHeaderView::section { padding: 4px 7px; }"));
        }
        table->horizontalHeader()->setSectionsClickable(true);
        table->horizontalHeaderItem(2)->setToolTip(QStringLiteral("点击本列表头：全部已勾选时取消全选，否则全选；不改变高亮行"));
        connect(table->horizontalHeader(), &QHeaderView::sectionClicked, this,
            [this](int column) { if (column == 2) toggleAllChecked(); });
        table->setMinimumHeight(m_compact ? 126 : 160);
        table->setMaximumHeight(m_compact ? 126 : 240);
        listLayout->addWidget(table);
        listLayout->addStretch();
        auto* detailHeading = new QLabel(QStringLiteral("所选待执行项目详情"), this);
        detailHeading->setObjectName("sectionTitle");
        detailHeading->setTextFormat(Qt::PlainText);
        detailHeading->setWordWrap(true);
        detailLayout->addWidget(detailHeading);
        detail = new QLabel(this);
        detail->setTextFormat(Qt::PlainText); detail->setWordWrap(true);
        detail->setTextInteractionFlags(Qt::TextSelectableByMouse);
        detail->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        detailLayout->addWidget(detail);
        restoreButton = new QPushButton(QStringLiteral("恢复自动规则…"), this);
        restoreButton->setToolTip(QStringLiteral("仅当前高亮的精确项；确认后丢弃该项冻结参数，执行时读取当前设置"));
        auto* strategyRow = new QHBoxLayout;
        strategyRow->addWidget(restoreButton); strategyRow->addStretch(); detailLayout->addLayout(strategyRow);
        auto* checkRow = new QHBoxLayout;
        precheckButton = new QPushButton(QStringLiteral("联网检查所选…"), this);
        cancelCheckButton = new QPushButton(QStringLiteral("取消检查"), this);
        checkRow->addWidget(precheckButton); checkRow->addWidget(cancelCheckButton); checkRow->addStretch();
        detailLayout->addLayout(checkRow);
        detailLayout->addStretch();
        if (m_compact)
        {
            startButton->setToolTip(hint->toolTip());
            hint->hide();
        }
        else
            layout->addWidget(hint);
        cancelCheckButton->setEnabled(false);
        connect(precheckButton, &QPushButton::clicked, this, [this] {
            const int row = m_workbench ? selectedRow() : selectedAutomaticRow();
            if (m_busy || m_requesting || row < 0 || !requestCheck) return;
            m_requesting = true; refresh();
            requestCheck(row, QString(m_urls.at(row)));
            m_requesting = false; refresh();
        });
        connect(cancelCheckButton, &QPushButton::clicked, this, [this] {
            if (cancelCheck) cancelCheck();
        });
        connect(restoreButton, &QPushButton::clicked, this, [this] { restoreSelectedAutomatic(); });
        connect(table->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { refresh(); });
        connect(table, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* item) {
            if (item->column() != 2 || item->row() < 0 || item->row() >= m_checked.size()) return;
            if (m_busy || m_requesting)
            {
                const QSignalBlocker blocker(table);
                item->setCheckState(m_checked.at(item->row()) ? Qt::Checked : Qt::Unchecked);
                return;
            }
            m_checked[item->row()] = item->checkState() == Qt::Checked;
            refresh();
        });
        connect(removeButton, &QPushButton::clicked, this, [this] { removeSelected(); });
        confirmClear = [this](qsizetype count) {
            return QMessageBox::question(this, QStringLiteral("清空待执行"),
                QStringLiteral("清空全部 %1 个待执行项目（包括未勾选项），并丢弃其中的精确快照？\n"
                    "本操作不删除文件，也不开始下载。").arg(count),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
        };
        connect(clearButton, &QPushButton::clicked, this, [this] {
            if (m_busy || m_requesting || m_urls.isEmpty() || !confirmClear) return;
            m_requesting = true; refresh();
            const bool confirmed = confirmClear(m_urls.size());
            m_requesting = false;
            if (confirmed && !m_busy) clear();
            else refresh();
        });
        connect(startButton, &QPushButton::clicked, this, [this] {
            if (m_busy || m_requesting || !requestStart) return;
            QList<PendingDownloadItem> snapshot;
            QList<int> indices;
            for (int i = 0; i < m_urls.size(); ++i)
                if (m_checked.at(i)) { snapshot.append({m_urls.at(i), m_exact.at(i)}); indices.append(i); }
            if (snapshot.isEmpty()) return;
            const auto selected = table->selectionModel()->selectedRows();
            const int highlighted = selected.size() == 1 ? selected.first().row() : -1;
            m_requesting = true; refresh();
            const bool handedOff = requestStart(snapshot);
            if (handedOff)
            {
                int retainedRow = -1;
                if (highlighted >= 0)
                {
                    // The captured indices are ascending; only removals before the highlight shift it.
                    const auto firstNotBefore = std::lower_bound(indices.cbegin(), indices.cend(), highlighted);
                    if (firstNotBefore == indices.cend() || *firstNotBefore != highlighted)
                        retainedRow = highlighted - static_cast<int>(firstNotBefore - indices.cbegin());
                }
                for (auto it = indices.crbegin(); it != indices.crend(); ++it)
                    eraseRow(*it);
                rebuild(retainedRow);
            }
            m_requesting = false; refresh();
        });
        refresh();
    }
    bool append(const QStringList& urls)
    {
        if (m_busy || m_requesting || urls.isEmpty() || urls.size() > INT_MAX - m_urls.size()) return false;
        auto next = m_urls; next.append(urls);
        auto checked = m_checked; checked.append(QList<bool>(urls.size(), true));
        auto exact = m_exact; exact.append(QList<std::optional<DownloadRequests::DownloadRequest>>(urls.size()));
        m_urls.swap(next); m_checked.swap(checked); m_exact.swap(exact);
        m_checkResults.append(QList<QString>(urls.size()));
        m_inspections.append(QList<Inspection>(urls.size()));
        appendTableRows(); refresh(); return true;
    }
    bool appendExact(const DownloadRequests::DownloadRequest& request)
    {
        if (m_busy || m_requesting || m_urls.size() >= INT_MAX || !validPendingItem({request.url(), request})) return false;
        auto urls = m_urls; auto checked = m_checked; auto exact = m_exact;
        urls.append(request.url()); checked.append(true); exact.append(request);
        m_urls.swap(urls); m_checked.swap(checked); m_exact.swap(exact);
        m_checkResults.append(QString{}); m_inspections.append(Inspection{}); appendTableRows(); refresh(); return true;
    }
    QStringList urls() const { return m_urls; }
    void clear()
    {
        if (m_busy || m_requesting || m_urls.isEmpty()) return;
        m_urls.clear(); m_checked.clear(); m_exact.clear(); m_checkResults.clear(); m_inspections.clear(); rebuild(); refresh();
    }
    bool removeSelected()
    {
        if (m_busy || m_requesting) return false;
        const auto selected = table->selectionModel()->selectedRows();
        if (selected.size() != 1) return false;
        const int row = selected.first().row();
        if (row < 0 || row >= m_urls.size()) return false;
        eraseRow(row);
        rebuild(); refresh(); return true;
    }
    bool toggleAllChecked()
    {
        if (m_busy || m_requesting || m_checked.isEmpty()) return false;
        bool all = true;
        for (const bool value : m_checked) if (!value) { all = false; break; }
        {
            const QSignalBlocker blocker(table);
            for (int row = 0; row < m_checked.size(); ++row)
            {
                m_checked[row] = !all;
                table->item(row, 2)->setCheckState(!all ? Qt::Checked : Qt::Unchecked);
            }
        }
        refresh(); return true;
    }
    bool restoreSelectedAutomatic()
    {
        if (m_busy || m_requesting || !confirmAutomatic) return false;
        const auto selected = table->selectionModel()->selectedRows();
        if (selected.size() != 1) return false;
        const int row = selected.first().row();
        if (row < 0 || row >= m_exact.size() || !m_exact.at(row)) return false;
        m_requesting = true; refresh();
        const bool confirmed = confirmAutomatic();
        if (confirmed && !m_busy)
        {
            m_exact[row].reset();
            if (!m_workbench)
            {
                const QSignalBlocker blocker(table);
                table->item(row, 1)->setText(automaticStatus(row));
            }
            table->viewport()->update();
        }
        m_requesting = false; refresh();
        return confirmed && !m_busy;
    }
    void setExecutionBusy(bool busy) { m_busy = busy; refresh(); }
    int selectedRow() const
    {
        const auto rows = table->selectionModel()->selectedRows();
        return rows.size() == 1 ? rows.first().row() : -1;
    }
    QList<int> checkedRows() const
    {
        QList<int> result;
        for (int row = 0; row < m_checked.size(); ++row)
            if (m_checked.at(row)) result.append(row);
        return result;
    }
    const Inspection* inspection(int row) const
    {
        return row >= 0 && row < m_inspections.size() ? &m_inspections.at(row) : nullptr;
    }
    QString exactFormatId(int row) const
    {
        if (row < 0 || row >= m_exact.size() || !m_exact.at(row)) return {};
        return std::get<DownloadRequests::ExactSelection>(m_exact.at(row)->selection()).formatId;
    }
    bool setExact(int row, const DownloadRequests::DownloadRequest& request)
    {
        if (m_busy || m_requesting || row != selectedRow() || row < 0 || row >= m_urls.size() ||
            !validPendingItem({m_urls.at(row), request})) return false;
        m_exact[row] = request;
        table->viewport()->update();
        refresh();
        return true;
    }
    void setInspection(int row, ParseState state, std::optional<VideoInfo> video = {},
        std::optional<quint64> cookieRevision = {}, InspectionFailure failure = InspectionFailure::Unconfirmed)
    {
        if (!inspection(row)) return;
        m_inspections[row] = {state, std::move(video), cookieRevision, failure};
        table->item(row, 1)->setText(parseLabel(state));
        table->viewport()->update();
        refresh();
        if (row == selectedRow() && onSelection) onSelection(row);
    }
    void setActiveInspection(int row, bool cancellable)
    {
        m_activeInspection = row;
        m_canStopInspection = cancellable;
        refresh();
    }
    std::function<void(int)> onSelection;
    void showCheckResult(int row, const QString& result)
    {
        if (row < 0 || row >= m_checkResults.size() || m_exact.at(row)) return;
        m_checkResults[row] = result;
        table->item(row, 1)->setText(automaticStatus(row));
        refresh();
    }
    void setCheckCancellable(bool enabled) { cancelCheckButton->setEnabled(enabled); }
    std::function<void(int, const QString&)> requestCheck;
    std::function<void()> cancelCheck;
    // true only after the caller registered this snapshot with the execution queue.
    std::function<bool(const QList<PendingDownloadItem>&)> requestStart;
    std::function<bool()> confirmAutomatic;
    std::function<bool(qsizetype)> confirmClear;
    void useWorkbenchSpace()
    {
        if (!m_compact || m_workbench) return;
        m_workbench = true;
        precheckButton->setText(QStringLiteral("解析视频"));
        precheckButton->setObjectName("workbenchParseTask");
        precheckButton->setToolTip(QStringLiteral("匿名解析当前任务，获取可用格式"));
        cancelCheckButton->setText(QStringLiteral("停止解析"));
        cancelCheckButton->setObjectName("workbenchStopParse");
        auto* outer = qobject_cast<QVBoxLayout*>(layout());
        auto* frame = findChild<QFrame*>(QStringLiteral("pendingWorkspaceFrame"));
        auto* listPane = m_columns->itemAt(0)->widget();
        auto* detailPane = m_columns->itemAt(m_detailIndex)->widget();
        auto* list = qobject_cast<QVBoxLayout*>(listPane->layout());
        auto* detailLayout = qobject_cast<QVBoxLayout*>(detailPane->layout());

        // Move the existing button layout, not the buttons: the caller may mount any of
        // the public buttons and summary elsewhere without changing their connections.
        list->removeItem(m_actionRow);
        outer->addLayout(m_actionRow);
        outer->removeItem(m_compactHeader);
        m_compactHeading->hide();
        if (m_compactHeader->indexOf(summary) != -1)
        {
            m_compactHeader->removeWidget(summary);
            m_actionRow->addWidget(summary);
        }
        delete m_compactHeader;
        m_compactHeader = nullptr;
        delete list->takeAt(list->count() - 1); // former trailing stretch
        list->setContentsMargins(1, 1, 1, 1);
        list->setSpacing(0);
        list->setStretchFactor(table, 1);
        detailLayout->setContentsMargins(22, 18, 22, 18);
        detailLayout->setSpacing(10);
        detailPane->setMinimumWidth(250);
        listPane->setObjectName("workbenchPendingListCard");
        detailPane->setObjectName("workbenchPendingDetailCard");
        frame->setStyleSheet(QString{});
        WorkbenchTaskVisuals::styleCard(listPane);
        WorkbenchTaskVisuals::styleCard(detailPane);
        m_divider->hide();
        m_columns->setSpacing(WorkbenchTaskVisuals::CardGap);
        m_columns->setContentsMargins(0, 0, 0, 0);
        updateColumnStretch();

        table->setMinimumHeight(220);
        table->setMaximumHeight(QWIDGETSIZE_MAX);
        auto* header = new WorkbenchTaskVisuals::Header(table,
            {{0, QStringLiteral("任务 / 来源")}, {1, QStringLiteral("检查状态")}, {2, QStringLiteral("✓")}});
        table->setHorizontalHeader(header);
        header->setSectionsClickable(true);
        connect(header, &QHeaderView::sectionClicked, this,
            [this](int column) { if (column == 2) toggleAllChecked(); });
        WorkbenchTaskVisuals::styleTable(table, header, table->verticalHeader());
        header->moveSection(header->visualIndex(2), 0); // checkbox remains logical column 2
        header->setSectionResizeMode(2, QHeaderView::Fixed);
        header->resizeSection(2, 54);
        header->setSectionResizeMode(0, QHeaderView::Stretch);
        header->setSectionResizeMode(1, QHeaderView::Stretch);
        table->setItemDelegate(new WorkbenchTaskVisuals::RowDelegate(table, 2, [this](const QModelIndex& index) {
            const int row = index.row();
            if (row < 0 || row >= m_exact.size()) return WorkbenchTaskVisuals::Cell{};
            if (index.column() == 0)
                return WorkbenchTaskVisuals::Cell{index.data().toString(), itemSource(row), {}};
            if (index.column() == 1)
            {
                const auto state = m_inspections.at(row).state;
                QColor dot("#64748b");
                if (state == ParseState::Parsing) dot = QColor("#2563eb");
                if (state == ParseState::Parsed) dot = QColor("#15803d");
                if (state == ParseState::Failed) dot = QColor("#b91c1c");
                return WorkbenchTaskVisuals::Cell{parseLabel(state), {}, {}, -1, dot};
            }
            return WorkbenchTaskVisuals::Cell{};
        }));
        m_emptyHint = WorkbenchTaskVisuals::addEmptyHint(table, "workbenchPendingEmptyHint");
        if (auto* heading = qobject_cast<QLabel*>(detailLayout->itemAt(0)->widget()))
            heading->setText(QStringLiteral("任务详情"));
        m_detailLead = WorkbenchTaskVisuals::addDetailLead(detailLayout, 1);
        detail->setObjectName("workbenchPendingDetail");
        detail->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        formatButton = new QPushButton(QStringLiteral("查看专业格式"), detailPane);
        formatButton->setObjectName("workbenchTaskFormats");
        detailLayout->insertWidget(detailLayout->count() - 1, formatButton, 0, Qt::AlignLeft);
        refresh();
    }

    // Search is presentation-only: hidden rows keep their download check state.
    void setWorkbenchSearch(const QString& text)
    {
        if (!m_workbench) return;
        m_search = text.simplified();
        refresh();
    }

    QLabel* summary = nullptr;
    QLabel* detail = nullptr;
    QPushButton* startButton = nullptr;
    QPushButton* clearButton = nullptr;
    QPushButton* removeButton = nullptr;
    QPushButton* restoreButton = nullptr;
    QPushButton* precheckButton = nullptr;
    QPushButton* cancelCheckButton = nullptr;
    QPushButton* formatButton = nullptr;
    QTableWidget* table = nullptr;
protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QWidget::resizeEvent(event);
        const auto direction = event->size().width() >= 820 ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
        if (m_columns->direction() == direction) return;
        m_columns->setDirection(direction);
        const bool wide = direction == QBoxLayout::LeftToRight;
        updateColumnStretch();
        if (m_divider)
        {
            m_divider->setMinimumSize(0, 0);
            m_divider->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
            if (wide) m_divider->setFixedWidth(1);
            else m_divider->setFixedHeight(1);
        }
        layout()->invalidate();
        updateGeometry();
    }

private:
    const bool m_compact;
    bool m_workbench = false;
    QBoxLayout* m_columns = nullptr;
    QFrame* m_divider = nullptr;
    QHBoxLayout* m_compactHeader = nullptr;
    QHBoxLayout* m_actionRow = nullptr;
    QLabel* m_compactHeading = nullptr;
    QLabel* m_emptyHint = nullptr;
    WorkbenchTaskVisuals::DetailLead m_detailLead;
    QString m_search;
    int m_detailIndex = 1;
    int m_activeInspection = -1;
    int m_displayedRow = -2;
    bool m_canStopInspection = false;

    static QString parseLabel(ParseState state)
    {
        switch (state)
        {
        case ParseState::Parsing: return QStringLiteral("解析中");
        case ParseState::Parsed: return QStringLiteral("解析成功");
        case ParseState::Failed: return QStringLiteral("解析失败");
        case ParseState::Stopped: return QStringLiteral("已停止");
        default: return QStringLiteral("未解析");
        }
    }
    void eraseRow(int row)
    {
        m_urls.removeAt(row);
        m_checked.removeAt(row);
        m_exact.removeAt(row);
        m_checkResults.removeAt(row);
        m_inspections.removeAt(row);
    }

    void updateColumnStretch()
    {
        const bool wide = m_columns->direction() == QBoxLayout::LeftToRight;
        m_columns->setStretch(0, wide ? (m_workbench ? WorkbenchTaskVisuals::ListStretch : (m_compact ? 7 : 3)) : 0);
        m_columns->setStretch(m_detailIndex, wide ? (m_workbench ? WorkbenchTaskVisuals::DetailStretch : (m_compact ? 3 : 2)) : 0);
    }
    QString itemStrategy(int row) const
    {
        return m_exact.at(row) ? QStringLiteral("精确快照") : QStringLiteral("自动规则");
    }
    QString itemSource(int row) const
    {
        const QUrl url(m_urls.at(row), QUrl::StrictMode);
        const auto scheme = url.scheme();
        const auto host = url.isValid() && (scheme == QStringLiteral("https") || scheme == QStringLiteral("http"))
            ? url.host(QUrl::FullyEncoded) : QString{};
        return host.isEmpty() ? itemStrategy(row) : host + QStringLiteral(" · ") + itemStrategy(row);
    }
    void applySearch()
    {
        bool anyVisible = false;
        for (int row = 0; row < table->rowCount(); ++row)
        {
            const auto* project = table->item(row, 0);
            const bool found = project && (m_search.isEmpty()
                || (project->text() + QStringLiteral(" · ") + itemSource(row)).contains(m_search, Qt::CaseInsensitive));
            if (table->isRowHidden(row) == found) table->setRowHidden(row, !found);
            anyVisible |= found;
        }
        const auto selected = table->selectionModel()->selectedRows();
        if (!selected.isEmpty() && table->isRowHidden(selected.first().row()))
        {
            // Avoid leaving a destructive row action enabled for an invisible highlight.
            // Clearing highlight has no effect on the independent download checks.
            const QSignalBlocker blocker(table->selectionModel());
            table->clearSelection();
            table->setCurrentIndex(QModelIndex());
        }
        m_emptyHint->setText(m_urls.isEmpty() ? QStringLiteral("暂无待执行链接。\n使用「添加链接」将链接加入列表。")
            : QStringLiteral("没有符合搜索条件的待执行链接。\n清空搜索可重新显示全部项目；下载勾选不受影响。"));
        m_emptyHint->setVisible(!anyVisible);
    }
    QString automaticStatus(int row) const
    {
        return m_checkResults.at(row).isEmpty() ? QStringLiteral("自动规则（未检查）")
                                                : QStringLiteral("自动规则（见详情）");
    }
    int selectedAutomaticRow() const
    {
        const auto rows = table->selectionModel()->selectedRows();
        if (rows.size() != 1) return -1;
        const int row = rows.first().row();
        return row >= 0 && row < m_exact.size() && !m_exact.at(row) ? row : -1;
    }
    void rebuild(int retainedRow = -1)
    {
        m_displayedRow = -2;
        const QSignalBlocker blocker(table);
        const QSignalBlocker selectionBlocker(table->selectionModel());
        table->clearContents();
        populateTableRows(0);
        table->clearSelection(); table->setCurrentIndex(QModelIndex());
        if (retainedRow >= 0) table->selectRow(retainedRow);
    }
    void appendTableRows()
    {
        // Keep existing model indexes and table items intact on tail insertions.
        const QSignalBlocker blocker(table);
        populateTableRows(table->rowCount());
    }
    void populateTableRows(int first)
    {
        table->setRowCount(static_cast<int>(m_urls.size()));
        for (int row = first; row < table->rowCount(); ++row)
        {
            const auto setLabel = [this, row](int column, const QString& label) {
                auto* item = new QTableWidgetItem(label);
                item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
                table->setItem(row, column, item);
            };
            setLabel(0, m_compact ? QStringLiteral("输入 %1").arg(row + 1) : QString::number(row + 1));
            setLabel(1, m_workbench ? parseLabel(m_inspections.at(row).state)
                : m_exact.at(row) ? QStringLiteral("精确快照（未验证下载）") : automaticStatus(row));
            auto* check = new QTableWidgetItem;
            check->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
            check->setCheckState(m_checked.at(row) ? Qt::Checked : Qt::Unchecked);
            table->setItem(row, 2, check);
        }
    }
    void refresh()
    {
        qsizetype checked = 0;
        qsizetype checkedExact = 0;
        for (qsizetype row = 0; row < m_checked.size(); ++row)
        {
            if (!m_checked.at(row)) continue;
            ++checked;
            if (m_exact.at(row)) ++checkedExact;
        }
        {
            const QSignalBlocker blocker(table);
            table->horizontalHeaderItem(2)->setText(QStringLiteral("下载 %1/%2").arg(checked).arg(m_urls.size()));
        }
        const auto fullSummary = QStringLiteral("待执行链接：%1；本次勾选：%2（精确快照：%3；自动规则：%4）\n保留顺序及重复；尚未检查可下载性。")
            .arg(m_urls.size()).arg(checked).arg(checkedExact).arg(checked - checkedExact);
        if (m_compact)
        {
            summary->setText(QStringLiteral("共 %1 项 · 已勾选 %2 项").arg(m_urls.size()).arg(checked));
            summary->setToolTip(fullSummary);
        }
        else
        {
            summary->setText(fullSummary);
        }
        if (m_workbench) applySearch();
        const auto rows = table->selectionModel()->selectedRows();
        const int selected = rows.size() == 1 ? rows.first().row() : -1;
        if (selected >= 0 && selected < m_urls.size())
        {
            const auto& inspection = m_inspections.at(selected);
            auto status = parseLabel(inspection.state);
            if (inspection.state == ParseState::Failed)
                status += QStringLiteral("\n失败原因：") + inspectionFailureLabel(inspection.failure);
            auto result = m_checkResults.at(selected);
            if (m_workbench)
                result = inspection.state == ParseState::Unparsed ? LogSanitizer::sanitize(result) : status;
            auto fullDetail = pendingItemDetail({m_urls.at(selected), m_exact.at(selected)}, selected,
                static_cast<int>(m_urls.size()), m_checked.at(selected), result);
            if (m_workbench)
                m_detailLead.set(QStringLiteral("输入 %1").arg(selected + 1),
                    QStringLiteral("%1 · %2").arg(itemStrategy(selected), m_checked.at(selected)
                        ? QStringLiteral("本次已勾选") : QStringLiteral("本次未勾选")));
            if (m_workbench)
            {
                detail->setText(QStringLiteral("格式策略\n%1\n\n检查状态\n%2")
                    .arg(itemStrategy(selected), status));
                if (m_exact.at(selected) && inspection.state != ParseState::Unparsed)
                    fullDetail += QStringLiteral("\n检查状态：") + status;
                detail->setToolTip(QStringLiteral("<qt>") + fullDetail.toHtmlEscaped().replace(u'\n', QStringLiteral("<br>")) + QStringLiteral("</qt>"));
            }
            else if (m_compact && !m_exact.at(selected) && m_checkResults.at(selected).isEmpty())
            {
                detail->setText(QStringLiteral("输入 %1 · %2\n\n格式策略\n自动规则\n\n检查状态\n未联网检查")
                    .arg(selected + 1).arg(m_checked.at(selected) ? QStringLiteral("已勾选") : QStringLiteral("未勾选")));
                detail->setToolTip(QStringLiteral("<qt>") + fullDetail.toHtmlEscaped().replace(u'\n', QStringLiteral("<br>")) + QStringLiteral("</qt>"));
            }
            else
            {
                detail->setText(fullDetail);
                detail->setToolTip(QString{});
            }
        }
        else
        {
            if (m_workbench) m_detailLead.set(QStringLiteral("未选择项目"), {});
            detail->setText(QStringLiteral("请选择一行待执行项目查看只读详情；高亮与下载勾选分开。"));
            detail->setToolTip(QString{});
        }
        precheckButton->setEnabled(!m_busy && !m_requesting && requestCheck &&
            (m_workbench ? selected >= 0 : selectedAutomaticRow() >= 0));
        if (m_workbench)
        {
            cancelCheckButton->setEnabled(selected >= 0 && selected == m_activeInspection && m_canStopInspection);
            if (formatButton) formatButton->setEnabled(selected >= 0 && m_inspections.at(selected).video.has_value());
        }
        detail->updateGeometry();
        table->setEnabled((!m_busy || m_activeInspection >= 0) && !m_requesting);
        startButton->setEnabled(!m_busy && !m_requesting && checked > 0);
        clearButton->setEnabled(!m_busy && !m_requesting && !m_urls.isEmpty());
        removeButton->setEnabled(!m_busy && !m_requesting && table->selectionModel()->selectedRows().size() == 1);
        const bool hasExactSelection = selected >= 0 && selected < m_exact.size() && m_exact.at(selected).has_value();
        restoreButton->setEnabled(!m_busy && !m_requesting && hasExactSelection);
        if (m_compact) restoreButton->setVisible(hasExactSelection);
        if (onSelection && m_displayedRow != selected)
        {
            m_displayedRow = selected;
            onSelection(selected);
        }
    }
    QList<QString> m_checkResults;
    QList<Inspection> m_inspections;
    QStringList m_urls;
    QList<bool> m_checked;
    QList<std::optional<DownloadRequests::DownloadRequest>> m_exact;
    bool m_busy = false;
    bool m_requesting = false;
};
