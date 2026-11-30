#include "../src/infrastructure/ytdlp/EngineSignalFence.h"
#include "../src/application/DownloadCompletionGate.h"
#include "../core/YtDlpDownloadEngine.h"

#include <QCoreApplication>
#include <QEvent>
#include <QPointer>
#include <array>
#include <functional>
#include <iostream>
#include <memory>
#include <vector>

namespace {
enum Signal { Started, State, Progress, Finished, Failed, Cancelled, Stopped, Log, Diagnostic, Count };

struct Effects
{
    std::array<int, Count> calls{};
    DownloadCompletionGate gate;
    int settlements = 0;
    int winner = -1;
    DownloadState state = DownloadState::Idle;
    DownloadProgress progress;
    QString output, error, log, diagnostic;

    void terminal(Signal signal)
    {
        ++calls[signal];
        if (gate.consume()) { ++settlements; winner = signal; }
    }
};

// These are the real engine signals, not a fake emitter or direct calls to the
// guarded functors. All nine connections use the production guard and explicit
// queued delivery, even though sender and receiver live on the same thread.
std::vector<QMetaObject::Connection> connectAll(YtDlpDownloadEngine& engine,
    QObject& receiver, const EngineSignalFence& fence, Effects& effects)
{
    return {
        QObject::connect(&engine, &YtDlpDownloadEngine::downloadStarted, &receiver,
            fence.guard<>([&] { ++effects.calls[Started]; }), Qt::QueuedConnection),
        QObject::connect(&engine, &YtDlpDownloadEngine::stateChanged, &receiver,
            fence.guard<DownloadState>([&](DownloadState state) {
                ++effects.calls[State]; effects.state = state;
            }), Qt::QueuedConnection),
        QObject::connect(&engine, &YtDlpDownloadEngine::progressChanged, &receiver,
            fence.guard<const DownloadProgress&>([&](const DownloadProgress& progress) {
                ++effects.calls[Progress]; effects.progress = progress;
            }), Qt::QueuedConnection),
        QObject::connect(&engine, &YtDlpDownloadEngine::downloadFinished, &receiver,
            fence.guard<const QString&>([&](const QString& output) {
                effects.output = output; effects.terminal(Finished);
            }), Qt::QueuedConnection),
        QObject::connect(&engine, &YtDlpDownloadEngine::downloadFailed, &receiver,
            fence.guard<const QString&>([&](const QString& error) {
                effects.error = error; effects.terminal(Failed);
            }), Qt::QueuedConnection),
        QObject::connect(&engine, &YtDlpDownloadEngine::downloadCancelled, &receiver,
            fence.guard<>([&] { effects.terminal(Cancelled); }), Qt::QueuedConnection),
        QObject::connect(&engine, &YtDlpDownloadEngine::downloadStoppedForDecision, &receiver,
            fence.guard<>([&] { ++effects.calls[Stopped]; }), Qt::QueuedConnection),
        QObject::connect(&engine, &YtDlpDownloadEngine::logMessage, &receiver,
            fence.guard<const QString&>([&](const QString& text) {
                ++effects.calls[Log]; effects.log = text;
            }), Qt::QueuedConnection),
        QObject::connect(&engine, &YtDlpDownloadEngine::diagnosticMessage, &receiver,
            fence.guard<const QString&>([&](const QString& text) {
                ++effects.calls[Diagnostic]; effects.diagnostic = text;
            }), Qt::QueuedConnection)
    };
}

void disconnectAll(const std::vector<QMetaObject::Connection>& connections)
{
    for (const auto& connection : connections) QObject::disconnect(connection);
}

void drain(QObject& receiver)
{
    // Deliberately do not process DeferredDelete here: queued signal delivery
    // and deferred destruction are separate behaviors under test.
    QCoreApplication::sendPostedEvents(&receiver, QEvent::MetaCall);
}

DownloadProgress sampleProgress(const QString& marker)
{
    DownloadProgress progress;
    progress.state = DownloadState::Downloading;
    progress.percentage = 37.5;
    progress.downloadedBytes = 123;
    progress.totalBytes = 456;
    progress.speedBytesPerSecond = 789.5;
    progress.etaSeconds = 12;
    progress.currentFile = marker + "-file";
    progress.statusText = marker + "-status";
    return progress;
}

void emitTerminal(YtDlpDownloadEngine& engine, int kind, const QString& marker)
{
    if (kind == 0) engine.downloadFinished(marker + "-output");
    if (kind == 1) engine.downloadFailed(marker + "-error");
    if (kind == 2) engine.downloadCancelled();
}

void emitAll(YtDlpDownloadEngine& engine, const QString& marker, int first = 0)
{
    engine.downloadStarted();
    engine.stateChanged(DownloadState::Downloading);
    engine.progressChanged(sampleProgress(marker));
    engine.downloadStoppedForDecision();
    engine.logMessage(marker + "-log");
    engine.diagnosticMessage(marker + "-diagnostic");
    for (int offset = 0; offset < 3; ++offset)
        emitTerminal(engine, (first + offset) % 3, marker);
}
} // namespace

int main(int argc, char** argv) try
{
    QCoreApplication app(argc, argv);
    qRegisterMetaType<DownloadState>();
    qRegisterMetaType<DownloadProgress>();
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* name) {
        ++checks;
        if (!ok) { ++failures; std::cout << "FAIL: " << name << '\n'; }
    };
    const auto untouched = [&](const Effects& effects) {
        for (int signal = 0; signal < Count; ++signal)
            check(effects.calls[signal] == 0, "retired signal has no callback side effect");
        check(effects.settlements == 0 && effects.winner == -1,
            "retired terminal cannot settle current operation");
        check(effects.state == DownloadState::Idle && effects.progress.percentage == -1.0 &&
            effects.output.isEmpty() && effects.error.isEmpty() && effects.log.isEmpty() &&
            effects.diagnostic.isEmpty(), "retired payloads do not mutate receiver");
    };

    // Queue every A signal before rotation/disconnection, then begin B before
    // draining A. Disconnection alone does not retract already queued calls.
    // Parameterize which of the three B terminal signals reaches the latch first.
    for (int first = 0; first < 3; ++first)
    {
        QObject receiver;
        YtDlpDownloadEngine a, b;
        EngineSignalFence fence;
        Effects effects;
        fence.rotate();
        effects.gate.begin();
        auto connectionsA = connectAll(a, receiver, fence, effects);
        emitAll(a, "A");
        untouched(effects);
        const auto oldIdentity = fence.identity();
        fence.rotate();
        check(oldIdentity.expired(), "rotation expires A identity before disconnect");
        disconnectAll(connectionsA);
        effects.gate.begin();
        const auto connectionsB = connectAll(b, receiver, fence, effects);
        drain(receiver);
        untouched(effects);
        // Probe without consuming B's actual latch: copying the value-only gate
        // proves it is still pending, while B's real terminal must settle below.
        auto gateProbe = effects.gate;
        check(gateProbe.consume(), "draining retired A leaves B gate unconsumed");
        emitAll(b, "B", first);
        untouched(effects);
        drain(receiver);
        for (int signal = 0; signal < Count; ++signal)
            check(effects.calls[signal] == 1, "all nine current B signals arrive exactly once");
        check(effects.settlements == 1 && effects.winner == Finished + first,
            "parameterized first terminal wins shared completion gate");
        check(effects.state == DownloadState::Downloading, "current state payload preserved");
        const auto expected = sampleProgress("B");
        check(effects.progress.state == expected.state &&
            effects.progress.percentage == expected.percentage &&
            effects.progress.downloadedBytes == expected.downloadedBytes &&
            effects.progress.totalBytes == expected.totalBytes &&
            effects.progress.speedBytesPerSecond == expected.speedBytesPerSecond &&
            effects.progress.etaSeconds == expected.etaSeconds &&
            effects.progress.currentFile == expected.currentFile &&
            effects.progress.statusText == expected.statusText, "queued progress payload preserved");
        check(effects.output == "B-output" && effects.error == "B-error" &&
            effects.log == "B-log" && effects.diagnostic == "B-diagnostic",
            "queued string payloads preserved");
        for (int duplicate = 0; duplicate < 3; ++duplicate)
            emitTerminal(b, duplicate, "duplicate");
        drain(receiver);
        check(effects.settlements == 1 && effects.winner == Finished + first,
            "duplicate and conflicting terminals never resettle");
        check(!effects.gate.consume(), "settled B gate remains consumed");
        disconnectAll(connectionsB);
    }

    // A synchronous preparation failure may precede downloadStarted. It must
    // settle once; there is no running/process/network prerequisite.
    {
        QObject receiver;
        YtDlpDownloadEngine engine;
        EngineSignalFence fence;
        Effects effects;
        fence.rotate();
        effects.gate.begin();
        const auto connection = QObject::connect(&engine, &YtDlpDownloadEngine::downloadFailed,
            &receiver, fence.guard<const QString&>([&](const QString& error) {
                effects.error = error; effects.terminal(Failed);
            }), Qt::DirectConnection);
        engine.downloadFailed("synchronous preparation failure");
        check(effects.settlements == 1 && effects.winner == Failed &&
            effects.error == "synchronous preparation failure", "synchronous failure settles before return");
        engine.downloadFailed("duplicate failure");
        check(effects.settlements == 1 && !effects.gate.consume(), "synchronous duplicate is harmless");
        QObject::disconnect(connection);
    }

    // Stop/await/continue belong to one engine identity, not a new attempt.
    // In particular downloadStarted on continuation must not begin the latch.
    {
        QObject receiver;
        YtDlpDownloadEngine engine;
        EngineSignalFence fence;
        Effects effects;
        fence.rotate();
        const auto identity = fence.identity();
        effects.gate.begin();
        const auto connections = connectAll(engine, receiver, fence, effects);
        engine.stateChanged(DownloadState::StoppingForDecision);
        engine.downloadStoppedForDecision();
        engine.stateChanged(DownloadState::AwaitingDecision);
        engine.downloadStarted();
        engine.stateChanged(DownloadState::Downloading);
        drain(receiver);
        check(!identity.expired() && !identity.owner_before(fence.identity()) &&
            !fence.identity().owner_before(identity), "stop/continue keeps same fence identity");
        check(effects.calls[Stopped] == 1 && effects.calls[Started] == 1 &&
            effects.settlements == 0, "stop/continue does not settle");
        auto probe = effects.gate;
        check(probe.consume(), "stop/continue preserves pending gate");
        engine.downloadFinished("resumed-output");
        drain(receiver);
        check(effects.settlements == 1, "continued operation settles once");
        engine.downloadStoppedForDecision();
        engine.downloadStarted();
        engine.downloadFailed("late after continuation");
        drain(receiver);
        check(effects.settlements == 1 && !effects.gate.consume(),
            "same-identity stop/continue cannot reopen consumed gate");
        // A modal decision may retain only this weak identity across reentry.
        // Replacement during the decision must make that retained identity stale.
        const auto stoppedBeforeReplacement = effects.calls[Stopped];
        engine.downloadStoppedForDecision();
        fence.rotate();
        check(identity.expired(), "modal decision weak identity expires on replacement");
        drain(receiver);
        check(effects.calls[Stopped] == stoppedBeforeReplacement,
            "queued stopped callback cannot revive after modal replacement");
        disconnectAll(connections);
    }

    // Receiver outlives the fence: destruction must invalidate queued callbacks
    // without depending on QObject context destruction or disconnection.
    for (int destroy = 0; destroy < 2; ++destroy)
    {
        QObject receiver;
        YtDlpDownloadEngine engine;
        auto fence = std::make_unique<EngineSignalFence>();
        Effects effects;
        fence->rotate();
        effects.gate.begin();
        const auto identity = fence->identity();
        const auto connections = connectAll(engine, receiver, *fence, effects);
        emitAll(engine, "retired");
        if (destroy) fence.reset();
        else fence->invalidate();
        check(identity.expired(), "invalidate/destruction expires retained weak identity");
        drain(receiver);
        untouched(effects);
        emitAll(engine, "after-retirement");
        drain(receiver);
        untouched(effects);
        auto probe = effects.gate;
        check(probe.consume(), "invalidate/destruction leaves gate untouched");
        disconnectAll(connections);
    }

    {
        QObject receiver;
        YtDlpDownloadEngine engine;
        EngineSignalFence fence;
        Effects effects;
        effects.gate.begin();
        // An uninitialized identity is inert, even if initialized later.
        const auto emptyConnections = connectAll(engine, receiver, fence, effects);
        emitAll(engine, "empty");
        std::vector<std::weak_ptr<const int>> retired;
        for (int rotation = 0; rotation < 16; ++rotation)
        {
            fence.rotate();
            retired.push_back(fence.identity());
            const auto connections = connectAll(engine, receiver, fence, effects);
            emitAll(engine, "old");
            disconnectAll(connections);
        }
        fence.invalidate();
        fence.rotate();
        for (const auto& identity : retired)
            check(identity.expired(), "multiple rotations never revive old identity");
        drain(receiver);
        untouched(effects);
        disconnectAll(emptyConnections);
        const auto currentConnections = connectAll(engine, receiver, fence, effects);
        engine.downloadFailed("current after rotations");
        drain(receiver);
        check(effects.settlements == 1 && effects.winner == Failed,
            "latest identity still works after many rotations and invalidate");
        disconnectAll(currentConnections);
    }

    {
        QObject receiver;
        auto* engine = new YtDlpDownloadEngine;
        QPointer<YtDlpDownloadEngine> alive(engine);
        EngineSignalFence fence;
        Effects effects;
        fence.rotate();
        effects.gate.begin();
        const auto connections = connectAll(*engine, receiver, fence, effects);
        engine->downloadStarted();
        engine->deleteLater();
        check(!alive.isNull(), "deleteLater does not destroy engine synchronously");
        check(effects.calls[Started] == 0, "deleteLater does not drain queued signals");
        fence.invalidate();
        drain(receiver);
        untouched(effects);
        check(!alive.isNull(), "MetaCall drain does not force DeferredDelete");
        QCoreApplication::sendPostedEvents(engine, QEvent::DeferredDelete);
        check(alive.isNull(), "explicit DeferredDelete delivery destroys engine");
        drain(receiver);
        untouched(effects);
        // Connection handles remain safe to disconnect after sender destruction.
        disconnectAll(connections);
    }

    std::cout << "EngineSignalFence: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
catch (const std::exception& error)
{
    std::cout << "FAIL: unexpected exception: " << error.what() << '\n';
    return 1;
}
