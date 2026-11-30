#pragma once

#if defined(Q_OS_WIN) && (!defined(NDEBUG) || defined(R08_RELEASE_CANDIDATE))
#include "OfflinePlaylistPublish.h"
#include "PublicCandidateTransfer.h"
#include "../../../core/YtDlpDownloadEngine.h"
#include "../../application/BatchDownloadQueue.h"
#include "../../application/PlaylistCandidatePreview.h"
#include <QTemporaryDir>
#include <QTimer>
#include <functional>

// Debug-only serial queue and no-replace publisher. The synthetic lane keeps
// its existing engine; the public lane uses a narrow single-video process contract.
class OfflineCandidateDownload final : public QObject
{
public:
    enum class Status { Waiting, Running, Saved, Skipped, Failed, Stopped, NotDispatched };
    using Candidate = PlaylistCandidatePreview::Candidate;

    OfflineCandidateDownload(QString program, QList<Candidate> candidates, QString outputParent, bool publicTransfer)
        : m_candidates(std::move(candidates)), m_status(m_candidates.size(), Status::Waiting),
          m_outputParent(std::move(outputParent)),
          m_publicProgram(publicTransfer ? program : QString{}), m_publicTransfer(publicTransfer)
#ifndef NDEBUG
          , m_engine(YtDlpDownloadEngine::OfflineFixtureExecutable{publicTransfer ? QString{} : std::move(program)})
#endif
    {
#ifndef NDEBUG
        connect(&m_engine, &YtDlpDownloadEngine::downloadFinished, this, [this](const QString& file) { settle(file); });
        connect(&m_engine, &YtDlpDownloadEngine::downloadFailed, this, [this] { settle({}); });
        connect(&m_engine, &YtDlpDownloadEngine::downloadCancelled, this, [this] { settle({}); });
#endif
        m_process.setProcessEnvironment(YtDlpAdapter::childEnvironment());
        m_process.setStandardErrorFile(QProcess::nullDevice());
        m_deadline.setSingleShot(true);
        connect(&m_process, &QProcess::readyReadStandardOutput, this, [this] { drain(); });
        connect(&m_process, &QProcess::started, this, [this] { if (m_stopping || m_transferFailed) m_process.kill(); });
        connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
            m_deadline.stop();
            if (!active() || m_queue.exhausted()) return;
            drain();
            settle(!m_transferFailed && code == 0 && status == QProcess::NormalExit
                ? PublicCandidateTransfer::verifiedFile(m_output, m_candidates.at(m_queue.index()).source.entry.video.id) : QString{});
        });
        connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) { m_deadline.stop(); settle({}); }
        });
        connect(&m_deadline, &QTimer::timeout, this, [this] { m_transferFailed = true; m_process.kill(); });
    }

    ~OfflineCandidateDownload() override
    {
#ifndef NDEBUG
        m_engine.disconnect(this);
#endif
        m_process.disconnect(this);
        if (m_process.state() != QProcess::NotRunning) { m_process.kill(); m_process.waitForFinished(1500); }
    }

    bool start()
    {
        if (m_started || m_candidates.isEmpty()) return false;
        QStringList urls;
        if (isPublic())
        {
            if (!publicProgramReady() || !PublicCandidateTransfer::validBatch(m_candidates)) return false;
            for (const auto& candidate : m_candidates) urls.append(candidate.videoUrl);
        }
#ifdef NDEBUG
        else return false;
#else
        else if (!m_engine.isAvailable()) return false;
        else for (const auto& candidate : m_candidates)
        {
            const auto& source = candidate.source;
            const auto id = PublicFixtureId(source.parentUrl);
            if (id.isEmpty() || (source.entry.sourcePosition != 1 && source.entry.sourcePosition != 3) ||
                source.entry.video != YtDlpAdapter::PlaylistVideoKey{"BiliBili", "BV1234567890"}) return false;
            urls.append(QStringLiteral("https://example.invalid/r08-candidate-%1-%2").arg(id).arg(source.entry.sourcePosition));
        }
#endif
        // The launcher owns the output parent. Never fall back to system temp.
        if (!QDir::isAbsolutePath(m_outputParent) || !YtDlpAdapter::scanPlaylistOutput(m_outputParent, m_outputParent)) return false;
        // Preserve all evidence, even after failure or cancellation.
        QTemporaryDir workspace(QDir(m_outputParent).filePath(isPublic() ? "MediaDownloader-R08-public-candidates-XXXXXX" :
            "MediaDownloader-R08-candidates-XXXXXX"));
        if (!workspace.isValid()) return false;
        workspace.setAutoRemove(false);
        m_root = QFileInfo(workspace.path()).canonicalFilePath();
        if (m_root.isEmpty() || QFileInfo(m_root).canonicalPath() != m_outputParent || !QDir(m_root).mkdir("final")) return false;
        using Publish = YtDlpAdapter::OfflinePlaylistPublish;
        m_destination = std::make_shared<Publish::ExistingDestination>(m_root, Publish::ExistingDestination::Child::Final);
        if (!m_destination->valid() || !m_queue.begin(urls)) return false;
        m_started = true;
        dispatch();
        return true;
    }

    void stop()
    {
        if (!m_queue.running() || m_stopping) return;
        m_stopping = true;
        if (isPublic() && m_process.state() != QProcess::NotRunning) m_process.kill();
#ifndef NDEBUG
        else if (m_engine.isRunning()) m_engine.cancelDownload();
#endif
        else finalizeRemaining();
    }

    bool active() const { return m_queue.running(); }
    bool stopping() const { return m_stopping && active(); }
    const QString& root() const { return m_root; }
    const QList<Status>& statuses() const { return m_status; }
    std::function<void()> changed;

private:
    bool isPublic() const { return m_publicTransfer; }
    bool publicProgramReady() const { return PublicCandidateTransfer::programReady(m_publicProgram); }
    void drain()
    {
        const auto bytes = m_process.readAllStandardOutput();
        if (m_transferFailed) return;
        if (bytes.size() > 8192 - m_output.size()) { m_transferFailed = true; m_process.kill(); }
        else m_output += bytes;
    }
    static QString PublicFixtureId(const QString& url)
    {
        if (url == "https://space.bilibili.com/123/lists/456?type=season") return "456";
        if (url == "https://space.bilibili.com/123/lists/458?type=season") return "458";
        return {};
    }

    void dispatch()
    {
        if (!active() || m_stopping) return;
        const int index = m_queue.index();
        const auto stage = QStringLiteral("attempt-%1").arg(index + 1);
        if ((isPublic() && !publicProgramReady()) || !m_destination->valid() || !QDir(m_root).mkdir(stage)) { settle({}); return; }
        using Publish = YtDlpAdapter::OfflinePlaylistPublish;
        m_publish = std::make_unique<Publish>(m_root, QDir(m_root).filePath(stage), m_destination->targetPath(), m_destination);
        if (!m_publish->valid() || !YtDlpAdapter::isEmptyPlaylistTestDirectory(m_publish->stagePath())) { settle({}); return; }
        m_status[index] = Status::Running;
        if (isPublic())
        {
            m_output.clear();
            m_transferFailed = false;
            m_process.setWorkingDirectory(m_publish->stagePath());
            m_deadline.start(60000);
            m_process.start(m_publicProgram, PublicCandidateTransfer::arguments(m_candidates.at(index), m_publish->stagePath()), QIODevice::ReadOnly);
            notify();
            return;
        }
#ifndef NDEBUG
        DownloadOptions options;
        options.url = m_queue.currentUrl();
        options.outputDirectory = m_publish->stagePath();
        options.mode = DownloadMode::VideoOnly;
        options.mergeAudioVideo = false;
        options.formatExpression = QStringLiteral("bestvideo/best");
        m_engine.startDownload(options);
        notify();
#endif
    }

    void settle(const QString& file)
    {
        if (!active() || m_queue.exhausted()) return;
        if (m_stopping) { finalizeRemaining(); return; }
        auto result = Status::Failed;
        const auto& candidate = m_candidates.at(m_queue.index());
        const auto expected = m_publish ? (isPublic() ? file : QDir(m_publish->stagePath()).filePath("Synthetic [BV1234567890].mp4")) : QString{};
        const auto id = candidate.source.entry.video.id;
        if (m_publish && !file.isEmpty() && QDir::fromNativeSeparators(file) == expected &&
            m_publish->record(expected, 1, id, "mp4"))
        {
            const auto saved = m_publish->settle(true);
            if (saved.published == 1) result = Status::Saved;
            if (saved.skipped == 1) result = Status::Skipped;
        }
        m_publish.reset();
        m_status[m_queue.index()] = result;
        if (result == Status::Failed)
        {
            m_queue.settleFailure();
            finalizeRemaining();
            return;
        }
        m_queue.settleSuccess();
        if (m_queue.exhausted()) m_queue.end();
        else QTimer::singleShot(0, this, [this] { dispatch(); });
        notify();
    }

    void finalizeRemaining()
    {
        m_publish.reset();
        for (int i = m_queue.index(); i >= 0 && i < m_status.size(); ++i)
            m_status[i] = m_status[i] == Status::Running ? Status::Stopped : Status::NotDispatched;
        m_queue.end();
        notify();
    }

    void notify() { if (changed) changed(); }

    const QList<Candidate> m_candidates;
    QList<Status> m_status;
    BatchDownloadQueue m_queue;
    QString m_root;
    const QString m_outputParent;
    const QString m_publicProgram;
    const bool m_publicTransfer;
    YtDlpAdapter::OfflinePlaylistPublish::ExistingDestinationLease m_destination;
    std::unique_ptr<YtDlpAdapter::OfflinePlaylistPublish> m_publish;
#ifndef NDEBUG
    YtDlpDownloadEngine m_engine;
#endif
    QProcess m_process;
    QTimer m_deadline;
    QByteArray m_output;
    bool m_transferFailed = false;
    bool m_started = false, m_stopping = false;
};
#endif
