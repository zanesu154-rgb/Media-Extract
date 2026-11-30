#include "../src/infrastructure/ytdlp/DownloadRequestMapper.h"
#include <iostream>
#include <stdexcept>

using namespace DownloadRequests;
using Evidence = VideoAudioSelector::StreamEvidence;

namespace
{
    int checks = 0;
    int failures = 0;
    void check(bool condition, const char* name)
    {
        ++checks;
        if (!condition) { ++failures; std::cout << "FAIL: " << name << '\n'; }
    }

    void checkCommon(const DownloadOptions& actual, const CommonOptions& expected, const QString& url)
    {
        check(actual.url == url, "URL verbatim");
        check(actual.outputDirectory == expected.outputDirectory, "directory");
        check(actual.container == expected.container, "container");
        const auto mode = expected.mode == Mode::AudioOnly ? DownloadMode::AudioOnly :
            expected.mode == Mode::VideoOnly ? DownloadMode::VideoOnly : DownloadMode::VideoAndAudio;
        check(actual.mode == mode, "explicit mode mapping");
        check(actual.mergeAudioVideo == expected.mergeAudioVideo, "merge");
        check(actual.overwriteExisting == expected.overwriteExisting, "overwrite");
        check(actual.restrictFilenames == expected.restrictFilenames, "restrict filenames");
        check(actual.keepIntermediateFiles == expected.keepIntermediateFiles, "keep intermediates");
        check(actual.writeSubtitles == expected.writeSubtitles, "subtitles");
        check(actual.writeAutoSubtitles == expected.writeAutoSubtitles, "auto subtitles");
        check(actual.excludeLiveChat == expected.excludeLiveChat, "live chat");
        check(actual.subtitleLanguages == expected.subtitleLanguages, "languages");
        check(actual.cookieBrowser == expected.cookieBrowser, "browser source only");
        check(actual.cookieFile.isEmpty(), "no credential file binding");
        check(actual.embedThumbnail == expected.embedThumbnail, "thumbnail");
        check(actual.embedMetadata == expected.embedMetadata, "metadata");
        check(actual.allowPlaylist == expected.allowPlaylist, "playlist");
        check(actual.playlistLimit == expected.playlistLimit, "playlist limit");
    }
}

int main() try
{
    const QString url = " https://example.invalid/video?token=FICTIONAL_ONLY ";
    CommonOptions custom;
    custom.outputDirectory = QString::fromUtf8("D:/测试 directory");
    custom.container = "mkv";
    custom.mergeAudioVideo = false;
    custom.overwriteExisting = true;
    custom.restrictFilenames = true;
    custom.keepIntermediateFiles = true;
    custom.writeSubtitles = true;
    custom.writeAutoSubtitles = true;
    custom.excludeLiveChat = true;
    custom.subtitleLanguages = " zh.*,en.* ";
    custom.cookieBrowser = "firefox";
    custom.embedThumbnail = true;
    custom.embedMetadata = true;
    custom.allowPlaylist = true;
    custom.playlistLimit = 7;

    for (const auto mode : {Mode::VideoAndAudio, Mode::VideoOnly, Mode::AudioOnly})
    {
        for (const bool customized : {false, true})
        {
            auto common = customized ? custom : CommonOptions{};
            common.mode = mode;
            for (const auto evidence : {Evidence::Unspecified, Evidence::Muxed,
                                       Evidence::VideoOnly, Evidence::UnknownConfirmed})
            {
                const auto request = DownloadRequest::create(url, common,
                    ExactSelection{url, " 137 ", "140", evidence}).value();
                auto mapped = YtDlpAdapter::toDownloadOptions(request);
                checkCommon(mapped, common, url);
                check(mapped.formatId == " 137 " && mapped.audioFormatId == "140",
                      "exact IDs unchanged");
                check(mapped.streamEvidence == evidence && mapped.formatExpression.isEmpty(),
                      "exact evidence retained and expression absent");
                // Mutation of execution values must not leak back or into next mapping.
                mapped.cookieFile = "fictional-not-created.cookies";
                mapped.formatExpression = "stale";
                mapped.formatId.clear();
                mapped.outputDirectory.clear();
                const auto fresh = YtDlpAdapter::toDownloadOptions(request);
                check(fresh.cookieFile.isEmpty() && fresh.formatExpression.isEmpty() &&
                      fresh.formatId == " 137 " && fresh.outputDirectory == common.outputDirectory,
                      "fresh mapping has no stale values or request mutation");
            }
            const auto request = DownloadRequest::create(url, common,
                AutomaticSelection{" bestvideo[height<=1080]+bestaudio/best "}).value();
            const auto mapped = YtDlpAdapter::toDownloadOptions(request);
            checkCommon(mapped, common, url);
            check(mapped.formatExpression == " bestvideo[height<=1080]+bestaudio/best ",
                  "automatic expression unchanged");
            check(mapped.formatId.isEmpty() && mapped.audioFormatId.isEmpty() &&
                  mapped.streamEvidence == Evidence::Unspecified, "automatic has no exact residue");
        }
    }
    CommonOptions audio;
    audio.mode = Mode::AudioOnly;
    const auto audioRequest = DownloadRequest::create(url, audio,
        ExactSelection{url, "", "audio-only-id", Evidence::Unspecified}).value();
    const auto audioMapped = YtDlpAdapter::toDownloadOptions(audioRequest);
    check(audioMapped.formatId.isEmpty() && audioMapped.audioFormatId == "audio-only-id" &&
          audioMapped.mode == DownloadMode::AudioOnly, "audio-only exact selection supported");

    // Mapping must not impersonate existing validation or normalize invalid input.
    auto invalid = custom;
    invalid.subtitleLanguages = "en;test";
    invalid.playlistLimit = -1;
    invalid.allowPlaylist = false;
    invalid.cookieBrowser = "unknown-source";
    const auto invalidRequest = DownloadRequest::create(url, invalid, AutomaticSelection{"best"}).value();
    checkCommon(YtDlpAdapter::toDownloadOptions(invalidRequest), invalid, url);

    invalid.mode = static_cast<Mode>(999);
    const auto invalidMode = DownloadRequest::create(url, invalid, AutomaticSelection{"best"}).value();
    bool rejected = false;
    try { (void)YtDlpAdapter::toDownloadOptions(invalidMode); }
    catch (const std::invalid_argument&) { rejected = true; }
    check(rejected, "unsupported mode cannot silently fall back");

    std::cout << "DownloadRequestMapper: " << checks << " checks, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}
catch (const std::exception& error)
{
    std::cout << "FAIL: unexpected exception: " << error.what() << '\n';
    return 1;
}
