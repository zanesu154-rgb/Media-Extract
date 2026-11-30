#include "DownloadRequestCapture.h"
namespace YtDlpAdapter
{
    std::optional<DownloadRequests::DownloadRequest> captureDownloadRequest(
        const DownloadOptions& options, std::optional<quint64> importedCookieRevision)
    {
        using namespace DownloadRequests;
        if (!options.cookieFile.isEmpty()) return std::nullopt;
        CommonOptions common;
        common.outputDirectory = options.outputDirectory;
        common.container = options.container;
        switch (options.mode)
        {
        case DownloadMode::VideoAndAudio: common.mode = Mode::VideoAndAudio; break;
        case DownloadMode::VideoOnly: common.mode = Mode::VideoOnly; break;
        case DownloadMode::AudioOnly: common.mode = Mode::AudioOnly; break;
        default: return std::nullopt;
        }
        common.mergeAudioVideo = options.mergeAudioVideo;
        common.overwriteExisting = options.overwriteExisting;
        common.restrictFilenames = options.restrictFilenames;
        common.keepIntermediateFiles = options.keepIntermediateFiles;
        common.writeSubtitles = options.writeSubtitles;
        common.writeAutoSubtitles = options.writeAutoSubtitles;
        common.excludeLiveChat = options.excludeLiveChat;
        common.subtitleLanguages = options.subtitleLanguages;
        common.cookieBrowser = options.cookieBrowser;
        common.embedThumbnail = options.embedThumbnail;
        common.embedMetadata = options.embedMetadata;
        common.allowPlaylist = options.allowPlaylist;
        common.playlistLimit = options.playlistLimit;
        if (!options.formatExpression.isEmpty())
        {
            if (importedCookieRevision || !options.formatId.isEmpty() || !options.audioFormatId.isEmpty() ||
                options.streamEvidence != VideoAudioSelector::StreamEvidence::Unspecified)
                return std::nullopt;
            return DownloadRequest::create(options.url, common, AutomaticSelection{options.formatExpression});
        }
        return DownloadRequest::create(options.url, common,
            ExactSelection{options.url, options.formatId, options.audioFormatId, options.streamEvidence,
                           importedCookieRevision});
    }

    bool exactCookieContextMatches(const DownloadRequests::DownloadRequest& request,
                                  quint64 currentRevision, bool hasImportedCookie)
    {
        const auto selection = request.selection();
        const auto* exact = std::get_if<DownloadRequests::ExactSelection>(&selection);
        return !exact || !exact->importedCookieRevision ||
               (hasImportedCookie && *exact->importedCookieRevision == currentRevision);
    }
}
