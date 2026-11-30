#include "OwnedFictionalFile.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QDir>
#include <iostream>
#include <type_traits>
#include <stdexcept>
static_assert(!std::is_copy_constructible_v<OwnedFictionalFile>);
static_assert(!std::is_move_constructible_v<OwnedFictionalFile>);
int main(int argc, char** argv) try
{
    QCoreApplication app(argc, argv);
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* text)
    { ++checks; if (!ok) { ++failures; std::cout << "FAIL: " << text << '\n'; } };
    QTemporaryDir dir(QDir::tempPath() + "/dsh-owned-fictional-XXXXXX");
    if (!dir.isValid()) throw std::runtime_error("cannot create probe directory");
    dir.setAutoRemove(false);
    const auto path = QDir::toNativeSeparators(dir.filePath("fictional.bin")).toStdWString();
    const auto directory = QDir::toNativeSeparators(dir.path()).toStdWString();
    std::cout << "Probe directory (retained on failure): " << dir.path().toStdString() << '\n';
    {
        OwnedFictionalFile file(path);
        if (!file.valid()) throw std::runtime_error("cannot create fictional file");
        check(!file.writeFictional(static_cast<OwnedFictionalFile::WriteProbe>(99)) &&
              file.writeState() == OwnedFictionalFile::WriteState::NotAttempted, "unknown probe does not write");
        check(file.writeFictional() && file.writeState() == OwnedFictionalFile::WriteState::Complete,
              "fixed fictional write completes preparation");
        check(!file.writeFictional(), "complete preparation cannot write twice");
        OwnedFictionalFile collision(path);
        check(!collision.valid(), "wrapper cannot overwrite existing object");
        if (!SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY))
            throw std::runtime_error("cannot set test file readonly attribute");
        check(!file.markAndClose(), "readonly attribute causes explicit deletion failure");
        check(file.valid() && !file.deletionMarked() && file.lastError() == ERROR_ACCESS_DENIED,
              "failed deletion keeps exact original handle and error");
        check(GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES, "failed cleanup leaves file present");
        if (!SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL))
            throw std::runtime_error("cannot restore test file attribute");
        check(file.markAndClose(), "cleanup retry succeeds after restoring attribute");
        check(!file.valid() && file.deletionMarked(), "successful explicit cleanup closes handle");
        check(file.markAndClose(), "successful cleanup idempotent");
    }
    const DWORD attributes = GetFileAttributesW(path.c_str());
    const DWORD error = GetLastError();
    const bool gone = attributes == INVALID_FILE_ATTRIBUTES && error == ERROR_FILE_NOT_FOUND;
    check(gone, "fixed registered path absent after cleanup");
    const bool removed = gone && RemoveDirectoryW(directory.c_str()) != 0;
    check(removed, "remove only empty probe directory");
    if (!removed) std::cout << "Residual test directory: " << dir.path().toStdString() << '\n';
    std::cout << "OwnedFictionalFile: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
catch (const std::exception& error) { std::cout << "FAIL: " << error.what() << '\n'; return 1; }
