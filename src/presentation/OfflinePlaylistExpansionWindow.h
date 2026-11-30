#pragma once

#include "../infrastructure/ytdlp/PublicPlaylistExpansion.h"
#include "../infrastructure/ytdlp/PublicCandidateTransfer.h"
#include "../application/OfflinePlaylistCandidateRun.h"
#include "../infrastructure/ytdlp/OfflineCandidateDownload.h"
#include "OpenOutputFolder.h"
#include <QLineEdit>
#include <QMessageBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QSignalBlocker>

// Debug only: shared presentation for synthetic and consented public metadata.
class OfflinePlaylistExpansionPanel final : public QWidget
{
    using Occurrence = OfflinePlaylistExpansion::Occurrence;
public:
    enum class Mode { Fixture, PublicMetadata, CandidateFixture, CandidateDownload, PublicCandidateDownload };

    explicit OfflinePlaylistExpansionPanel(const QString& program, QWidget* parent = nullptr, Mode mode = Mode::Fixture)
        : QWidget(parent), m_process(program), m_public(mode == Mode::PublicMetadata || mode == Mode::PublicCandidateDownload),
          m_candidateFixture(mode == Mode::CandidateFixture || mode == Mode::CandidateDownload || mode == Mode::PublicCandidateDownload),
          m_downloadFixture(mode == Mode::CandidateDownload ? program : QString{}),
          m_publicDownload(mode == Mode::PublicCandidateDownload),
          m_publicProgram(m_publicDownload ? program : QString{})
    {
        setObjectName("offlinePlaylistExpansionPanel");
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        auto* hint = new QLabel(m_publicDownload
            ? QStringLiteral("B 站公开合集：先匿名展开前 5 个位置，再手动勾选 1–2 项并确认快照；下载需另行授权，不进入常规队列。")
            : !m_downloadFixture.isEmpty()
            ? QStringLiteral("合成 B 站合集：已确认候选交给串行下载引擎，由离线测试工具生成样例文件，不联网。")
            : m_candidateFixture
            ? QStringLiteral("合成 B 站合集：只有已确认的快照能生成执行候选。候选可在预览中模拟串行执行，不入队、不联网、不下载。")
            : m_public
            ? QStringLiteral("接受一条公开播放列表：B站空间合集（仅保留 type=season）或 YouTube 播放列表（仅保留 list 参数）。确认后匿名读取前 5 个位置的元数据，不下载、不入队。")
            : QStringLiteral("受控进程依次返回 A、C、D、B 的离线样例。失败结果不进入勾选表；高亮不改变勾选。不联网、不下载。"), this);
        hint->setWordWrap(true);
        layout->addWidget(hint);
        if (m_public)
        {
            auto* label = new QLabel(QStringLiteral("公开播放列表链接"), this);
            m_publicInput = new QLineEdit(this);
            m_publicInput->setObjectName("publicPlaylistExpansionUrl");
            m_publicInput->setPlaceholderText(QStringLiteral("https://space.bilibili.com/用户ID/lists/合集ID?type=season"));
            if (m_publicDownload)
                connect(m_publicInput, &QLineEdit::textChanged, this, [this] { clearConfirmed(); applyResult({}); });
            label->setBuddy(m_publicInput);
            layout->addWidget(label);
            layout->addWidget(m_publicInput);
        }
        auto* expand = new QPushButton(m_public ? QStringLiteral("展开公开短列表…") : QStringLiteral("展开离线短列表"), this);
        expand->setObjectName("expandPlaylistFixture");
        layout->addWidget(expand);
        m_expansionStatus = new QLabel(QStringLiteral("尚未展开"), this);
        m_expansionStatus->setObjectName("playlistExpansionStatus");
        m_expansionStatus->setTextFormat(Qt::PlainText);
        m_expansionStatus->setWordWrap(true);
        layout->addWidget(m_expansionStatus);
        m_rows = makeTable(QStringLiteral("纳入快照"), "playlistFixtureRows");
        m_rows->setAccessibleName(QStringLiteral("展开的视频条目"));
        m_rows->setProperty("explicitTrialChecks", m_publicDownload);
        layout->addWidget(m_rows, 2);
        m_confirm = new QPushButton(QStringLiteral("确认勾选快照…"), this);
        m_confirm->setObjectName("confirmPlaylistSnapshot");
        m_confirm->setEnabled(false);
        layout->addWidget(m_confirm);
        m_status = new QLabel(QStringLiteral("尚未确认快照"), this);
        layout->addWidget(m_status);
        m_snapshot = makeTable({}, "playlistConfirmedRows");
        m_snapshot->setAccessibleName(QStringLiteral("上次确认的快照"));
        layout->addWidget(m_snapshot, 1);
        if (m_candidateFixture)
        {
            m_preview = new QPushButton(QStringLiteral("预览执行候选…"), this);
            m_preview->setObjectName("previewPlaylistCandidates");
            m_preview->setEnabled(false);
            layout->addWidget(m_preview);
            connect(m_preview, &QPushButton::clicked, this, [this] { previewCandidates(); });
        }
        connect(expand, &QPushButton::clicked, this, [this, expand] {
            auto jobs = OfflinePlaylistExpansion::fixtureJobs();
            if (m_candidateFixture && !m_publicDownload)
            {
                // Fixed fictitious inputs, dispatched only to the dedicated offline helper.
                jobs = {*PublicPlaylistExpansion::job(QStringLiteral("https://space.bilibili.com/123/lists/456?type=season")),
                    *PublicPlaylistExpansion::job(QStringLiteral("https://space.bilibili.com/123/lists/458?type=season"))};
            }
            if (m_public)
            {
                const auto job = PublicPlaylistExpansion::job(m_publicInput->text());
                if (!job || (m_publicDownload && PublicPlaylistExpansion::collectionId(job->request.url).isEmpty()))
                {
                    m_expansionStatus->setText(m_publicDownload ? QStringLiteral("链接不符合要求，未联网。请使用 B站空间合集（type=season）。") :
                        QStringLiteral("链接不符合要求，未联网。请使用 B站空间合集（type=season）或 YouTube 播放列表（只有 list 参数）。"));
                    return;
                }
                QMessageBox consent(QMessageBox::Question, QStringLiteral("确认匿名展开"),
                    QStringLiteral("允许匿名联网读取此列表前 5 个位置的元数据？不会下载或加入队列。\n%1").arg(job->request.url),
                    QMessageBox::NoButton, this);
                consent.setTextFormat(Qt::PlainText);
                auto* cancel = consent.addButton(QStringLiteral("取消"), QMessageBox::RejectRole);
                auto* allow = consent.addButton(QStringLiteral("匿名联网展开"), QMessageBox::AcceptRole);
                cancel->setObjectName("cancelPublicPlaylistExpansion");
                allow->setObjectName("allowPublicPlaylistExpansion");
                consent.setDefaultButton(cancel);
                consent.setEscapeButton(cancel);
                consent.exec();
                if (consent.clickedButton() != allow)
                {
                    m_expansionStatus->setText(QStringLiteral("已取消，未联网。"));
                    return;
                }
                if (m_publicDownload && !PublicCandidateTransfer::programReady(m_publicProgram))
                {
                    m_expansionStatus->setText(QStringLiteral("试用工具未通过校验，未联网。"));
                    return;
                }
                jobs = {*job};
                m_publicInput->setEnabled(false);
                if (m_publicDownload) clearConfirmed();
                applyResult({}); // The metadata-only mode retains its last confirmed snapshot.
            }
            expand->setEnabled(false);
            m_expansionStatus->setText(m_public ? QStringLiteral("正在匿名读取列表元数据…") : QStringLiteral("正在展开离线短列表…"));
            m_process.start(std::move(jobs), [this, expand](OfflinePlaylistExpansion::ExpansionResult result) {
                applyResult(result);
                if (m_public)
                {
                    m_publicInput->setEnabled(true);
                    expand->setEnabled(true);
                }
            });
        });
        connect(m_rows, &QTableWidget::itemChanged, this, [this] { updateConfirm(); });
        connect(m_confirm, &QPushButton::clicked, this, [this] { confirmSnapshot(); });
    }

private:
    static QString outputDetail(OfflinePlaylistExpansion::OutputIssue issue)
    {
        using Issue = OfflinePlaylistExpansion::OutputIssue;
        switch (issue)
        {
        case Issue::Size: return QStringLiteral("P01 输出超过大小上限");
        case Issue::Request: return QStringLiteral("P02 请求归属无效");
        case Issue::Json: return QStringLiteral("P03 未收到有效 JSON 对象");
        case Issue::RootKind: return QStringLiteral("P04 返回的不是播放列表");
        case Issue::RootExtractor: return QStringLiteral("P05 列表提取器不符");
        case Issue::ParentId: return QStringLiteral("P06 父列表 ID 缺失或不符");
        case Issue::ParentUrl: return QStringLiteral("P07 父列表链接缺失或不符");
        case Issue::Entries: return QStringLiteral("P08 条目为空、格式不符或超出数量上限");
        case Issue::EntryKind: return QStringLiteral("P09 条目类型或提取器不符");
        case Issue::Position: return QStringLiteral("P10 原位置缺失、无效或顺序不符");
        case Issue::VideoId: return QStringLiteral("P11 视频 ID 缺失或格式不符");
        case Issue::VideoUrl: return QStringLiteral("P12 条目链接与 BV 号不符");
        case Issue::None: return {};
        }
        return {};
    }

    void applyResult(const OfflinePlaylistExpansion::ExpansionResult& result)
    {
        using OfflinePlaylistExpansion::Failure;
        m_selection = OfflinePlaylistExpansion::Selection(result.parents);
        const auto& rows = m_selection.rows();
        render(m_rows, rows, true);
        updateConfirm();
        QStringList summary{QStringLiteral("展开结束：%1 项可勾选。").arg(rows.size())};
        for (const auto& rejected : result.rejected)
        {
            QString reason;
            switch (rejected.reason)
            {
            case Failure::Start: reason = m_public ? QStringLiteral("无法启动 yt-dlp") : QStringLiteral("无法启动样例进程"); break;
            case Failure::Exit: reason = QStringLiteral("进程退出失败"); break;
            case Failure::Output: reason = QStringLiteral("输出校验失败"); break;
            case Failure::Timeout: reason = m_public ? QStringLiteral("读取元数据超时") : QStringLiteral("样例进程超时"); break;
            case Failure::None: continue;
            }
            if (m_public)
            {
                const auto detail = outputDetail(rejected.issue);
                if (!detail.isEmpty()) reason += QStringLiteral("：") + detail;
                summary.append(QStringLiteral("公开列表：%1（未纳入）").arg(reason));
            }
            else summary.append(QStringLiteral("%1：%2（未纳入）").arg(rejected.label, reason));
        }
        m_expansionStatus->setText(summary.join(u'\n'));
    }

    QTableWidget* makeTable(const QString& checkboxTitle, const char* name)
    {
        auto* table = new QTableWidget(this);
        table->setObjectName(QLatin1StringView(name));
        QStringList headings{QStringLiteral("所属列表"), QStringLiteral("原位置"), QStringLiteral("标题"), QStringLiteral("视频 ID")};
        if (!checkboxTitle.isEmpty()) headings.prepend(checkboxTitle);
        table->setColumnCount(headings.size());
        table->setHorizontalHeaderLabels(headings);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->verticalHeader()->hide();
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        table->horizontalHeader()->setSectionResizeMode(headings.size() - 2, QHeaderView::Stretch);
        return table;
    }

    static void render(QTableWidget* table, const QList<Occurrence>& rows, bool editableChecks)
    {
        const QSignalBlocker blocker(table);
        table->setRowCount(rows.size());
        for (int row = 0; row < table->rowCount(); ++row)
        {
            const auto& value = rows.at(row);
            int col = 0;
            if (editableChecks)
            {
                auto* item = new QTableWidgetItem;
                item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
                item->setCheckState(table->property("explicitTrialChecks").toBool() ? Qt::Unchecked : Qt::Checked);
                table->setItem(row, col++, item);
            }
            const QStringList fields{value.parentLabel, QString::number(value.entry.sourcePosition), value.entry.title, value.entry.video.id};
            for (const auto& text : fields)
            {
                auto* item = new QTableWidgetItem(text);
                item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
                table->setItem(row, col++, item);
            }
        }
    }

    QList<Occurrence> selectedRows() const
    {
        QList<bool> checks;
        for (int row = 0; row < m_rows->rowCount(); ++row)
            checks.append(m_rows->item(row, 0)->checkState() == Qt::Checked);
        return m_selection.snapshot(checks);
    }

    void clearConfirmed()
    {
        m_confirmed.clear();
        m_snapshot->setRowCount(0);
        m_preview->setEnabled(false);
        m_status->setText(QStringLiteral("尚未确认快照"));
    }

    void updateConfirm()
    {
        const auto count = selectedRows().size();
        m_confirm->setEnabled(count > 0 && (!m_publicDownload || count <= 2));
    }

    void confirmSnapshot()
    {
        const auto pending = selectedRows();
        if (pending.isEmpty()) return;
        QDialog dialog(this);
        dialog.setWindowTitle(m_public ? QStringLiteral("确认公开列表勾选快照") : QStringLiteral("确认离线勾选快照"));
        auto* layout = new QVBoxLayout(&dialog);
        auto* details = new QLabel(&dialog);
        details->setTextFormat(Qt::PlainText);
        details->setWordWrap(true);
        QStringList lines{QStringLiteral("仅记录以下 %1 项，不启动下载：").arg(pending.size())};
        for (const auto& row : pending)
            lines.append(QStringLiteral("%1 · 原位置 %2 · %3（%4）").arg(row.parentLabel).arg(row.entry.sourcePosition).arg(row.entry.title, row.entry.video.id));
        details->setText(lines.join(u'\n'));
        layout->addWidget(details);
        auto* buttons = new QDialogButtonBox(&dialog);
        auto* cancel = buttons->addButton(QStringLiteral("取消"), QDialogButtonBox::RejectRole);
        auto* confirm = buttons->addButton(QStringLiteral("确认快照"), QDialogButtonBox::AcceptRole);
        cancel->setObjectName("cancelPlaylistSnapshotPreview");
        confirm->setObjectName("acceptPlaylistSnapshotPreview");
        cancel->setDefault(true);
        confirm->setAutoDefault(false);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        layout->addWidget(buttons);
        if (dialog.exec() == QDialog::Accepted)
        {
            m_confirmed = pending;
            render(m_snapshot, m_confirmed, false);
            if (m_preview) m_preview->setEnabled(true);
            m_status->setText(QStringLiteral("上次确认的快照：%1 项（不下载）").arg(pending.size()));
        }
    }

    void previewCandidates()
    {
        const auto candidates = PlaylistCandidatePreview::fromConfirmed(m_confirmed);
        if (!candidates)
        {
            QMessageBox::warning(this, QStringLiteral("无法预览执行候选"), QStringLiteral("已确认快照未通过候选校验；未加入队列。"));
            return;
        }
#if defined(Q_OS_WIN) && (!defined(NDEBUG) || defined(R08_RELEASE_CANDIDATE))
        if (m_publicDownload || !m_downloadFixture.isEmpty()) { previewDownload(*candidates); return; }
#endif
        QDialog dialog(this);
        dialog.setWindowTitle(QStringLiteral("离线执行候选预览"));
        dialog.resize(820, 320);
        auto* layout = new QVBoxLayout(&dialog);
        layout->addWidget(new QLabel(QStringLiteral("%1 项，来自上次确认的快照；不入队、不下载。").arg(candidates->size()), &dialog));
        OfflinePlaylistCandidateRun::Run run(*candidates);
        QTimer step(&dialog);
        step.setInterval(2000);
        auto* table = new QTableWidget(run.candidates().size(), 5, &dialog);
        table->setObjectName("playlistExecutionCandidates");
        table->setHorizontalHeaderLabels({QStringLiteral("所属合集"), QStringLiteral("原位置"), QStringLiteral("BV 号"), QStringLiteral("单视频地址（仅预览）"), QStringLiteral("模拟状态")});
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->verticalHeader()->hide();
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
        int index = 0;
        for (const auto& candidate : run.candidates())
        {
            const auto& row = candidate.source;
            const QStringList values{row.parentLabel, QString::number(row.entry.sourcePosition), row.entry.video.id, candidate.videoUrl};
            for (int column = 0; column < values.size(); ++column)
                table->setItem(index, column, new QTableWidgetItem(values.at(column)));
            ++index;
        }
        layout->addWidget(table);
        auto* start = new QPushButton(QStringLiteral("开始离线模拟"), &dialog);
        start->setObjectName("startOfflineCandidateRun");
        auto* stop = new QPushButton(QStringLiteral("停止模拟"), &dialog);
        stop->setObjectName("stopOfflineCandidateRun");
        auto* close = new QPushButton(QStringLiteral("关闭预览"), &dialog);
        close->setDefault(true);
        start->setAutoDefault(false);
        stop->setAutoDefault(false);
        layout->addWidget(start);
        layout->addWidget(stop);
        layout->addWidget(close);
        const auto refresh = [&] {
            using State = OfflinePlaylistCandidateRun::State;
            for (qsizetype i = 0; i < run.states().size(); ++i)
            {
                QString text;
                switch (run.states().at(i))
                {
                case State::Waiting: text = QStringLiteral("等待派发"); break;
                case State::Running: text = QStringLiteral("模拟执行中"); break;
                case State::Completed: text = QStringLiteral("模拟完成"); break;
                case State::Stopped: text = QStringLiteral("已停止"); break;
                case State::NotDispatched: text = QStringLiteral("未派发"); break;
                }
                if (!table->item(i, 4)) table->setItem(i, 4, new QTableWidgetItem);
                table->item(i, 4)->setText(text);
            }
            stop->setEnabled(run.running());
        };
        refresh();
        connect(start, &QPushButton::clicked, &dialog, [&] {
            if (!run.start()) return;
            start->setEnabled(false);
            refresh();
            step.start();
        });
        connect(&step, &QTimer::timeout, &dialog, [&] {
            run.completeCurrent();
            refresh();
            if (!run.running()) step.stop();
        });
        const auto stopRun = [&] { step.stop(); run.stop(); };
        connect(stop, &QPushButton::clicked, &dialog, [&] { stopRun(); refresh(); });
        connect(&dialog, &QDialog::finished, &dialog, stopRun);
        connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);
        dialog.exec();
    }

#if defined(Q_OS_WIN) && (!defined(NDEBUG) || defined(R08_RELEASE_CANDIDATE))
    void previewDownload(const QList<PlaylistCandidatePreview::Candidate>& candidates)
    {
        QDialog dialog(this);
        dialog.setWindowTitle(m_publicDownload ? QStringLiteral("公开合集勾选项下载试用") : QStringLiteral("离线候选下载试用"));
        dialog.resize(790, 355);
        auto* layout = new QVBoxLayout(&dialog);
        auto* folder = new QLabel(m_publicDownload ? QStringLiteral("只下载表中已确认项，最多两项；匿名直连，最高 480P MP4，优先纯视频，可能无声。点击下载才会联网并创建专用目录。") :
            QStringLiteral("点击开始后创建专用目录。样例文件不是可播放媒体。"), &dialog);
        folder->setObjectName("candidateDownloadFolder");
        folder->setTextFormat(Qt::PlainText);
        folder->setTextInteractionFlags(Qt::TextSelectableByMouse);
        folder->setWordWrap(true);
        layout->addWidget(folder);
        auto* rows = new QTableWidget(candidates.size(), 4, &dialog);
        rows->setObjectName("candidateDownloadRows");
        rows->setHorizontalHeaderLabels({QStringLiteral("所属合集"), QStringLiteral("原位置"), QStringLiteral("BV 号"), QStringLiteral("执行结果")});
        rows->setEditTriggers(QAbstractItemView::NoEditTriggers);
        rows->verticalHeader()->hide();
        rows->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        for (int i = 0; i < candidates.size(); ++i)
        {
            const auto& row = candidates.at(i).source;
            const QStringList fields{row.parentLabel, QString::number(row.entry.sourcePosition), row.entry.video.id, QStringLiteral("等待派发")};
            for (int col = 0; col < fields.size(); ++col) rows->setItem(i, col, new QTableWidgetItem(fields.at(col)));
        }
        layout->addWidget(rows);
        auto* start = new QPushButton(m_publicDownload ? QStringLiteral("授权匿名下载所列项") : QStringLiteral("开始离线样例下载"), &dialog);
        start->setObjectName("startCandidateDownload");
        auto* stop = new QPushButton(QStringLiteral("停止本批"), &dialog);
        stop->setObjectName("stopCandidateDownload");
        auto* close = new QPushButton(QStringLiteral("关闭预览"), &dialog);
        close->setDefault(true);
        start->setAutoDefault(false);
        stop->setAutoDefault(false);
        auto* openFolder = new QPushButton(QStringLiteral("打开本批文件夹"), &dialog);
        openFolder->setObjectName("openCandidateOutputFolder");
        openFolder->setEnabled(false);
        openFolder->setAutoDefault(false);
        for (auto* button : {start, stop, openFolder, close}) layout->addWidget(button);
        OfflineCandidateDownload execution(m_publicDownload ? m_publicProgram : m_downloadFixture, candidates,
            qApp->property("r08CandidateOutputParent").toString(), m_publicDownload);
        execution.changed = [&] {
            using Status = OfflineCandidateDownload::Status;
            for (int i = 0; i < rows->rowCount(); ++i)
            {
                QString text;
                switch (execution.statuses().at(i))
                {
                case Status::Waiting: text = QStringLiteral("等待派发"); break;
                case Status::Running: text = execution.stopping() ? QStringLiteral("正在停止…") : QStringLiteral("正在执行"); break;
                case Status::Saved: text = QStringLiteral("已保存"); break;
                case Status::Skipped: text = QStringLiteral("同名已保留"); break;
                case Status::Failed: text = QStringLiteral("执行失败"); break;
                case Status::Stopped: text = QStringLiteral("已停止"); break;
                case Status::NotDispatched: text = QStringLiteral("未派发"); break;
                }
                rows->item(i, 3)->setText(text);
            }
            stop->setEnabled(execution.active() && !execution.stopping());
            if (!execution.root().isEmpty()) folder->setText(execution.root());
            openFolder->setEnabled(OpenOutputFolder::available(execution.root()));
        };
        stop->setEnabled(false);
        connect(start, &QPushButton::clicked, &dialog, [&] {
            start->setEnabled(false);
            if (!execution.start()) folder->setText(QStringLiteral("未启动：试用工具、候选或专用目录未通过校验。"));
        });
        connect(openFolder, &QPushButton::clicked, &dialog, [&] {
            OpenOutputFolder::open(&dialog, execution.root());
        });
        connect(stop, &QPushButton::clicked, &dialog, [&] { execution.stop(); execution.changed(); });
        connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);
        connect(&dialog, &QDialog::finished, &dialog, [&] { execution.stop(); });
        dialog.exec();
    }
#endif

    OfflinePlaylistExpansion::ExpansionProcess m_process;
    const bool m_public;
    const bool m_candidateFixture;
    const QString m_downloadFixture;
    const bool m_publicDownload;
    const QString m_publicProgram;
    QList<Occurrence> m_confirmed;
    QPushButton* m_preview = nullptr;
    QLineEdit* m_publicInput = nullptr;
    OfflinePlaylistExpansion::Selection m_selection;
    QLabel* m_expansionStatus;
    QTableWidget* m_rows;
    QTableWidget* m_snapshot;
    QPushButton* m_confirm;
    QLabel* m_status;
};

// Preserve the previously accepted independent launch for offline regression.
class OfflinePlaylistExpansionWindow final : public QDialog
{
public:
    explicit OfflinePlaylistExpansionWindow(const QString& fixtureProgram, QWidget* parent = nullptr)
        : QDialog(parent)
    {
        setWindowTitle(QStringLiteral("Media Downloader — R08 受控进程列表展开"));
        resize(790, 620);
        auto* layout = new QVBoxLayout(this);
        layout->addWidget(new OfflinePlaylistExpansionPanel(fixtureProgram, this));
    }
};
