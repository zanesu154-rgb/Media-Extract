#pragma once

#include "../../application/OfflinePlaylistExpansion.h"
#include "InvocationArguments.h"
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QTimer>
#include <functional>
#include <utility>

// Protocol for the dedicated synthetic helper only, not a yt-dlp CLI contract.
namespace OfflinePlaylistExpansion
{
    struct Request { QString url; QString label; };
    enum class Failure { None, Start, Exit, Output, Timeout };
    // Fixed categories only; no child-provided strings cross the rejection boundary.
    enum class OutputIssue { None, Size, Request, Json, RootKind, RootExtractor, ParentId, ParentUrl, Entries, EntryKind, Position, VideoId, VideoUrl };
    struct Rejection { QString label; Failure reason; OutputIssue issue; };
    struct ExpansionResult
    {
        QList<Parent> parents;
        QList<Rejection> rejected;
    };

    inline constexpr qsizetype maxOutputBytes = 32 * 1024;

    inline std::optional<Parent> parseParent(const Request& request, const QByteArray& output)
    {
        if (output.size() > maxOutputBytes) return std::nullopt;
        const auto document = QJsonDocument::fromJson(output);
        if (!document.isObject()) return std::nullopt;
        const auto object = document.object();
        if (object.value("parent_url").toString() != request.url) return std::nullopt;
        const auto entries = object.value("entries").toArray();
        if (entries.isEmpty() || entries.size() > 50) return std::nullopt;

        Parent parent{request.url, request.label, {}};
        int lastPosition = 0;
        for (const auto& value : entries)
        {
            const auto fields = value.toObject();
            const int position = fields.value("playlist_index").toInt();
            const auto video = YtDlpAdapter::playlistVideoKey(fields);
            const auto title = fields.value("title").toString();
            if (position <= lastPosition || !video || title.trimmed().isEmpty() || title.size() > 256)
                return std::nullopt;
            lastPosition = position;
            parent.entries.append({position, *video, title});
        }
        return parent;
    }

    struct ParsedOutput
    {
        std::optional<Parent> parent;
        OutputIssue issue = OutputIssue::None;
    };

    struct ExpansionJob
    {
        Request request;
        QStringList arguments;
        std::function<ParsedOutput(const Request&, const QByteArray&)> parse;
        int deadlineMs;
        qsizetype outputLimit;
    };

    inline QList<ExpansionJob> fixtureJobs()
    {
        QList<ExpansionJob> jobs;
        for (const auto& suffix : {"a", "c", "d", "b"})
        {
            const auto letter = QString::fromLatin1(suffix);
            const auto url = QStringLiteral("https://example.invalid/playlist-") + letter;
            jobs.append({{url, QStringLiteral("列表 ") + letter.toUpper()}, {url},
                [](const Request& request, const QByteArray& output) { return ParsedOutput{parseParent(request, output)}; },
                3000, maxOutputBytes});
        }
        return jobs;
    }

    // Admit only a complete document from a successfully exited child.
    class ExpansionProcess final : public QObject
    {
    public:
        explicit ExpansionProcess(QString program) : m_program(std::move(program))
        {
            m_process.setStandardErrorFile(QProcess::nullDevice());
            m_process.setWorkingDirectory(QFileInfo(m_program).absolutePath());
            m_process.setProcessEnvironment(YtDlpAdapter::childEnvironment());
            m_timer.setSingleShot(true);
            connect(&m_process, &QProcess::readyReadStandardOutput, this, [this] { drain(); });
            connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
                drain();
                finish(m_forced != Failure::None ? m_forced :
                    (status == QProcess::NormalExit && code == 0 ? Failure::None : Failure::Exit));
            });
            connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
                if (error == QProcess::FailedToStart) finish(Failure::Start);
            });
            connect(&m_timer, &QTimer::timeout, this, [this] {
                m_forced = Failure::Timeout;
                m_process.kill();
            });
        }

        ~ExpansionProcess() override
        {
            // QProcess owns termination on destruction; don't dispatch results to a closing window.
            m_process.disconnect(this);
        }

        void start(QList<ExpansionJob> jobs, std::function<void(ExpansionResult)> done)
        {
            if (m_done || jobs.isEmpty() || !done) return;
            m_jobs = std::move(jobs);
            m_index = 0;
            m_result = {};
            m_done = std::move(done);
            launch();
        }

        void start(std::function<void(ExpansionResult)> done) { start(fixtureJobs(), std::move(done)); }

    private:
        void launch()
        {
            const auto& job = m_jobs.at(m_index);
            m_timer.start(job.deadlineMs);
            m_process.start(m_program, job.arguments, QIODevice::ReadOnly);
        }

        void drain()
        {
            const auto bytes = m_process.readAllStandardOutput();
            if (m_forced != Failure::None) return;
            if (bytes.size() > m_jobs.at(m_index).outputLimit - m_output.size())
            {
                m_forced = Failure::Output;
                m_process.kill();
            }
            else m_output.append(bytes);
        }

        void finish(Failure reason)
        {
            m_timer.stop();
            const auto& job = m_jobs.at(m_index);
            const auto& request = job.request;
            auto issue = reason == Failure::Output ? OutputIssue::Size : OutputIssue::None;
            if (reason == Failure::None)
            {
                auto parsed = job.parse(request, m_output);
                if (parsed.parent) m_result.parents.append(std::move(*parsed.parent));
                else
                {
                    reason = Failure::Output;
                    issue = parsed.issue;
                }
            }
            if (reason != Failure::None) m_result.rejected.append({request.label, reason, issue});
            m_output.clear();
            m_forced = Failure::None;
            ++m_index;
            // Let QProcess complete its terminal signal before starting the next attempt.
            QTimer::singleShot(0, this, [this] {
                if (m_index < m_jobs.size()) launch();
                else
                {
                    auto done = std::move(m_done);
                    done(std::move(m_result));
                }
            });
        }

        QList<ExpansionJob> m_jobs;
        QString m_program;
        QProcess m_process;
        QTimer m_timer;
        QByteArray m_output;
        Failure m_forced = Failure::None;
        qsizetype m_index = 0;
        ExpansionResult m_result;
        std::function<void(ExpansionResult)> m_done;
    };
}
