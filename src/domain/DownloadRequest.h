#pragma once

#include "VideoAudioSelector.h"
#include <QString>
#include <optional>
#include <variant>

namespace DownloadRequests
{
    enum class Mode { VideoAndAudio, VideoOnly, AudioOnly };

    // Values only. No QWidget/QSettings/QProcess or engine dependency.
    // Defaults mirror current DownloadOptions, but this type is not wired to it.
    struct CommonOptions
    {
        QString outputDirectory;
        QString container = "mp4";
        Mode mode = Mode::VideoAndAudio;
        bool mergeAudioVideo = true;
        bool overwriteExisting = false;
        bool restrictFilenames = false;
        bool keepIntermediateFiles = false;
        bool writeSubtitles = false;
        bool writeAutoSubtitles = false;
        bool excludeLiveChat = false;
        QString subtitleLanguages;
        QString cookieBrowser; // Source name only, not a credential or file path.
        bool embedThumbnail = false;
        bool embedMetadata = false;
        bool allowPlaylist = false;
        int playlistLimit = 0;
        bool operator==(const CommonOptions&) const = default;
    };

    struct ExactSelection
    {
        // Caller supplies the URL whose parsed metadata owns these IDs.
        // Text comparison only: no URL canonicalization or proof of provenance.
        QString sourceUrl;
        QString formatId;
        QString audioFormatId;
        VideoAudioSelector::StreamEvidence streamEvidence =
            VideoAudioSelector::StreamEvidence::Unspecified;
        // Session-local revision, not a credential, path, or authorization grant.
        std::optional<quint64> importedCookieRevision;
        bool operator==(const ExactSelection&) const = default;
    };

    struct AutomaticSelection
    {
        QString expression;
        bool operator==(const AutomaticSelection&) const = default;
    };

    using FormatSelection = std::variant<ExactSelection, AutomaticSelection>;

    // Private snapshot, no setters; returned values are detached copies on write.
    // URL and directory may be sensitive: no automatic logging/serialization.
    // No Cookie file path, raw Cookie data, execution token or lifecycle state.
    class DownloadRequest final
    {
    public:
        // Rejects empty URL, owner mismatch and missing format selector only.
        // Not a full engine/environment/language/expression validator. No I/O.
        static std::optional<DownloadRequest> create(
            QString url, CommonOptions options, FormatSelection selection);

        QString url() const;
        CommonOptions options() const;
        FormatSelection selection() const;

    private:
        DownloadRequest(QString url, CommonOptions options, FormatSelection selection);
        QString m_url;
        CommonOptions m_options;
        FormatSelection m_selection;
    };
}
