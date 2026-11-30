#include <QCoreApplication>
#include <QTemporaryDir>
#include <QDir>
#include <iostream>
#include <stdexcept>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

struct Handle
{
    HANDLE value = INVALID_HANDLE_VALUE;
    ~Handle() { close(); }
    void close() { if (value != INVALID_HANDLE_VALUE) { CloseHandle(value); value = INVALID_HANDLE_VALUE; } }
};

int main(int argc, char** argv) try
{
    QCoreApplication app(argc, argv);
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* text)
    { ++checks; if (!ok) { ++failures; std::cout << "FAIL: " << text << " error=" << GetLastError() << '\n'; } };
    QTemporaryDir dir(QDir::tempPath() + "/dsh-handle-probe-XXXXXX");
    if (!dir.isValid()) throw std::runtime_error("cannot create test directory");
    dir.setAutoRemove(false); // Never recursively remove unknown objects, even on failure.
    const auto directory = QDir::toNativeSeparators(dir.path()).toStdWString();
    const auto path = QDir::toNativeSeparators(dir.filePath("fictional.bin")).toStdWString();
    const auto renamed = QDir::toNativeSeparators(dir.filePath("unexpected.bin")).toStdWString();
    Handle owned{CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE | DELETE,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
    if (owned.value == INVALID_HANDLE_VALUE)
    {
        std::cout << "Residual test directory: " << dir.path().toStdString() << '\n';
        throw std::runtime_error("cannot create registered test file");
    }
    BY_HANDLE_FILE_INFORMATION info{};
    check(GetFileInformationByHandle(owned.value, &info) != 0, "query original file identity");
    check((info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == 0,
          "normal non-reparse test object");
    const char data[] = "FICTIONAL-HANDLE-PROBE";
    DWORD written = 0;
    check(WriteFile(owned.value, data, sizeof(data), &written, nullptr) && written == sizeof(data), "complete fictional write");
    check(FlushFileBuffers(owned.value) != 0, "flush fictional data");
    Handle duplicate{CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr)};
    const DWORD collision = GetLastError();
    check(duplicate.value == INVALID_HANDLE_VALUE && (collision == ERROR_FILE_EXISTS || collision == ERROR_ALREADY_EXISTS),
          "CREATE_NEW refuses existing object");
    LARGE_INTEGER zero{};
    char readback[sizeof(data)]{};
    DWORD read = 0;
    check(SetFilePointerEx(owned.value, zero, nullptr, FILE_BEGIN) &&
          ReadFile(owned.value, readback, sizeof(readback), &read, nullptr) && read == sizeof(data) &&
          QByteArray(readback, read) == QByteArray(data, sizeof(data)), "collision did not overwrite original bytes");
    const bool deleteDenied = DeleteFileW(path.c_str()) == 0;
    const DWORD deleteError = GetLastError();
    check(deleteDenied && deleteError == ERROR_SHARING_VIOLATION, "other path deleter denied by sharing conflict");
    const bool renameDenied = MoveFileExW(path.c_str(), renamed.c_str(), 0) == 0;
    const DWORD renameError = GetLastError();
    check(renameDenied && renameError == ERROR_SHARING_VIOLATION, "other path renamer denied by sharing conflict");
    Handle reader{CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
    check(reader.value != INVALID_HANDLE_VALUE, "reader explicitly shares existing DELETE access");
    reader.close();
    FILE_DISPOSITION_INFO disposition{TRUE};
    const bool marked = SetFileInformationByHandle(owned.value, FileDispositionInfo, &disposition, sizeof(disposition)) != 0;
    check(marked, "original DELETE-capable handle marks object for deletion");
    owned.close();
    const DWORD attributes = GetFileAttributesW(path.c_str());
    const DWORD absentError = GetLastError();
    const bool absent = attributes == INVALID_FILE_ATTRIBUTES && absentError == ERROR_FILE_NOT_FOUND;
    check(marked && absent, "registered path absent after marked handle closes in fixed test namespace");
    // No fallback path deletion, wiping, enumeration or recursive directory removal.
    const bool directoryRemoved = marked && absent && RemoveDirectoryW(directory.c_str()) != 0;
    check(directoryRemoved, "remove only empty test directory");
    if (!directoryRemoved) std::cout << "Residual test directory: " << dir.path().toStdString() << '\n';
    std::cout << "WindowsFileHandle: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
catch (const std::exception& error) { std::cout << "FAIL: " << error.what() << '\n'; return 1; }
