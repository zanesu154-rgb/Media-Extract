#pragma once

#include "LocalOutputObservation.h"
#include "PlaylistAttribution.h"
#include <QCryptographicHash>
#include <QHash>
#include <QSet>

namespace CrossBatchArchive
{
    inline constexpr qsizetype MaxRecordsPerBatch = 16;

    struct Record
    {
        QString scope;
        QString media;
        QString name;
        QString stamp;
        QString request;
    };

    inline QString digest(const QByteArray& input)
    {
        return QString::fromLatin1(QCryptographicHash::hash(input, QCryptographicHash::Sha256).toHex());
    }

    inline bool isDigest(const QString& value)
    {
        if (value.size() != 64) return false;
        for (const auto ch : value)
            if (!((ch >= u'0' && ch <= u'9') || (ch >= u'a' && ch <= u'f'))) return false;
        return true;
    }

    inline bool valid(const Record& record)
    {
#ifdef Q_OS_WIN
        return record.name.size() <= 255 && !record.name.contains(u'/') && !record.name.contains(u'\\') &&
            LocalOutputObservation::plainComponent(record.name) &&
            isDigest(record.scope) && isDigest(record.media) && isDigest(record.stamp) &&
            (record.request.isEmpty() || isDigest(record.request));
#else
        Q_UNUSED(record);
        return false;
#endif
    }

    inline QString fileStamp(const QString& directory, const QString& name)
    {
#ifdef Q_OS_WIN
        const auto path = QDir(directory).filePath(name);
        if (LocalOutputObservation::inspect(directory, {path}).first() != LocalOutputObservation::Status::Present)
            return {};
        const auto native = QDir::toNativeSeparators(path);
        const HANDLE handle = CreateFileW(reinterpret_cast<LPCWSTR>(native.utf16()), FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
            FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (handle == INVALID_HANDLE_VALUE) return {};
        BY_HANDLE_FILE_INFORMATION info{};
        const bool found = GetFileInformationByHandle(handle, &info);
        CloseHandle(handle);
        if (!found || !(info.nFileIndexHigh || info.nFileIndexLow) ||
            (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE)))
            return {};
        QByteArray metadata;
        for (const auto field : {info.dwVolumeSerialNumber, info.nFileIndexHigh, info.nFileIndexLow,
                info.ftCreationTime.dwHighDateTime, info.ftCreationTime.dwLowDateTime,
                info.ftLastWriteTime.dwHighDateTime, info.ftLastWriteTime.dwLowDateTime,
                info.nFileSizeHigh, info.nFileSizeLow})
            metadata += QByteArray::number(qulonglong(field)) + '/';
        return digest(metadata);
#else
        Q_UNUSED(directory);
        Q_UNUSED(name);
        return {};
#endif
    }

    inline QString mediaDigest(const YtDlpAdapter::PlaylistVideoKey& key)
    {
        return digest((key.extractor.toLower() + u'/' + key.id).toUtf8());
    }

    inline bool matchesFile(const Record& record, const QString& directory)
    {
        return valid(record) && fileStamp(directory, record.name) == record.stamp;
    }

    class Batch
    {
    public:
        void record(const YtDlpAdapter::PlaylistVideoKey& key, const QString& outputDirectory, const QString& path,
            const QString& request = {})
        {
            if (m_records.size() >= MaxRecordsPerBatch) return;
            const auto directory = QDir::fromNativeSeparators(outputDirectory);
            const auto media = mediaDigest(key);
            const auto scope = digest(directory.toUtf8());
            const auto normalizedPath = QDir::fromNativeSeparators(path);
            const auto name = normalizedPath.section(u'/', -1);
            if (m_records.contains(scope + media) || QDir(directory).filePath(name) != normalizedPath) return;
            Record record{scope, media, name, fileStamp(directory, name), request};
            if (!valid(record)) return;
            m_directories.insert(scope, directory);
            m_records.insert(scope + media, std::move(record));
        }

        QList<Record> current() const
        {
            QList<Record> records;
            for (const auto& record : m_records)
                if (matchesFile(record)) records.append(record);
            return records;
        }

        // Count each medium once even if it occurred in several older batches.
        qsizetype countMatches(const QList<Record>& current, const QList<Record>& previous) const
        {
            QSet<QString> wanted, matched;
            for (const auto& record : current) wanted.insert(record.scope + record.media);
            for (const auto& record : previous)
            {
                const auto key = record.scope + record.media;
                if (wanted.contains(key) && !matched.contains(key) && matchesFile(record)) matched.insert(key);
            }
            return matched.size();
        }

    private:
        bool matchesFile(const Record& record) const
        {
            const auto directory = m_directories.constFind(record.scope);
            return directory != m_directories.cend() && valid(record) && fileStamp(*directory, record.name) == record.stamp;
        }

        QHash<QString, QString> m_directories;
        QHash<QString, Record> m_records;
    };
}
