#pragma once

#include <QDir>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QUuid>
#include <limits>
#include "../application/RecentBatchResult.h"
#include "ytdlp/CrossBatchArchive.h"
#include "ytdlp/DownloadOutputDirectory.h"

namespace BatchHistory
{
    inline constexpr int MaxRecords = 20;
    inline constexpr qint64 MaxBytes = 8192;

    inline constexpr int MaxDetailRows = 128;
    inline constexpr qint64 MaxDetailBytes = 65536;
    inline constexpr qint64 MaxArchiveBytes = 524288;
    struct Entry
    {
        int succeeded;
        int failed;
        QList<RecentBatchResult::Row> rows;
        QList<CrossBatchArchive::Record> archive;
    };

    inline bool validArchive(const Entry& entry)
    {
        if (entry.archive.size() > CrossBatchArchive::MaxRecordsPerBatch || entry.archive.size() > entry.succeeded) return false;
        QSet<QString> seen;
        for (const auto& record : entry.archive)
        {
            if (!CrossBatchArchive::valid(record) || seen.contains(record.scope + record.media)) return false;
            seen.insert(record.scope + record.media);
        }
        return true;
    }

    inline bool validRows(const Entry& entry)
    {
        if (entry.rows.isEmpty()) return true;
        if (entry.rows.size() > MaxDetailRows || entry.rows.size() != qint64(entry.succeeded) + entry.failed) return false;
        int successes = 0;
        for (const auto& row : entry.rows)
        {
            using Outcome = BatchDownloadQueue::Outcome;
            if (row.outcome != Outcome::Succeeded && row.outcome != Outcome::Failed) return false;
            if (row.outcome == Outcome::Succeeded) ++successes;
            if (row.reports && (*row.reports < 0 || *row.reports > 64 || row.present < 0 || row.present > 64 ||
                row.notFound < 0 || row.notFound > 64 || row.notChecked < 0 || row.notChecked > 64 ||
                row.present + row.notFound + row.notChecked != *row.reports)) return false;
            if (!row.reports && (row.truncated || row.present || row.notFound || row.notChecked)) return false;
        }
        return successes == entry.succeeded;
    }
    enum class Status { Ok, Invalid, Unsupported, IoError, Busy, Changed };
    struct ReadResult { Status status; QList<Entry> entries; QByteArray revision; int version = 1; };
    struct PreviewResult { ReadResult write; std::optional<qsizetype> matches; };

    inline bool valid(Entry e)
    {
        const auto total = qint64(e.succeeded) + e.failed;
        return e.succeeded >= 0 && e.failed >= 0 && total > 0 && total <= std::numeric_limits<int>::max();
    }

    inline bool ordinaryDirectory(const QString& path)
    {
        const QFileInfo dir(path);
        return QDir::isAbsolutePath(path) && dir.isDir() && !dir.isSymLink() && !dir.isJunction() &&
            dir.canonicalFilePath() == QDir::cleanPath(path);
    }

    inline QString regularDebugDirectory(const QString& localData)
    {
        return ordinaryDirectory(localData)
            ? QDir(localData).filePath("MediaDownloader-x64-debug-batch-history") : QString{};
    }

    inline bool absent(const QFileInfo& info)
    { return !info.exists() && !info.isSymLink() && !info.isJunction(); }

    inline bool decodeRows(const QJsonValue& value, Entry& entry)
    {
        if (!value.isArray()) return false;
        const auto rows = value.toArray();
        if (rows.isEmpty() || rows.size() > MaxDetailRows) return false;
        for (const auto item : rows)
        {
            const auto fields = item.toArray();
            if (fields.size() != 6 || !fields.at(5).isBool()) return false;
            const int outcome = fields.at(0).toInt(-1);
            const int reports = fields.at(1).toInt(-2);
            const int present = fields.at(2).toInt(-1);
            const int notFound = fields.at(3).toInt(-1);
            const int notChecked = fields.at(4).toInt(-1);
            if ((outcome != 0 && outcome != 1) || reports < -1 ||
                present < 0 || notFound < 0 || notChecked < 0) return false;
            using Outcome = BatchDownloadQueue::Outcome;
            entry.rows.append({outcome == 1 ? Outcome::Succeeded : Outcome::Failed,
                reports < 0 ? std::nullopt : std::optional<qsizetype>(reports),
                fields.at(5).toBool(), present, notFound, notChecked});
        }
        return validRows(entry);
    }

    inline bool decodeArchive(const QJsonValue& value, Entry& entry, int version = 4)
    {
        const auto records = value.toArray();
        if (records.isEmpty() || records.size() > CrossBatchArchive::MaxRecordsPerBatch) return false;
        for (const auto item : records)
        {
            const auto fields = item.toArray();
            if (fields.size() != 4 && (version < 5 || fields.size() != 5 ||
                !CrossBatchArchive::isDigest(fields[4].toString()))) return false;
            entry.archive.append({fields[0].toString(), fields[1].toString(), fields[2].toString(), fields[3].toString(),
                fields.size() == 5 ? fields[4].toString() : QString{}});
        }
        return validArchive(entry);
    }

    inline ReadResult read(const QString& directory)
    {
        if (!ordinaryDirectory(directory))
        {
            const QFileInfo info(directory);
            return {!directory.isEmpty() && absent(info) && ordinaryDirectory(info.absolutePath()) &&
                QFileInfo(info.absolutePath()).isReadable() ? Status::Ok : Status::IoError, {}};
        }
        const auto path = QDir(directory).filePath("batch-history.json");
        const QFileInfo info(path);
        if (info.isSymLink() || info.isJunction()) return {Status::Invalid, {}};
        if (!info.exists()) return {QFileInfo(directory).isReadable() ? Status::Ok : Status::IoError, {}};
        if (!info.isFile() || info.size() > MaxArchiveBytes) return {Status::Invalid, {}};
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) return {Status::IoError, {}};
        const auto bytes = file.read(MaxArchiveBytes + 1);
        if (file.error() != QFileDevice::NoError) return {Status::IoError, {}};
        const auto data = QJsonDocument::fromJson(bytes);
        if (bytes.size() > MaxArchiveBytes || !data.isObject()) return {Status::Invalid, {}};
        const auto root = data.object();
        const int version = root.value("version").toInt(-1);
        if (version > 5) return {Status::Unsupported, {}};
        if (version < 1 || (version == 1 && bytes.size() > MaxBytes) ||
            (version < 4 && bytes.size() > MaxDetailBytes) ||
            root.size() != (version >= 3 ? 3 : 2) || !root.value("batches").isArray() ||
            (version >= 3 && QUuid(root.value("revision").toString()).isNull())) return {Status::Invalid, {}};
        const auto batches = root.value("batches").toArray();
        if (batches.size() > MaxRecords) return {Status::Invalid, {}};
        QList<Entry> entries;
        for (const auto value : batches)
        {
            const auto row = value.toObject();
            Entry e{row.value("succeeded").toInt(-1), row.value("failed").toInt(-1), {}};
            if (!valid(e) || row.size() != 2 + int(row.contains("details")) + int(row.contains("archive")) ||
                (row.contains("details") && (version < 2 || !decodeRows(row.value("details"), e))) ||
                (row.contains("archive") && (version < 4 || !decodeArchive(row.value("archive"), e, version))))
                return {Status::Invalid, {}};
            entries.append(e);
        }
        return {Status::Ok, entries, QCryptographicHash::hash(bytes, QCryptographicHash::Sha256), version};
    }

    enum class ArchiveLookup { Match, HistoryUnavailable, ScopeNotRecorded, MediaNotRecorded, FileUnverified };

    // A read-only snapshot; a match does not certify the requested output format.
    inline ArchiveLookup lookupArchive(const QString& historyDirectory, const QString& outputDirectory,
        const YtDlpAdapter::PlaylistVideoKey& key, QString* recordedRequest = nullptr)
    {
        if (recordedRequest) recordedRequest->clear();
        const auto history = read(historyDirectory);
        if (history.status != Status::Ok) return ArchiveLookup::HistoryUnavailable;
        const auto directory = YtDlpAdapter::absoluteDownloadDirectory(outputDirectory);
        const auto scope = CrossBatchArchive::digest(directory.toUtf8());
        const auto media = CrossBatchArchive::mediaDigest(key);
        auto result = ArchiveLookup::ScopeNotRecorded;
        for (auto entry = history.entries.crbegin(); entry != history.entries.crend(); ++entry)
            for (const auto& record : entry->archive)
            {
                if (record.scope != scope) continue;
                if (result == ArchiveLookup::ScopeNotRecorded) result = ArchiveLookup::MediaNotRecorded;
                if (record.media != media) continue;
                if (CrossBatchArchive::matchesFile(record, directory))
                {
                    if (recordedRequest) *recordedRequest = record.request;
                    return ArchiveLookup::Match;
                }
                result = ArchiveLookup::FileUnverified;
            }
        return result;
    }

    template<class Change>
    inline ReadResult update(const QString& directory, int lockWaitMs, bool createDirectory, bool trackRevision, Change change)
    {
        if (directory.isEmpty()) return {Status::IoError, {}};
        const QFileInfo dir(directory);
        if (createDirectory && absent(dir) && ordinaryDirectory(dir.absolutePath()))
            QDir(dir.absolutePath()).mkdir(dir.fileName());
        if (!ordinaryDirectory(directory)) return {Status::IoError, {}};
        const auto lockPath = QDir(directory).filePath("batch-history.lock");
        const QFileInfo lockInfo(lockPath);
        if (lockInfo.isSymLink() || lockInfo.isJunction()) return {Status::IoError, {}};
        QLockFile lock(lockPath);
        if (!lock.tryLock(lockWaitMs))
            return {lock.error() == QLockFile::LockFailedError ? Status::Busy : Status::IoError, {}};
        auto current = read(directory);
        if (current.status != Status::Ok) return current;
        auto updated = current.entries;
        const auto status = change(current, updated);
        if (status != Status::Ok) return {status, current.entries};
        QJsonArray batches;
        int version = current.version >= 3 ? current.version : (trackRevision ? 3 : 1);
        for (const auto& e : updated)
        {
            QJsonObject batch{{"succeeded", e.succeeded}, {"failed", e.failed}};
            if (!e.rows.isEmpty())
            {
                if (version == 1) version = 2;
                QJsonArray details;
                for (const auto& row : e.rows)
                    details.append(QJsonArray{row.outcome == BatchDownloadQueue::Outcome::Succeeded ? 1 : 0,
                        static_cast<int>(row.reports.value_or(-1)), static_cast<int>(row.present),
                        static_cast<int>(row.notFound), static_cast<int>(row.notChecked), row.truncated});
                batch.insert("details", details);
            }
            if (!e.archive.isEmpty())
            {
                if (version < 4) version = 4;
                QJsonArray records;
                for (const auto& record : e.archive)
                {
                    QJsonArray fields{record.scope, record.media, record.name, record.stamp};
                    if (!record.request.isEmpty())
                    {
                        version = 5;
                        fields.append(record.request);
                    }
                    records.append(fields);
                }
                batch.insert("archive", records);
            }
            batches.append(batch);
        }
        QJsonObject root{{"version", version}, {"batches", batches}};
        if (version >= 3) root.insert("revision", QUuid::createUuid().toString(QUuid::WithoutBraces));
        const auto bytes = QJsonDocument(root).toJson(QJsonDocument::Compact);
        if (bytes.size() > (version >= 4 ? MaxArchiveBytes : MaxDetailBytes)) return {Status::Invalid, current.entries};
        QSaveFile file(QDir(directory).filePath("batch-history.json"));
        file.setDirectWriteFallback(false);
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
            return {Status::IoError, current.entries};
        return {Status::Ok, updated, QCryptographicHash::hash(bytes, QCryptographicHash::Sha256), version};
    }

    inline ReadResult append(const QString& directory, Entry entry, int lockWaitMs = 0, bool trackRevision = false)
    {
        if (!valid(entry) || !validRows(entry)) return {Status::Invalid, {}};
        return update(directory, lockWaitMs, true, trackRevision, [&](const ReadResult&, QList<Entry>& entries) {
            entries.append(entry);
            if (entries.size() > MaxRecords) entries.removeFirst();
            return Status::Ok;
        });
    }

    inline PreviewResult appendWithPreview(const QString& directory, Entry entry,
        const CrossBatchArchive::Batch& batch, int lockWaitMs = 0)
    {
        if (!valid(entry) || !validRows(entry) || !entry.archive.isEmpty()) return {{Status::Invalid, {}}, {}};
        std::optional<qsizetype> matches;
        auto result = update(directory, lockWaitMs, true, true, [&](const ReadResult& current, QList<Entry>& entries) {
            entry.archive = batch.current();
            if (!validArchive(entry)) return Status::Invalid;
            if (!entry.archive.isEmpty())
            {
                QList<CrossBatchArchive::Record> previous;
                for (const auto& old : current.entries) previous.append(old.archive);
                matches = batch.countMatches(entry.archive, previous);
            }
            entries.append(entry);
            if (entries.size() > MaxRecords) entries.removeFirst();
            return Status::Ok;
        });
        if (result.status != Status::Ok) matches.reset();
        return {std::move(result), matches};
    }

    inline ReadResult remove(const QString& directory, qsizetype newestFirstIndex, const QByteArray& revision, int lockWaitMs = 0)
    {
        return update(directory, lockWaitMs, false, true, [&](const ReadResult& current, QList<Entry>& entries) {
            if (revision.isEmpty() || current.revision != revision || newestFirstIndex < 0 || newestFirstIndex >= entries.size())
                return Status::Changed;
            entries.removeAt(entries.size() - 1 - newestFirstIndex);
            return Status::Ok;
        });
    }
}
