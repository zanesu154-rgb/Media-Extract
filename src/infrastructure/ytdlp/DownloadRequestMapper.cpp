#include "DownloadRequestMapper.h"

#include <stdexcept>

namespace YtDlpAdapter
{
    DownloadOptions toDownloadOptions(const DownloadRequests::DownloadRequest& request)
    {
        const auto common = request.options();
        DownloadOptions result;
        result.url = request.url();
        result.outputDirectory = common.outputDirectory;
        result.container = common.container;
        switch (common.mode)
        {
        case DownloadRequests::Mode::VideoAndAudio:
            result.mode = DownloadMode::VideoAndAudio;
            break;
        case DownloadRequests::Mode::VideoOnly:
            result.mode = DownloadMode::VideoOnly;
            break;
        case DownloadRequests::Mode::AudioOnly:
            result.mode = DownloadMode::AudioOnly;
            break;
        default:
            // Never silently map a corrupt/new unsupported enum to a mode.
            throw std::invalid_argument("Unsupported download request mode");
        }
        result.mergeAudioVideo = common.mergeAudioVideo;
        result.overwriteExisting = common.overwriteExisting;
        result.restrictFilenames = common.restrictFilenames;
        result.keepIntermediateFiles = common.keepIntermediateFiles;
        result.writeSubtitles = common.writeSubtitles;
        result.writeAutoSubtitles = common.writeAutoSubtitles;
        result.excludeLiveChat = common.excludeLiveChat;
        result.subtitleLanguages = common.subtitleLanguages;
        result.cookieBrowser = common.cookieBrowser;
        result.embedThumbnail = common.embedThumbnail;
        result.embedMetadata = common.embedMetadata;
        result.allowPlaylist = common.allowPlaylist;
        result.playlistLimit = common.playlistLimit;

        const auto selection = request.selection();
        if (const auto* exact = std::get_if<DownloadRequests::ExactSelection>(&selection))
        {
            result.formatId = exact->formatId;
            result.audioFormatId = exact->audioFormatId;
            result.streamEvidence = exact->streamEvidence;
        }
        else
        {
            result.formatExpression = std::get<DownloadRequests::AutomaticSelection>(selection).expression;
        }
        return result;
    }
}
