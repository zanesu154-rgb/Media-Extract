#pragma once
#include "../application/CurrentQueueOverview.h"
#include "WorkbenchTaskVisuals.h"
#include <QHeaderView>
#include <QLabel>
#include <QFrame>
#include <QResizeEvent>
#include <QComboBox>
#include <QSortFilterProxyModel>
#include <QTableView>
#include <QVBoxLayout>

// Shared production/test layout. The parent scroll area respects its minimum size.
class CurrentQueuePanel final : public QWidget
{
    static QString inputTitle(const QModelIndex& project)
    {
        return QStringLiteral("输入 %1").arg(project.data(Qt::UserRole).toInt());
    }

    static QString projectTitle(const QModelIndex& project)
    {
        // The model's optional media title has already passed the shared sanitizer.
        const auto input = inputTitle(project);
        const auto prefix = input + QStringLiteral(" · ");
        const auto display = project.data().toString();
        return display.startsWith(prefix) ? display.mid(prefix.size()) : input;
    }

    static QString projectMeta(const QModelIndex& project)
    {
        QStringList parts{inputTitle(project)};
        const auto mode = project.siblingAtColumn(CurrentQueueOverview::Mode).data().toString();
        const auto strategy = project.siblingAtColumn(CurrentQueueOverview::Strategy).data().toString();
        for (const auto& value : {mode, strategy})
            if (!value.isEmpty() && value != QStringLiteral("—")) parts.append(value);
        if (parts.size() == 1 && projectTitle(project) == parts.first())
            return QStringLiteral("当前批次输入链接");
        return parts.join(QStringLiteral(" · "));
    }

    class WorkbenchFilter final : public QSortFilterProxyModel
    {
    public:
        using QSortFilterProxyModel::QSortFilterProxyModel;

        void setSearch(const QString& text)
        {
            m_search = text.simplified();
            invalidateRowsFilter();
        }

    protected:
        bool filterAcceptsRow(int row, const QModelIndex& parent) const override
        {
            if (!QSortFilterProxyModel::filterAcceptsRow(row, parent)) return false;
            if (m_search.isEmpty()) return true;
            const auto project = sourceModel()->index(row, CurrentQueueOverview::Project, parent);
            return (projectTitle(project) + QStringLiteral(" · ") + projectMeta(project)).contains(m_search, Qt::CaseInsensitive);
        }

    private:
        QString m_search;
    };

public:
    explicit CurrentQueuePanel(CurrentQueueOverview* model, QWidget* parent = nullptr,
        const QString& detailHeading = {}, bool workbench = false)
        : QWidget(parent), m_workbench(workbench)
    {
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(12);
        layout->setSizeConstraint(QLayout::SetMinimumSize);
        table = new QTableView(this);
        if (m_workbench)
            table->setHorizontalHeader(new WorkbenchTaskVisuals::Header(table,
                {{CurrentQueueOverview::Project, QStringLiteral("任务 / 来源")},
                 {CurrentQueueOverview::Status, QStringLiteral("进度与状态")}}));
        const bool hasDetail = m_workbench || !detailHeading.isEmpty();
        if (hasDetail)
        {
            if (m_workbench)
            {
                m_workbenchFilter = new WorkbenchFilter(this);
                m_proxy = m_workbenchFilter;
            }
            else m_proxy = new QSortFilterProxyModel(this);
            m_proxy->setSourceModel(model);
            m_proxy->setFilterKeyColumn(CurrentQueueOverview::Status);
        }
        table->setModel(m_proxy ? static_cast<QAbstractItemModel*>(m_proxy) : model);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->setSortingEnabled(false);
        table->verticalHeader()->hide();
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->setMinimumHeight(240);
        auto* detailLayout = layout;
        if (!hasDetail)
        {
            table->hideColumn(CurrentQueueOverview::Mode);
            table->hideColumn(CurrentQueueOverview::Strategy);
            layout->addWidget(table, 1);
        }
        else
        {
            table->setObjectName("taskExecutionTable");
            m_columns = new QBoxLayout(QBoxLayout::TopToBottom);
            m_columns->setSpacing(m_workbench ? WorkbenchTaskVisuals::CardGap : 14);
            layout->addLayout(m_columns, 1);
            const auto addCard = [this](const char* name, const QString& title, bool list) {
                auto* card = new QFrame(this);
                card->setObjectName(QString::fromLatin1(name));
                auto* content = new QVBoxLayout(card);
                if (m_workbench)
                {
                    WorkbenchTaskVisuals::styleCard(card);
                    card->setMinimumWidth(list ? 360 : 250);
                    content->setSpacing(list ? 0 : 10);
                    if (list) content->setContentsMargins(1, 1, 1, 1);
                    else content->setContentsMargins(22, 18, 22, 18);
                }
                else content->setContentsMargins(16, 14, 16, 14);
                if (!list || !m_workbench)
                {
                    auto* heading = new QLabel(title, card);
                    heading->setObjectName("sectionTitle");
                    heading->setWordWrap(true);
                    content->addWidget(heading);
                }
                m_columns->addWidget(card);
                return content;
            };
            auto* taskCardLayout = addCard("taskQueueCard", QStringLiteral("任务队列"), true);
            m_statusFilter = new QComboBox(this);
            m_statusFilter->setObjectName("taskStatusFilter");
            m_statusFilter->setAccessibleName(QStringLiteral("任务状态筛选"));
            m_statusFilter->addItem(QStringLiteral("全部状态"), QString{});
            for (const auto* status : {"下载中", "待执行", "成功", "失败"})
                m_statusFilter->addItem(QString::fromUtf8(status), QString::fromUtf8(status));
            auto* toolbar = new QHBoxLayout;
            toolbar->addWidget(m_statusFilter);
            toolbar->addStretch();
            m_visibleCount = new QLabel(this);
            m_visibleCount->setObjectName("taskQueueVisibleCount");
            toolbar->addWidget(m_visibleCount);
            if (m_workbench)
                layout->insertLayout(0, toolbar);
            else
                taskCardLayout->addLayout(toolbar);
            QLabel* emptyHint = nullptr;
            if (m_workbench)
            {
                emptyHint = WorkbenchTaskVisuals::addEmptyHint(table, "taskQueueEmptyHint");
                table->setShowGrid(false);
                table->hideColumn(CurrentQueueOverview::Mode);
                table->hideColumn(CurrentQueueOverview::Strategy);
                WorkbenchTaskVisuals::styleTable(table, table->horizontalHeader(), table->verticalHeader());
                table->setItemDelegate(new WorkbenchTaskVisuals::RowDelegate(table, CurrentQueueOverview::Project,
                    [this](const QModelIndex& index) {
                        if (index.column() == CurrentQueueOverview::Project)
                            return WorkbenchTaskVisuals::Cell{projectTitle(index), projectMeta(index), {}};
                        const auto status = index.data().toString();
                        auto color = QColor("#53657d");
                        if (status == QStringLiteral("成功")) color = QColor("#148b69");
                        else if (status == QStringLiteral("失败")) color = QColor("#b75454");
                        else if (status != QStringLiteral("待执行")) color = QColor("#185abc");
                        const auto sourceRow = m_proxy->mapToSource(index).row();
                         if (sourceRow == m_progressRow && status == QStringLiteral("下载中") && m_percent >= 0)
                             return WorkbenchTaskVisuals::Cell{QStringLiteral("%1 %2% · %3").arg(status).arg(m_percent).arg(m_speed), {}, color, m_percent};
                         return WorkbenchTaskVisuals::Cell{status, {}, color};
                    }));
            }
            else
            {
                emptyHint = new QLabel(this);
                emptyHint->setObjectName("taskQueueEmptyHint");
                emptyHint->setWordWrap(true);
                taskCardLayout->addWidget(emptyHint);
            }
            m_updateFeedback = [this, model, emptyHint] {
                const int total = model->rowCount();
                const int visible = m_proxy->rowCount();
                m_visibleCount->setText(QStringLiteral("显示 %1 / 共 %2 项").arg(visible).arg(total));
                emptyHint->setText(total == 0 ? QStringLiteral("当前队列为空。可切换到「待执行」准备下载。")
                    : visible != 0 ? QString{}
                    : !m_search.isEmpty() ? QStringLiteral("没有符合当前搜索及状态筛选的项目。可清空搜索或切换到「全部状态」。")
                    : QStringLiteral("没有符合当前状态筛选的项目。可切换到「全部状态」。"));
                emptyHint->setVisible(visible == 0);
            };
            connect(m_proxy, &QAbstractItemModel::rowsInserted, this, m_updateFeedback);
            connect(m_proxy, &QAbstractItemModel::rowsRemoved, this, m_updateFeedback);
            connect(m_proxy, &QAbstractItemModel::modelReset, this, m_updateFeedback);
            m_updateFeedback();
            connect(m_statusFilter, &QComboBox::currentIndexChanged, this, [this] {
                m_proxy->setFilterFixedString(m_statusFilter->currentData().toString());
            });
            taskCardLayout->addWidget(table, 1);
            detailLayout = addCard("taskDetailCard", detailHeading.isEmpty() ? QStringLiteral("任务详情") : detailHeading, false);
            if (m_workbench) m_detailLead = WorkbenchTaskVisuals::addDetailLead(detailLayout, 1);
        }
        detail = new QLabel(model->detail(-1), this);
        detail->setTextFormat(Qt::PlainText);
        detail->setWordWrap(true);
        detail->setTextInteractionFlags(Qt::TextSelectableByMouse);
        detail->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        if (m_workbench) detail->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        detail->setObjectName(hasDetail ? "taskExecutionDetail" : "mutedText");
        detailLayout->addWidget(detail);
        if (m_columns) detailLayout->addStretch();
        const auto refresh = [this, model]() {
            const auto rows = table->selectionModel()->selectedRows();
            const auto source = rows.isEmpty() ? -1 : (m_proxy ? m_proxy->mapToSource(rows.first()) : rows.first()).row();
            if (m_workbench)
            {
                if (source < 0) m_detailLead.set(QStringLiteral("未选择项目"), {});
                else
                {
                    const auto project = model->index(source, CurrentQueueOverview::Project);
                    const auto status = model->index(source, CurrentQueueOverview::Status).data().toString();
                    m_detailLead.set(projectTitle(project), projectMeta(project) + QStringLiteral(" · ") + status);
                }
            }
            const auto description = model->detail(source);
            detail->setText(description);
            if (m_workbench)
                detail->setMinimumHeight((description.count(u'\n') + 1) * detail->fontMetrics().lineSpacing());
            detail->updateGeometry();
        };
        connect(table->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            [refresh]() { refresh(); });
        connect(model, &QAbstractItemModel::dataChanged, this, [refresh]() { refresh(); });
        connect(model, &QAbstractItemModel::modelReset, this, [refresh]() { refresh(); });
        if (m_workbench) refresh();
    }

    // The workbench toolbar may reparent these widgets using layout->addWidget().
    QComboBox* statusFilter() const { return m_statusFilter; }
    QLabel* visibleCount() const { return m_visibleCount; }

    void setWorkbenchSearch(const QString& text)
    {
        if (!m_workbenchFilter) return;
        m_search = text.simplified();
        m_workbenchFilter->setSearch(m_search);
        m_updateFeedback();
    }

    void setWorkbenchProgress(int row, int percent, const QString& speed)
    {
        if (m_progressRow == row && m_percent == percent && m_speed == speed) return;
        m_progressRow = row;
        m_percent = percent;
        m_speed = speed;
        table->viewport()->update();
    }

    QTableView* table = nullptr;
    QLabel* detail = nullptr;

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QWidget::resizeEvent(event);
        if (!m_columns) return;
        const bool wide = event->size().width() >= 820;
        const auto direction = wide ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
        if (m_columns->direction() == direction) return;
        m_columns->setDirection(direction);
        m_columns->setStretch(0, wide ? (m_workbench ? WorkbenchTaskVisuals::ListStretch : 3) : 1);
        m_columns->setStretch(1, wide ? (m_workbench ? WorkbenchTaskVisuals::DetailStretch : 2) : 0);
    }

private:
    const bool m_workbench;
    QBoxLayout* m_columns = nullptr;
    QSortFilterProxyModel* m_proxy = nullptr;
    WorkbenchFilter* m_workbenchFilter = nullptr;
    QComboBox* m_statusFilter = nullptr;
    QLabel* m_visibleCount = nullptr;
    WorkbenchTaskVisuals::DetailLead m_detailLead;
    QString m_search;
    int m_progressRow = -1;
    int m_percent = -1;
    QString m_speed;
    std::function<void()> m_updateFeedback;
};
