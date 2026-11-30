#include "../src/infrastructure/ytdlp/PlaylistSelectionSession.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <iostream>
#include <stdexcept>
#include <string>

using Session = YtDlpAdapter::PlaylistSelectionSession;
using State = Session::State;
#define CHECK(expr) do { if (!(expr)) throw std::runtime_error("line " + std::to_string(__LINE__) + ": " #expr); } while (false)

namespace {
constexpr auto Candidate = "MD_LIST_CANDIDATES:";
constexpr auto Selected = "MD_LIST_SELECTED:";

int fixture(const QString& scenario)
{
    const auto candidate = [](int i, const char* id) {
        std::cout << Candidate << "[{\"id\":\"same\",\"playlist_id\":\"list\",\"playlist_index\":" << i
                  << "},[{\"format_id\":\"" << id << "\",\"height\":720}]]\n" << std::flush;
    };
    const auto selected = [](int i, const char* id) {
        std::cout << Selected << "{\"id\":\"same\",\"playlist_id\":\"list\",\"playlist_index\":" << i
                  << ",\"format_id\":\"" << id << "\"}" << std::flush;
    };
    std::string answer;
    if (scenario == "ok")
    {
        std::cout << "MD_LIST_CAN" << std::flush;
        if (!std::getline(std::cin, answer) || answer != "release fragment") return 9;
        std::cout << "DIDATES:[{\"id\":\"same\",\"playlist_id\":\"list\",\"playlist_index\":1},"
                     "[{\"format_id\":\"301\",\"height\":720}]]\r\n" << std::flush;
    }
    else
        candidate(1, "301");
    if (!std::getline(std::cin, answer) || answer != "all[format_id~='^301$']") return 9;
    if (scenario == "missing-confirmation") return 0;
    if (scenario == "wrong-confirmation") { selected(2, "301"); return 0; }
    selected(1, "301");
    if (scenario == "abort")
    {
        // Stderr is not a trusted protocol channel, even for a syntactically valid frame.
        std::cerr << "MD_LIST_SELECTED:{\"playlist_id\":\"list\",\"id\":\"same\",\"playlist_index\":2,\"format_id\":\"302\"}\n";
        return 7;
    }
    std::cout << '\n';
    candidate(2, "302");
    if (!std::getline(std::cin, answer) || answer != "all[format_id~='^302$']") return 9;
    selected(2, "302"); // No trailing newline: only finish may release this frame.
    return 0;
}

// Test-only transport adapter. Never logs wire data or launches a real downloader.
class Transport
{
public:
    QUuid attempt = QUuid::createUuid();
    Session session{attempt};
    int answers = 0;
    int writeFailures = 0;
    QByteArray pending;
    bool closeBeforeWrite = false;

    void drain(const QUuid& sender, const QByteArray& bytes, bool final, QProcess& child)
    {
        if (sender != attempt || session.state() == State::Failed || session.state() == State::Succeeded) return;
        pending += bytes;
        while (!pending.isEmpty())
        {
            auto end = pending.indexOf('\n');
            if (end < 0 && !final)
            {
                if (pending.size() > 65536) session.transportFailed(attempt);
                return;
            }
            if (end < 0) end = pending.size();
            if (end > 65536) { session.transportFailed(attempt); return; }
            const auto line = pending.left(end).trimmed();
            pending.remove(0, qMin(end + 1, pending.size()));
            frame(line, child);
            if (session.state() == State::Failed) return;
        }
    }

private:
    void frame(const QByteArray& line, QProcess& child)
    {
        const bool isCandidate = line.startsWith(Candidate);
        if (!isCandidate && !line.startsWith(Selected)) return;
        const auto doc = QJsonDocument::fromJson(line.mid(line.indexOf(':') + 1));
        const auto data = doc.array();
        if (isCandidate ? (data.size() != 2 || !data.at(0).isObject() || !data.at(1).isArray()) : !doc.isObject())
        {
            session.transportFailed(attempt);
            return;
        }
        const auto header = isCandidate ? data.at(0).toObject() : doc.object();
        const Session::Item item{header.value("playlist_id").toString(), header.value("playlist_index").toInt(),
                                 header.value("id").toString()};
        if (!isCandidate)
        {
            session.confirm(attempt, item, header.value("format_id").toString());
            return;
        }
        QStringList ids;
        for (const auto& f : data.at(1).toArray()) ids.append(f.toObject().value("format_id").toString());
        const auto prompt = session.candidates(attempt, item, ids);
        if (!prompt) return;
        const auto answer = session.answer(*prompt, {ids.first()});
        if (!answer) return;
        if (closeBeforeWrite) child.closeWriteChannel();
        const auto wire = answer->toUtf8();
        if (child.write(wire) != wire.size())
        {
            ++writeFailures;
            session.transportFailed(attempt);
        }
        else
            ++answers;
    }
};

void run(const QString& executable, const QString& scenario, State expected, int confirmations, int answers)
{
    Transport transport;
    transport.closeBeforeWrite = scenario == "write-failure";
    QProcess child;
    child.setProgram(executable);
    child.setArguments({"--fixture", scenario});
    bool fragmentReleased = false;
    bool fragmentObserved = false;
    constexpr auto fragment = "MD_LIST_CAN";
    const auto retired = QUuid::createUuid();
    // A late frame must not contaminate the new process's partially assembled record.
    const auto feed = [&](const QByteArray& bytes) {
        transport.drain(transport.attempt, bytes, false, child);
        if (scenario == "ok" && !fragmentReleased && transport.pending == fragment)
        {
            fragmentObserved = transport.answers == 0 && transport.session.confirmedCount() == 0;
            transport.drain(retired, "MD_LIST_SELECTED:bad\n", false, child);
            CHECK(transport.pending == fragment);
            fragmentReleased = true;
            CHECK(child.write("release fragment\n") == 17);
        }
    };
    child.start();
    CHECK(child.waitForStarted(5000));
    QElapsedTimer timer;
    timer.start();
    while (child.state() != QProcess::NotRunning && timer.elapsed() < 5000)
    {
        child.waitForReadyRead(50);
        feed(child.readAllStandardOutput());
    }
    if (child.state() != QProcess::NotRunning)
    {
        child.kill();
        child.waitForFinished(2000);
        throw std::runtime_error("fixture timed out");
    }
    if (scenario == "ok")
    {
        CHECK(fragmentObserved);
        CHECK(transport.session.confirmedCount() == 1);
    }
    // Deliberately treat all remaining stdout, including an unterminated line, before terminal status.
    transport.drain(transport.attempt, child.readAllStandardOutput(), true, child);
    transport.session.finish(transport.attempt, child.exitStatus() == QProcess::NormalExit, child.exitCode());
    CHECK(transport.session.state() == expected);
    CHECK(transport.session.confirmedCount() == confirmations && transport.answers == answers);
    if (scenario == "write-failure") CHECK(transport.writeFailures == 1 && child.exitCode() == 9);
    if (scenario == "abort") CHECK(child.exitCode() == 7 && child.readAllStandardError().startsWith(Selected));
}
}

int main(int argc, char** argv)
try
{
    QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() == 3 && args.at(1) == "--fixture") return fixture(args.at(2));
    CHECK(args.size() == 1);
    run(app.applicationFilePath(), "ok", State::Succeeded, 2, 2);
    run(app.applicationFilePath(), "abort", State::Failed, 1, 1);
    run(app.applicationFilePath(), "missing-confirmation", State::Failed, 0, 1);
    run(app.applicationFilePath(), "wrong-confirmation", State::Failed, 0, 1);
    run(app.applicationFilePath(), "write-failure", State::Failed, 0, 0);
    std::cout << "Playlist QProcess scenarios passed\n";
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
