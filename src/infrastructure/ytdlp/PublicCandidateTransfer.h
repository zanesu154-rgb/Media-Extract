#pragma once

#include "PublicPlaylistExpansion.h"
#include "OfflinePlaylistEngineGate.h"
#include "../../application/PlaylistCandidatePreview.h"
#include <QCoreApplication>

namespace PublicCandidateTransfer
{
    inline constexpr auto markerName = "public-candidate.permission";
    inline constexpr auto completion = "after_move:R08-FILE %(.{id,extractor_key,ext,filepath})j";
    inline bool localProgram(const QString& directory, const QString& program, bool requireMarker = true)
    {
        const QFileInfo root(directory), tool(program), marker(QDir(directory).filePath(markerName));
        return root.isDir() && !root.isSymLink() && !root.isJunction() && root.canonicalFilePath() == root.absoluteFilePath() &&
            tool.absoluteFilePath() == QDir(root.absoluteFilePath()).filePath("yt-dlp.exe") &&
            tool.isFile() && tool.isExecutable() && !tool.isSymLink() && tool.canonicalFilePath() == tool.absoluteFilePath() &&
            (!requireMarker || (marker.isFile() && !marker.isSymLink() && marker.canonicalFilePath() == marker.absoluteFilePath()));
    }

    inline bool programReady(const QString& program)
    {
#ifdef R08_HOME_EXPANSION_TEST_DRIVER
        const QFileInfo tool(program);
        return tool.fileName() == "r08_offline_expansion_fixture.exe" && tool.isAbsolute() &&
            tool.isFile() && tool.isExecutable() && !tool.isSymLink();
#else
        const QDir app(QCoreApplication::applicationDirPath());
        if (QCoreApplication::arguments().size() == 1) return localProgram(app.absolutePath(), program, false);
        return localProgram(app.absolutePath(), program) || localProgram(app.filePath("public-tool"), program);
#endif
    }

    inline bool separatedOutput(const QString& root, const QString& ordinaryOutput)
    {
        const QFileInfo ordinary(ordinaryOutput);
        const auto path = ordinary.canonicalFilePath();
        if (root.isEmpty() || path.isEmpty() || !ordinary.isDir() ||
            !YtDlpAdapter::scanPlaylistOutput(root, root)) return false;
        const auto prefix = [](const QString& p) { return p.endsWith(u'/') ? p : p + u'/'; };
        return root.compare(path, Qt::CaseInsensitive) != 0 &&
            !root.startsWith(prefix(path), Qt::CaseInsensitive) && !path.startsWith(prefix(root), Qt::CaseInsensitive);
    }

    inline bool validBatch(const QList<PlaylistCandidatePreview::Candidate>& candidates)
    {
        if (candidates.isEmpty() || candidates.size() > 2) return false;
        QList<OfflinePlaylistExpansion::Occurrence> snapshot;
        const auto parent = candidates.first().source.parentUrl;
        for (const auto& candidate : candidates)
        {
            if (candidate.source.parentUrl != parent || candidate.source.entry.sourcePosition > PublicPlaylistExpansion::maxPosition)
                return false;
            snapshot.append(candidate.source);
        }
        const auto checked = PlaylistCandidatePreview::fromConfirmed(snapshot);
        if (!checked) return false;
        for (qsizetype i = 0; i < checked->size(); ++i)
            if (checked->at(i).videoUrl != candidates.at(i).videoUrl) return false;
        return true;
    }

    inline QStringList arguments(const PlaylistCandidatePreview::Candidate& candidate, const QString& stage)
    {
        // One canonical video URL and one direct HTTPS MP4 stream (no merge or external downloader).
        return {"--ignore-config", "--no-plugin-dirs", "--no-cache-dir", "--no-cookies", "--no-cookies-from-browser",
            "--no-js-runtimes", "--no-remote-components", "--no-mark-watched", "--proxy", QString{},
            "--encoding", "utf-8", "--use-extractors", "^BiliBili$", "--no-playlist", "--playlist-items", "1",
            "--match-filters", QStringLiteral("id = %1 & !is_live & !playlist_id").arg(candidate.source.entry.video.id),
            "--abort-on-error", "--no-continue", "--no-overwrites", "--no-mtime", "--fixup", "never",
            "--socket-timeout", "10", "--retries", "0", "--extractor-retries", "0",
            "--no-progress", "--no-simulate", "--print", completion,
            "-P", stage, "-o", YtDlpAdapter::PlaylistTitleTemplate,
            "-f", "bestvideo[protocol=https][ext=mp4][height<=480]/best[protocol=https][ext=mp4][height<=480]",
            "--", candidate.videoUrl};
    }

    inline QString verifiedFile(const QByteArray& output, const QString& id)
    {
        const auto frame = output.trimmed();
        if (!frame.startsWith("R08-FILE ") || frame.contains('\n')) return {};
        const auto document = QJsonDocument::fromJson(frame.sliced(9));
        if (!document.isObject()) return {};
        const auto object = document.object();
        if (object.value("id").toString() != id || object.value("extractor_key").toString() != "BiliBili" ||
            object.value("ext").toString() != "mp4") return {};
        return QDir::fromNativeSeparators(object.value("filepath").toString());
    }
}
