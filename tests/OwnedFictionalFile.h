#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <QUuid>

// TEST ONLY. Fixed bytes, normal stable namespace; not a credential adapter.
// Destructor closes the handle but NEVER deletes by path or hides leftovers.
class OwnedFictionalFile final
{
public:
    explicit OwnedFictionalFile(QUuid registration) : m_registration(registration) {}
    explicit OwnedFictionalFile(const std::wstring& path, QUuid registration = QUuid::createUuid())
        : OwnedFictionalFile(registration) { create(path); }
    bool create(const std::wstring& path)
    {
        if (m_creationAttempted) return false;
        m_creationAttempted = true;
        m_handle = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE | DELETE,
            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, CREATE_NEW,
            FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        m_creationFailed = !valid();
        m_creationError = m_creationFailed ? GetLastError() : ERROR_SUCCESS;
        return valid();
    }
    bool creationFailedWithoutHandle() const { return m_creationAttempted && m_creationFailed && !valid(); }
    DWORD creationError() const { return m_creationError; }
    ~OwnedFictionalFile() { if (valid()) CloseHandle(m_handle); }
    OwnedFictionalFile(const OwnedFictionalFile&) = delete;
    OwnedFictionalFile& operator=(const OwnedFictionalFile&) = delete;
    OwnedFictionalFile(OwnedFictionalFile&&) = delete;
    OwnedFictionalFile& operator=(OwnedFictionalFile&&) = delete;
    QUuid registration() const { return m_registration; }
    bool valid() const { return m_handle != INVALID_HANDLE_VALUE; }
    qint64 observedSize() const
    {
        LARGE_INTEGER size{};
        return valid() && GetFileSizeEx(m_handle, &size) ? size.QuadPart : -1;
    }
    bool deletionMarked() const { return m_marked; }
    DWORD lastError() const { return m_error; }
    enum class WriteProbe { Normal, PartialWrite, FlushFailure };
    enum class WriteState { NotAttempted, Complete, Failed };
    WriteState writeState() const { return m_writeState; }
    // Deterministic TEST injection: partial writes real prefix bytes; flush
    // failure skips flush and reports failure, not an OS/disk fault claim.
    bool writeFictional(WriteProbe probe = WriteProbe::Normal)
    {
        if (!valid() || m_marked || m_writeState != WriteState::NotAttempted ||
            (probe != WriteProbe::Normal && probe != WriteProbe::PartialWrite && probe != WriteProbe::FlushFailure))
            return false;
        m_writeState = WriteState::Failed;
        const char bytes[] = "FICTIONAL-OWNED-RESOURCE";
        DWORD written = 0;
        const DWORD requested = probe == WriteProbe::PartialWrite ? 5 : sizeof(bytes);
        if (!WriteFile(m_handle, bytes, requested, &written, nullptr) || written != sizeof(bytes)) return false;
        if (probe == WriteProbe::FlushFailure || !FlushFileBuffers(m_handle)) return false;
        m_writeState = WriteState::Complete;
        return true;
    }
    bool markAndClose()
    {
        if (m_marked && !valid()) return true;
        if (!valid()) return false;
        FILE_DISPOSITION_INFO disposition{TRUE};
        if (!m_marked && !SetFileInformationByHandle(m_handle, FileDispositionInfo, &disposition, sizeof(disposition)))
        {
            m_error = GetLastError();
            return false; // Keep the exact original handle for a retry.
        }
        m_marked = true; // Mark accepted is NOT proof of object disappearance.
        if (!CloseHandle(m_handle)) { m_error = GetLastError(); return false; }
        m_handle = INVALID_HANDLE_VALUE;
        m_error = ERROR_SUCCESS;
        return true;
    }
private:
    const QUuid m_registration;
    HANDLE m_handle = INVALID_HANDLE_VALUE;
    DWORD m_error = ERROR_SUCCESS;
    bool m_marked = false;
    bool m_creationAttempted = false;
    bool m_creationFailed = false;
    DWORD m_creationError = ERROR_SUCCESS;
    WriteState m_writeState = WriteState::NotAttempted;
};
