#pragma once

#if defined(Q_OS_WIN) && (!defined(NDEBUG) || defined(R08_RELEASE_CANDIDATE))
#include <QDir>
#include <QFileInfo>
#include <QMetaType>
#include <QRegularExpression>
#include <QStringList>
#include "OfflinePlaylistEngineGate.h"
#include <Windows.h>
#include <algorithm>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

namespace YtDlpAdapter
{
    // Only for staged Debug modes. Fail closed if the extractor ID would need
    // filename sanitization: title may be sanitized by yt-dlp, identity must not be guessed.
    inline bool matchesPlaylistPublishName(const QString& name, const QString& videoId, const QString& extension)
    {
        static const QRegularExpression literalId(QStringLiteral(R"(\A[A-Za-z0-9_-]+\z)"));
        static const QRegularExpression literalExtension(QStringLiteral(R"(\A[A-Za-z0-9]{1,16}\z)"));
        static const QRegularExpression forbidden(QStringLiteral(R"([<>:"/\\|?*\x{0}-\x{1F}\x{7F}])"));
        static const QRegularExpression device(QStringLiteral(
            R"(\A(?:CON|PRN|AUX|NUL|CONIN\$|CONOUT\$|(?:COM|LPT)[0-9¹²³])\z)"),
            QRegularExpression::CaseInsensitiveOption);
        if (!literalId.match(videoId).hasMatch() || !literalExtension.match(extension).hasMatch() ||
            name.size() > 255 || forbidden.match(name).hasMatch() || isPlaylistTransferResidue(name) ||
            device.match(name.section(u'.', 0, 0).trimmed()).hasMatch()) return false;
        const auto suffix = QStringLiteral(" [%1].%2").arg(videoId, extension);
        return name.size() > suffix.size() && name.endsWith(suffix) &&
            !name.left(name.size() - suffix.size()).trimmed().isEmpty();
    }

    // Keep the admitted directories and each reported source open without delete sharing until settled.
    class OfflinePlaylistPublish final
    {
        struct Handle
        {
            HANDLE value = INVALID_HANDLE_VALUE;
            explicit Handle(HANDLE v) : value(v) {}
            Handle(Handle&& other) noexcept : value(std::exchange(other.value, INVALID_HANDLE_VALUE)) {}
            Handle(const Handle&) = delete;
            ~Handle() { if (valid()) CloseHandle(value); }
            bool valid() const { return value != INVALID_HANDLE_VALUE; }
        };

        static Handle open(const QString& path, DWORD access, DWORD share)
        {
            return Handle(CreateFileW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(path).utf16()), access, share,
                nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        }
        static bool inspect(const Handle& handle, bool directory, bool requireData = true,
            BY_HANDLE_FILE_INFORMATION* identity = nullptr)
        {
            BY_HANDLE_FILE_INFORMATION info{};
            if (!handle.valid() || GetFileType(handle.value) != FILE_TYPE_DISK ||
                !GetFileInformationByHandle(handle.value, &info) || (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
                bool(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != directory ||
                (!directory && (info.nNumberOfLinks != 1 || (requireData && !(info.nFileSizeHigh || info.nFileSizeLow)))))
                return false;
            if (identity) *identity = info;
            return true;
        }
        static Handle pinDirectory(const QString& path)
        {
            // Attribute-only opens need not participate in Windows share checks.
            return open(path, FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE);
        }
        static bool sameDirectory(const Handle& pinned, const QString& path)
        {
            BY_HANDLE_FILE_INFORMATION a{}, b{};
            return QFileInfo(path).canonicalFilePath() == path && inspect(pinned, true, false, &a) &&
                inspect(open(path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE), true, false, &b) &&
                a.dwVolumeSerialNumber == b.dwVolumeSerialNumber && a.nFileIndexHigh == b.nFileIndexHigh &&
                a.nFileIndexLow == b.nFileIndexLow;
        }
        struct Entry { QString name; Handle handle; };

    public:
        // A launcher-owned parent and its existing destination stay pinned across all links.
        class ExistingDestination final
        {
        public:
            enum class Child { Existing, Legacy, Final };
            explicit ExistingDestination(const QString& parent, Child child = Child::Existing)
                : m_parentPath(parent), m_targetPath(QDir(parent).filePath(child == Child::Final ? "final" : child == Child::Existing ? "existing" : "legacy")),
                  m_parent(pinDirectory(parent)), m_target(pinDirectory(m_targetPath)) {}
            bool valid() const
            {
                return !m_parentPath.isEmpty() && QFileInfo(m_targetPath).canonicalPath() == m_parentPath &&
                    sameDirectory(m_parent, m_parentPath) && sameDirectory(m_target, m_targetPath);
            }
            const QString& parentPath() const { return m_parentPath; }
            const QString& targetPath() const { return m_targetPath; }
        private:
            QString m_parentPath, m_targetPath;
            Handle m_parent, m_target;
        };
        using ExistingDestinationLease = std::shared_ptr<const ExistingDestination>;

        struct Result
        {
            int published = 0, skipped = 0, retained = 0;
            int blockedPosition = 0;
            unsigned long systemError = 0;
            QString lastPublished;
        };

        OfflinePlaylistPublish(const QString& root, const QString& stage, const QString& target,
            ExistingDestinationLease existing = {})
            : m_root(pinDirectory(root)), m_stage(pinDirectory(stage)), m_target(pinDirectory(target)),
              m_rootPath(root), m_stagePath(stage), m_targetPath(target), m_existing(existing)
        {
            m_valid = !root.isEmpty() && stage != target && QFileInfo(stage).canonicalPath() == root &&
                (m_existing ? target == m_existing->targetPath() && (root == m_existing->parentPath() ||
                    QFileInfo(root).canonicalPath() == m_existing->parentPath())
                            : QFileInfo(target).canonicalPath() == root) && directoriesMatch();
        }
        bool valid() const { return m_valid && directoriesMatch(); }
        bool record(const QString& path, int position, const QString& videoId = {}, const QString& extension = {})
        {
            const QFileInfo file(path);
            const auto name = file.fileName();
            const bool validName = videoId.isEmpty() && extension.isEmpty()
                ? name == QStringLiteral("项-%1.mp4").arg(position)
                : matchesPlaylistPublishName(name, videoId, extension);
            if (m_settled || !valid() || !file.isAbsolute() || file.path() != m_stagePath ||
                position != int(m_entries.size()) + 1 || !validName) return false;
            auto handle = open(path, DELETE | FILE_READ_ATTRIBUTES, FILE_SHARE_READ);
            if (!inspect(handle, false)) return false;
            m_entries.push_back({name, std::move(handle)});
            return true;
        }
        Result settle(bool allowPublish)
        {
            Result result;
            if (m_settled) return result;
            m_settled = true;
            for (size_t i = 0; i < m_entries.size(); ++i)
            {
                const auto& entry = m_entries[i];
                if (!allowPublish || result.blockedPosition) { ++result.retained; continue; }
                if (!valid())
                {
                    result.blockedPosition = static_cast<int>(i + 1);
                    result.systemError = ERROR_INVALID_HANDLE;
                    ++result.retained;
                    continue;
                }
                const auto path = QDir(m_targetPath).filePath(entry.name);
                const auto native = QDir::toNativeSeparators(path);
                const auto bytes = static_cast<DWORD>(native.size() * sizeof(wchar_t));
                // Allocate aligned storage. Do not set ReplaceIfExists or fall
                // back to a copy/delete operation on failure.
                const auto size = std::max<size_t>(sizeof(FILE_RENAME_INFO),
                    offsetof(FILE_RENAME_INFO, FileName) + bytes + sizeof(wchar_t));
                std::vector<std::max_align_t> buffer((size + sizeof(std::max_align_t) - 1) / sizeof(std::max_align_t));
                auto* request = reinterpret_cast<FILE_RENAME_INFO*>(buffer.data());
                request->ReplaceIfExists = FALSE;
                request->RootDirectory = nullptr;
                request->FileNameLength = bytes;
                std::copy_n(reinterpret_cast<const wchar_t*>(native.utf16()), native.size(), request->FileName);
                if (SetFileInformationByHandle(entry.handle.value, FileRenameInfo, request, static_cast<DWORD>(size)))
                {
                    ++result.published;
                    result.lastPublished = path;
                    continue;
                }
                const DWORD error = GetLastError();
                if ((error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS) &&
                    inspect(open(path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE), false, false))
                    ++result.skipped;
                else
                {
                    result.blockedPosition = static_cast<int>(i + 1);
                    result.systemError = error;
                }
                ++result.retained;
            }
            m_entries.clear();
            return result;
        }
        const QString& stagePath() const { return m_stagePath; }
        const QString& targetPath() const { return m_targetPath; }

    private:
        bool directoriesMatch() const
        {
            return (!m_existing || m_existing->valid()) && sameDirectory(m_root, m_rootPath) &&
                sameDirectory(m_stage, m_stagePath) && sameDirectory(m_target, m_targetPath);
        }
        Handle m_root, m_stage, m_target;
        QString m_rootPath, m_stagePath, m_targetPath;
        ExistingDestinationLease m_existing;
        bool m_valid = false, m_settled = false;
        std::vector<Entry> m_entries;
    };
}
Q_DECLARE_METATYPE(YtDlpAdapter::OfflinePlaylistPublish::ExistingDestinationLease)
#endif
