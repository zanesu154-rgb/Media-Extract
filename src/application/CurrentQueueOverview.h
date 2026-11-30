#pragma once
#include "BatchDownloadQueue.h"
#include <QAbstractTableModel>
#include "../../core/LogSanitizer.h"

// Read-only projection. It never exposes URLs or changes scheduling/selection.
class CurrentQueueOverview final : public QAbstractTableModel
{
public:
    enum Column { Project, Mode, Strategy, Status, ColumnCount };
    explicit CurrentQueueOverview(QObject* parent = nullptr) : QAbstractTableModel(parent) {}
    void refresh(const BatchDownloadQueue& queue, QString currentState)
    {
        const int count = queue.running() ? queue.total() : 0;
        const bool reset = count != m_rows || queue.batchMode() != m_batch;
        if (reset) beginResetModel();
        if (!queue.running() || m_queue != &queue || queue.index() != m_titleIndex || !queue.currentRequest())
        {
            m_title.clear();
            m_titleIndex = -1;
        }
        m_queue = &queue;
        m_rows = count;
        m_batch = queue.batchMode();
        m_currentState = std::move(currentState);
        if (reset) endResetModel();
        else if (m_rows) emit dataChanged(index(0, Project), index(m_rows - 1, Status));
    }
    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : m_rows; }
    int columnCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : ColumnCount; }
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (role != Qt::DisplayRole || orientation != Qt::Horizontal) return {};
        switch (section)
        {
        case Project: return QStringLiteral("项目");
        case Mode: return QStringLiteral("类型");
        case Strategy: return QStringLiteral("格式策略");
        case Status: return QStringLiteral("状态");
        default: return {};
        }
    }
    QVariant data(const QModelIndex& idx, int role = Qt::DisplayRole) const override
    {
        if (!m_queue || !idx.isValid() || idx.row() < 0 || idx.row() >= m_rows ||
            idx.column() < 0 || idx.column() >= ColumnCount) return {};
        const int row = idx.row();
        if (idx.column() == Project)
        {
            if (role == Qt::UserRole) return row + 1;
            if (role != Qt::DisplayRole) return {};
            const auto number = QStringLiteral("输入 %1").arg(row + 1);
            return row == m_titleIndex && !m_title.isEmpty() ? number + QStringLiteral(" · ") + m_title : number;
        }
        if (role != Qt::DisplayRole) return {};
        if (idx.column() == Mode || idx.column() == Strategy)
        {
            const auto request = row == m_queue->index() ? m_queue->currentRequest() : std::nullopt;
            if (!request) return QStringLiteral("—");
            if (idx.column() == Mode) return modeLabel(request->options().mode);
            return std::holds_alternative<DownloadRequests::ExactSelection>(request->selection())
                ? QStringLiteral("精确格式") : QStringLiteral("自动规则");
        }
        const auto item = m_queue->item(row);
        if (!item) return {};
        if (item->outcome == BatchDownloadQueue::Outcome::Succeeded) return QStringLiteral("成功");
        if (item->outcome == BatchDownloadQueue::Outcome::Failed) return QStringLiteral("失败");
        return row == m_queue->index() ? m_currentState : QStringLiteral("待执行");
    }
    // Display-only title from the guarded production progress callback.
    void updateCurrentTitle(const BatchDownloadQueue& queue, QString title)
    {
        if (m_queue != &queue || !queue.running() || !queue.currentRequest() ||
            queue.index() < 0 || queue.index() >= m_rows) return;
        for (auto& ch : title)
            if (ch.category() == QChar::Other_Control || ch.category() == QChar::Other_Format)
                ch = QChar(' ');
        m_title = LogSanitizer::sanitize(title.simplified()).left(2048);
        m_titleIndex = queue.index();
        emit dataChanged(index(m_titleIndex, Project), index(m_titleIndex, Project));
    }
    QString detail(int row) const
    {
        if (!m_queue || row < 0 || row >= m_rows || !m_queue->running())
            return QStringLiteral("请选择一个当前输入项目查看只读详情。");
        const QString heading = QStringLiteral("输入链接 %1/%2\n状态：%3\n")
            .arg(row + 1).arg(m_rows).arg(data(index(row, Status)).toString());
        if (row != m_queue->index())
            return heading + QStringLiteral("本项未启动或已结算；本步不保留其下载参数。\n选择只用于查看，不改变执行顺序。");
        const auto request = m_queue->currentRequest();
        if (!request)
            return heading + QStringLiteral("当前项尚未登记下载参数。\n待执行不表示已通过可下载性检查。");
        const auto mode = modeLabel(request->options().mode);
        const QString selection = std::holds_alternative<DownloadRequests::ExactSelection>(request->selection())
            ? QStringLiteral("精确格式（本项目解析选择）") : QStringLiteral("自动规则（逐链接选流）");
        const auto title = row == m_titleIndex && !m_title.isEmpty()
            ? m_title : QStringLiteral("正在获取视频信息…");
        const auto options = request->options();
        // Render fixed labels only: even a container string may contain private input.
        const QString container = options.container == "mp4" ? QStringLiteral("MP4")
            : options.container == "mkv" ? QStringLiteral("MKV")
            : options.container == "webm" ? QStringLiteral("WebM") : QStringLiteral("未知（原值隐藏）");
        const auto enabled = [](bool value) { return value ? QStringLiteral("开启") : QStringLiteral("关闭"); };
        const QString scope = !options.allowPlaylist ? QStringLiteral("单视频（不展开播放列表）")
            : options.playlistLimit > 0 ? QStringLiteral("允许播放列表，最多 %1 项").arg(options.playlistLimit)
            : options.playlistLimit == 0 ? QStringLiteral("允许播放列表，数量不限")
            : QStringLiteral("允许播放列表，数量设置未知");
        return heading + QStringLiteral("视频标题：%1\n").arg(title)
            + QStringLiteral("已登记参数快照\n下载模式：%1\n格式选择：%2\n").arg(mode, selection)
            + QStringLiteral("容器设置：%1（非最终文件检测）\n字幕：普通%2 / 自动%3 / 排除直播聊天%4\n")
                .arg(container, enabled(options.writeSubtitles), enabled(options.writeAutoSubtitles), enabled(options.excludeLiveChat))
            + QStringLiteral("后处理：嵌入封面%1 / 写入元数据%2\n范围：%3\n")
                .arg(enabled(options.embedThumbnail), enabled(options.embedMetadata), scope)
            + QStringLiteral("以上为本项启动时登记值，不代表处理成功或实际视频数量。\n"
                "不展示链接、路径、凭证或规则原文；选择不会修改下载。");
    }
    QString summary() const
    {
        if (!m_queue || !m_rows) return QStringLiteral("当前无执行中的输入项目；完成或取消后清空，不是历史记录。");
        return QStringLiteral("%1 · 共 %2 个输入链接 · 成功 %3，失败 %4")
            .arg(m_batch ? QStringLiteral("批量") : QStringLiteral("单视频"))
            .arg(m_rows).arg(m_queue->succeeded()).arg(m_queue->failed());
    }
private:
    static QString modeLabel(DownloadRequests::Mode mode)
    {
        switch (mode)
        {
        case DownloadRequests::Mode::VideoAndAudio: return QStringLiteral("视频和音频");
        case DownloadRequests::Mode::VideoOnly: return QStringLiteral("仅视频");
        case DownloadRequests::Mode::AudioOnly: return QStringLiteral("仅音频");
        default: return QStringLiteral("未知");
        }
    }
    const BatchDownloadQueue* m_queue = nullptr; // caller outlives this projection
    int m_rows = 0;
    bool m_batch = false;
    QString m_currentState;
    QString m_title;
    int m_titleIndex = -1;
};
