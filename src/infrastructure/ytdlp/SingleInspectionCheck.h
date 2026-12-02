#pragma once

#include "../../../core/YtDlpEngine.h"
#include <QTimer>
#include <QUuid>
#include <functional>
#include <optional>
#include <utility>

namespace YtDlpAdapter
{
// Single request adapter. The advisory entry stays anonymous. The execution
// entry may borrow a caller-owned temporary Cookie file until terminal delivery.
class SingleInspectionCheck final : public QObject
{
public:
    enum class Outcome { Parsed, Unconfirmed, Cancelled, TimedOut };
    using Completion = std::function<void(QUuid, Outcome)>;
    using MetadataCompletion = std::function<void(QUuid, Outcome, const VideoInfo&)>;
    using DiagnosticCompletion = std::function<void(QUuid, Outcome, const VideoInfo&, InspectionFailure)>;

    explicit SingleInspectionCheck(const QString& executable, QObject* parent = nullptr,
        std::function<void(const QString&)> diagnostic = {})
        : QObject(parent), m_engine(nullptr, executable)
    {
        if (diagnostic) connect(&m_engine, &YtDlpEngine::diagnosticMessage, this, std::move(diagnostic));
        m_timer.setSingleShot(true);
        connect(&m_timer, &QTimer::timeout, this, [this] {
            if (!m_stopOutcome) m_stopOutcome = Outcome::TimedOut;
            settleStop();
        });
        connect(&m_engine, &YtDlpEngine::inspectionFinished, this, [this](const VideoInfo& info) {
            if (info.formats.isEmpty()) finish(Outcome::Unconfirmed);
            else finish(Outcome::Parsed, info);
        });
        connect(&m_engine, &YtDlpEngine::inspectionFailed, this, [this](const QString&, InspectionFailure failure) {
            finish(Outcome::Unconfirmed, {}, failure);
        });
    }

    bool start(QUuid request, const QString& url, int timeoutMs, Completion completion)
    {
        if (!completion) return false;
        return startWithMetadata(request, url, timeoutMs,
            [completion = std::move(completion)](QUuid id, Outcome outcome, const VideoInfo&) {
                completion(id, outcome);
            });
    }

    bool stopAndWait() { return m_engine.stopAndWait(); }

    bool startWithMetadata(QUuid request, const QString& url, int timeoutMs, MetadataCompletion completion,
        const QString& temporaryCookieFile = {})
    {
        if (!completion) return false;
        return startWithDiagnostic(request, url, timeoutMs,
            [completion = std::move(completion)](QUuid id, Outcome outcome, const VideoInfo& info, InspectionFailure) {
                completion(id, outcome, info);
            }, temporaryCookieFile);
    }

    bool startWithDiagnostic(QUuid request, const QString& url, int timeoutMs, DiagnosticCompletion completion,
        const QString& temporaryCookieFile = {})
    {
        if (!m_request.isNull() || request.isNull() || timeoutMs <= 0 || !completion)
            return false;
        m_request = request;
        m_completion = std::move(completion);
        m_timer.start(timeoutMs);
        m_engine.inspectSingleCheck(url, temporaryCookieFile);
        return true;
    }

    bool cancel(QUuid request)
    {
        if (request.isNull() || request != m_request || m_stopOutcome || m_deliveryPending)
            return false;
        m_stopOutcome = Outcome::Cancelled;
        settleStop();
        return true;
    }

private:
    void settleStop()
    {
        // Existing engine shutdown is silent. If exit isn't confirmed yet,
        // keep ownership and retry without accepting a replacement request.
        m_engine.requestSilentStop();
        if (!m_engine.isRunning())
            finish(*m_stopOutcome);
        else
            m_timer.start(50);
    }

    void finish(Outcome outcome, VideoInfo info = {}, InspectionFailure failure = InspectionFailure::Unconfirmed)
    {
        if (m_request.isNull() || m_engine.isRunning() || m_deliveryPending) return;
        m_timer.stop();
        m_deliveryPending = true;
        // Hold the slot until delivery, then allow the receiver to start the next request.
        QTimer::singleShot(0, this, [this, outcome, info = std::move(info), failure] {
            const auto request = m_request;
            auto completion = std::move(m_completion);
            m_request = {};
            m_stopOutcome.reset();
            m_deliveryPending = false;
            completion(request, outcome, info, outcome == Outcome::TimedOut ? InspectionFailure::Network : failure);
        });
    }

    YtDlpEngine m_engine;
    QTimer m_timer;
    QUuid m_request;
    DiagnosticCompletion m_completion;
    std::optional<Outcome> m_stopOutcome;
    bool m_deliveryPending = false;
};
}
