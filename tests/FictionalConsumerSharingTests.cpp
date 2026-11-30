// Windows/QtCore TEST ONLY: fixed bytes in a stable normal test namespace.
// No credentials, network, shell, recursive cleanup or external tool copies.
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QProcess>
#include <QDir>
#include <QByteArray>
#include <QUuid>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <cstdio>
#include <cerrno>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "OwnedFictionalFile.h"

namespace
{
    constexpr char fictionalBytes[] = "FICTIONAL-OWNED-RESOURCE"; // Includes trailing NUL.

    struct FileHandle
    {
        HANDLE value = INVALID_HANDLE_VALUE;
        explicit FileHandle(HANDLE handle) : value(handle) {}
        FileHandle(const FileHandle&) = delete;
        FileHandle& operator=(const FileHandle&) = delete;
        ~FileHandle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
        bool close()
        {
            if (value == INVALID_HANDLE_VALUE) return true;
            if (!CloseHandle(value)) return false;
            value = INVALID_HANDLE_VALUE;
            return true;
        }
    };

    int childFailure(const char* stage, DWORD error = ERROR_SUCCESS)
    {
        std::cout << "consumer: " << stage << " error=" << error << '\n';
        return 2;
    }

    int runConsumer(const QString& path, const QString& mode)
    {
        if (mode == "timeout")
        {
            // Deliberate TEST hang, no file opened. Parent must kill/reap us.
            Sleep(10000);
            return childFailure("timeout child was not stopped");
        }
        if (mode != "compatible" && mode != "incompatible" && mode != "crt")
            return childFailure("invalid mode");
        const auto nativePath = QDir::toNativeSeparators(path).toStdWString();
        if (mode == "crt")
        {
            FILE* stream = nullptr;
            const errno_t error = _wfopen_s(&stream, nativePath.c_str(), L"r+b");
            if (stream) { fclose(stream); return childFailure("CRT open unexpectedly compatible"); }
            return error == EACCES ? 0 : childFailure("CRT open unexpected error", error);
        }
        const DWORD sharing = FILE_SHARE_READ | FILE_SHARE_WRITE |
            (mode == "compatible" ? FILE_SHARE_DELETE : 0);
        FileHandle file(CreateFileW(nativePath.c_str(), GENERIC_READ | GENERIC_WRITE,
            sharing, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        const DWORD openError = file.value == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
        if (mode == "incompatible")
        {
            // The parent owns DELETE access; this opener omits sharing DELETE.
            // Failure is expected BEFORE any file bytes can be read or changed.
            if (file.value != INVALID_HANDLE_VALUE)
            {
                if (!file.close()) return childFailure("unexpected open close failed", GetLastError());
                return childFailure("incompatible open unexpectedly succeeded");
            }
            if (openError != ERROR_SHARING_VIOLATION)
                return childFailure("unexpected incompatible open error", openError);
            return 0;
        }
        if (file.value == INVALID_HANDLE_VALUE) return childFailure("compatible open failed", openError);
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(file.value, &info))
            return childFailure("query attributes failed", GetLastError());
        if (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
            return childFailure("not a normal test file");
        LARGE_INTEGER size{};
        if (!GetFileSizeEx(file.value, &size)) return childFailure("query size failed", GetLastError());
        if (size.QuadPart != sizeof(fictionalBytes)) return childFailure("unexpected fictional size");
        char observed[sizeof(fictionalBytes)]{};
        DWORD read = 0;
        if (!ReadFile(file.value, observed, sizeof(observed), &read, nullptr))
            return childFailure("read failed", GetLastError());
        if (read != sizeof(fictionalBytes) ||
            QByteArray(observed, sizeof(observed)) != QByteArray(fictionalBytes, sizeof(fictionalBytes)))
            return childFailure("fictional bytes mismatch");
        // Only after verifying the complete fixed bytes (including NUL), rewrite
        // exactly those same bytes. No arbitrary input contents are accepted.
        LARGE_INTEGER beginning{};
        if (!SetFilePointerEx(file.value, beginning, nullptr, FILE_BEGIN))
            return childFailure("rewind failed", GetLastError());
        DWORD written = 0;
        if (!WriteFile(file.value, fictionalBytes, sizeof(fictionalBytes), &written, nullptr))
            return childFailure("write failed", GetLastError());
        if (written != sizeof(fictionalBytes)) return childFailure("short fictional write");
        if (!FlushFileBuffers(file.value)) return childFailure("flush failed", GetLastError());
        if (!file.close()) return childFailure("close failed", GetLastError());
        return 0;
    }
}

int main(int argc, char** argv) try
{
    QCoreApplication app(argc, argv);
    const auto arguments = app.arguments();
    if (arguments.size() > 1)
    {
        if (arguments.size() != 4 || arguments[1] != "--consumer")
            return childFailure("invalid arguments");
        // File I/O here is synchronous ordinary-local-file I/O; no child-side
        // timer is claimed to interrupt it. The parent bounds process lifetime.
        return runConsumer(arguments[2], arguments[3]);
    }

    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* label)
    {
        ++checks;
        if (!ok) { ++failures; std::cout << "FAIL: " << label << '\n'; }
    };
    QTemporaryDir directory(QDir::tempPath() + "/dsh-consumer-sharing-XXXXXX");
    if (!directory.isValid()) throw std::runtime_error("test directory creation failed");
    directory.setAutoRemove(false);
    std::cout << "Probe directory (retained on failure): " << directory.path().toStdString() << std::endl;
    const auto path = QDir::toNativeSeparators(directory.filePath("fictional.bin")).toStdWString();
    const auto nativeDirectory = QDir::toNativeSeparators(directory.path()).toStdWString();
    auto file = std::make_unique<OwnedFictionalFile>(QUuid::createUuid()); // Allocate before I/O.
    if (!file->create(path)) throw std::runtime_error("fictional file create failed");
    check(file->valid(), "parent retains original DELETE-capable file handle");
    if (!file->writeFictional()) throw std::runtime_error("fictional write failed");
    check(file->observedSize() == sizeof(fictionalBytes), "parent wrote exact fictional bytes including NUL");

    const auto consume = [&](const QString& mode)
    {
        QProcess process;
        process.setProgram(QCoreApplication::applicationFilePath());
        process.setArguments({"--consumer", directory.filePath("fictional.bin"), mode});
        process.start();
        const bool started = process.waitForStarted(5000);
        std::cout << "Consumer mode: " << mode.toStdString() << '\n';
        check(started, "selected consumer child started");
        const bool expectTimeout = mode == "timeout";
        const bool finished = started && (process.state() == QProcess::NotRunning ||
            process.waitForFinished(expectTimeout ? 100 : 5000));
        if (!finished && process.state() != QProcess::NotRunning)
        {
            process.kill();
            const bool reaped = process.waitForFinished(5000);
            check(reaped && process.state() == QProcess::NotRunning, "timed-out child killed and reaped");
            if (!reaped || process.state() != QProcess::NotRunning)
                throw std::runtime_error("child could not be confirmed stopped; no file cleanup attempted");
        }
        if (expectTimeout)
        {
            check(started && !finished && process.state() == QProcess::NotRunning,
                  "injected timeout detected and child confirmed stopped");
            return;
        }
        check(finished, mode == "compatible" ? "compatible child finished within deadline" :
              "incompatible child finished within deadline");
        const bool success = finished && process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
        check(success, mode == "compatible" ? "compatible verified read/rewrite/flush succeeded" :
              (mode == "crt" ? "CRT open returned expected EACCES" : "Win32 opener returned exact sharing violation"));
        if (!success)
        {
            // Only our fixed consumer stage/error messages, never file contents.
            const QByteArray diagnostic = (process.readAllStandardOutput() + process.readAllStandardError()).left(1024);
            std::cout << "Child " << mode.toStdString() << " diagnostic: " << diagnostic.constData() << '\n';
        }
        if (process.state() != QProcess::NotRunning)
            throw std::runtime_error("child still active; no file cleanup attempted");
    };
    consume("incompatible");
    consume("crt");
    consume("compatible");
    consume("timeout");
    check(file->valid(), "parent handle remains valid after both consumers stop");
    const bool markedAndClosed = file->markAndClose();
    check(markedAndClosed, "parent explicitly marks and closes after children exit");
    const DWORD attributes = GetFileAttributesW(path.c_str());
    const DWORD queryError = GetLastError();
    const bool absent = attributes == INVALID_FILE_ATTRIBUTES && queryError == ERROR_FILE_NOT_FOUND;
    check(absent, "fixed registered path absent");
    // Only remove our known empty test directory; no recursive/path-file fallback.
    const bool removed = markedAndClosed && absent && RemoveDirectoryW(nativeDirectory.c_str()) != 0;
    check(removed, "empty probe directory removed without recursion");
    if (!removed) std::cout << "Residual test directory: " << directory.path().toStdString() << '\n';
    std::cout << "FictionalConsumerSharing: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
catch (const std::exception& error)
{
    std::cout << "FAIL: " << error.what() << '\n';
    return 1;
}
