#include "../src/infrastructure/ytdlp/DownloadRequestCapture.h"
#include <iostream>
using namespace YtDlpAdapter;
int main() try
{
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* text)
    { ++checks; if (!ok) { ++failures; std::cout << "FAIL: " << text << '\n'; } };
    for (auto mode : {DownloadMode::VideoAndAudio, DownloadMode::VideoOnly, DownloadMode::AudioOnly})
    for (bool automatic : {false, true})
    for (bool flag : {false, true})
    {
        DownloadOptions in;
        in.url = " https://example.invalid/fictional "; in.outputDirectory = " D:/fictional path ";
        in.container = "mkv"; in.mode = mode;
        in.mergeAudioVideo = in.overwriteExisting = in.restrictFilenames = in.keepIntermediateFiles = flag;
        in.writeSubtitles = in.writeAutoSubtitles = in.excludeLiveChat = flag;
        in.embedThumbnail = in.embedMetadata = in.allowPlaylist = flag;
        in.subtitleLanguages = "zh.*,en.*"; in.cookieBrowser = "firefox"; in.playlistLimit = 17;
        if (automatic) in.formatExpression = "bestvideo+bestaudio/best";
        else
        {
            if (mode != DownloadMode::AudioOnly) in.formatId = "fictional-video";
            in.audioFormatId = "fictional-audio";
            in.streamEvidence = VideoAudioSelector::StreamEvidence::VideoOnly;
        }
        const auto request = captureDownloadRequest(in);
        check(request.has_value(), "capture all modes/selectors/flags");
        const auto out = toDownloadOptions(request.value());
        check(out.url == in.url && out.outputDirectory == in.outputDirectory && out.container == in.container &&
              out.mode == in.mode, "identity mode and paths preserved verbatim");
        check(out.formatExpression == in.formatExpression && out.formatId == in.formatId &&
              out.audioFormatId == in.audioFormatId && out.streamEvidence == in.streamEvidence, "selector mutually exclusive roundtrip");
        check(out.mergeAudioVideo == flag && out.overwriteExisting == flag && out.restrictFilenames == flag &&
              out.keepIntermediateFiles == flag && out.writeSubtitles == flag && out.writeAutoSubtitles == flag &&
              out.excludeLiveChat == flag && out.embedThumbnail == flag && out.embedMetadata == flag &&
              out.allowPlaylist == flag, "all boolean fields roundtrip");
        check(out.subtitleLanguages == in.subtitleLanguages && out.cookieBrowser == in.cookieBrowser &&
              out.playlistLimit == 17 && out.cookieFile.isEmpty(), "language source limit preserved no credential file");
        in.url = "changed"; in.subtitleLanguages = "changed";
        check(request->url() == out.url && request->options().subtitleLanguages == out.subtitleLanguages, "snapshot detached from options mutation");
    }
    DownloadOptions invalid;
    invalid.url = "https://example.invalid/test"; invalid.formatId = "id";
    invalid.cookieFile = "fictional-secret-path";
    check(!captureDownloadRequest(invalid), "prebound credential file rejected");
    invalid.cookieFile.clear(); invalid.formatExpression = "best";
    check(!captureDownloadRequest(invalid), "mixed selectors rejected");
    invalid.formatId.clear(); invalid.audioFormatId = "audio-id";
    check(!captureDownloadRequest(invalid), "automatic plus audio ID rejected");
    invalid.audioFormatId.clear(); invalid.streamEvidence = VideoAudioSelector::StreamEvidence::Muxed;
    check(!captureDownloadRequest(invalid), "automatic evidence loss rejected");
    invalid.streamEvidence = VideoAudioSelector::StreamEvidence::Unspecified;
    invalid.mode = static_cast<DownloadMode>(999);
    check(!captureDownloadRequest(invalid), "unknown engine mode rejected");
    invalid.mode = DownloadMode::VideoAndAudio; invalid.url.clear();
    check(!captureDownloadRequest(invalid), "empty URL rejected");
    invalid.url = "https://example.invalid/test"; invalid.formatExpression.clear();
    check(!captureDownloadRequest(invalid), "missing selector rejected");
    DownloadOptions exact;
    exact.url = "https://example.invalid/authenticated";
    exact.formatId = "42";
    exact.cookieBrowser = "firefox";
    const auto bound = captureDownloadRequest(exact, 0);
    check(bound && exactCookieContextMatches(*bound, 0, true), "initial imported revision zero is valid");
    check(bound && !exactCookieContextMatches(*bound, 1, true), "reimport invalidates staged exact request");
    check(bound && !exactCookieContextMatches(*bound, 0, false), "missing import rejects without browser fallback");
    const auto ordinary = captureDownloadRequest(exact);
    check(ordinary && exactCookieContextMatches(*ordinary, 9, false), "ordinary exact behavior unchanged");
    exact.formatId.clear();
    exact.formatExpression = "best";
    check(!captureDownloadRequest(exact, 0), "automatic request cannot inherit exact auth binding");
    const auto automatic = captureDownloadRequest(exact);
    check(automatic && exactCookieContextMatches(*automatic, 9, false), "automatic rule unaffected");
    std::cout << "DownloadRequestCapture: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
catch (const std::exception& error) { std::cout << "FAIL: " << error.what() << '\n'; return 1; }
