#include "../src/domain/DownloadRequest.h"
#include <array>
#include <iostream>

using namespace DownloadRequests;
using Evidence = VideoAudioSelector::StreamEvidence;

namespace
{
    int checks = 0;
    int failures = 0;
    void check(bool condition, const char* name)
    {
        ++checks;
        if (!condition)
        {
            ++failures;
            std::cout << "FAIL: " << name << '\n';
        }
    }
}

int main()
{
    CommonOptions defaults;
    check(defaults.outputDirectory.isEmpty() && defaults.container == "mp4" &&
          defaults.mode == Mode::VideoAndAudio, "default directory/container/mode");
    check(defaults.mergeAudioVideo && !defaults.overwriteExisting &&
          !defaults.restrictFilenames && !defaults.keepIntermediateFiles, "default file policies");
    check(!defaults.writeSubtitles && !defaults.writeAutoSubtitles &&
          !defaults.excludeLiveChat && defaults.subtitleLanguages.isEmpty(), "default subtitles");
    check(defaults.cookieBrowser.isEmpty() && !defaults.embedThumbnail &&
          !defaults.embedMetadata && !defaults.allowPlaylist && defaults.playlistLimit == 0,
          "default source/postprocessing/playlist");

    QString url = "https://example.invalid/video-a?token=FICTIONAL_ONLY";
    const QString originalUrl = url;
    CommonOptions input;
    input.outputDirectory = QString::fromUtf8("D:/测试目录/request snapshot");
    input.container = "mkv";
    input.mode = Mode::AudioOnly;
    input.mergeAudioVideo = false;
    input.overwriteExisting = true;
    input.restrictFilenames = true;
    input.keepIntermediateFiles = true;
    input.writeSubtitles = true;
    input.writeAutoSubtitles = true;
    input.excludeLiveChat = true;
    input.subtitleLanguages = "zh.*,en.*";
    input.cookieBrowser = "firefox";
    input.embedThumbnail = true;
    input.embedMetadata = true;
    input.allowPlaylist = true;
    input.playlistLimit = 7;
    const CommonOptions expected = input;
    ExactSelection exact{url, "", "140", Evidence::Unspecified};
    const ExactSelection expectedExact = exact;
    auto request = DownloadRequest::create(url, input, exact);
    check(request.has_value(), "audio-only exact request accepted");
    if (!request)
        return 1;
    check(request->url() == originalUrl && request->options() == expected &&
          std::get<ExactSelection>(request->selection()) == expectedExact,
          "all input fields captured by value");

    url[0] = QChar('X');
    input = CommonOptions{};
    exact.sourceUrl.clear();
    exact.audioFormatId = "other";
    check(request->url() == originalUrl && request->options() == expected &&
          std::get<ExactSelection>(request->selection()) == expectedExact,
          "source mutation cannot change snapshot");
    auto optionsCopy = request->options();
    optionsCopy.outputDirectory[0] = QChar('X');
    optionsCopy.cookieBrowser.clear();
    optionsCopy.playlistLimit = 999;
    auto selectionCopy = request->selection();
    std::get<ExactSelection>(selectionCopy).audioFormatId.clear();
    auto urlCopy = request->url();
    urlCopy.clear();
    check(request->url() == originalUrl && request->options() == expected &&
          std::get<ExactSelection>(request->selection()) == expectedExact,
          "getter copy mutation cannot change snapshot");
    const auto copiedRequest = *request;
    request.reset();
    check(copiedRequest.options() == expected && copiedRequest.url() == originalUrl,
          "copied snapshot survives original destruction");

    for (const auto mode : {Mode::VideoAndAudio, Mode::VideoOnly, Mode::AudioOnly})
    {
        for (const auto evidence : {Evidence::Unspecified, Evidence::Muxed,
                                   Evidence::VideoOnly, Evidence::UnknownConfirmed})
        {
            CommonOptions options;
            options.mode = mode;
            const ExactSelection selection{originalUrl, "video-id", "audio-id", evidence};
            const auto r = DownloadRequest::create(originalUrl, options, selection);
            check(r && r->options().mode == mode &&
                  std::get<ExactSelection>(r->selection()) == selection,
                  "mode and evidence preserved without selector rewriting");
        }
    }

    AutomaticSelection automatic{"bestvideo[height<=1080]+bestaudio/best"};
    const auto autoA = DownloadRequest::create(originalUrl, defaults, automatic);
    const auto autoB = DownloadRequest::create("https://example.invalid/video-b", defaults, automatic);
    check(autoA && autoB && std::holds_alternative<AutomaticSelection>(autoA->selection()) &&
          std::get<AutomaticSelection>(autoA->selection()).expression == automatic.expression &&
          autoA->selection() == autoB->selection(), "automatic rule reusable across input URLs");
    if (!autoA || !autoB)
        return 1; // Report the creation failure instead of dereferencing an empty optional.
    automatic.expression.clear();
    check(autoA && !std::get<AutomaticSelection>(autoA->selection()).expression.isEmpty(),
          "automatic expression is a snapshot");
    auto autoCopy = autoA->selection();
    std::get<AutomaticSelection>(autoCopy).expression = "changed";
    check(std::get<AutomaticSelection>(autoA->selection()).expression != "changed",
          "automatic getter copy is isolated");

    check(!DownloadRequest::create(originalUrl, defaults,
          ExactSelection{"https://example.invalid/video-b", "137", "140", Evidence::VideoOnly}),
          "exact IDs cannot be reused for a different owner URL");
    check(!DownloadRequest::create(originalUrl, defaults,
          ExactSelection{"", "137", "", Evidence::Muxed}), "empty owner rejected");
    check(!DownloadRequest::create(originalUrl, defaults,
          ExactSelection{originalUrl, " ", "\t", Evidence::Unspecified}), "missing exact IDs rejected");
    check(!DownloadRequest::create(originalUrl, defaults, AutomaticSelection{" \t"}),
          "empty automatic expression rejected");
    for (const auto empty : {QString(), QString(" \t")})
        check(!DownloadRequest::create(empty, defaults, AutomaticSelection{"best"}),
              "empty input URL rejected");
    check(!DownloadRequest::create(originalUrl + "/", defaults,
          ExactSelection{originalUrl, "137", "", Evidence::Muxed}),
          "owner comparison does not canonicalize or guess equivalent URLs");

    CommonOptions unvalidated;
    unvalidated.subtitleLanguages = "en;test";
    unvalidated.container = "custom-value";
    unvalidated.playlistLimit = -1;
    const QString raw = "  https://example.invalid/raw  ";
    const ExactSelection rawExact{raw, " id ", " audio ", Evidence::UnknownConfirmed};
    const auto rawRequest = DownloadRequest::create(raw, unvalidated, rawExact);
    check(rawRequest && rawRequest->url() == raw && rawRequest->options() == unvalidated &&
          std::get<ExactSelection>(rawRequest->selection()) == rawExact,
          "snapshot does not silently trim or act as full execution validator");
    const auto rawAuto = DownloadRequest::create(raw, defaults, AutomaticSelection{" best "});
    check(rawAuto && std::get<AutomaticSelection>(rawAuto->selection()).expression == " best ",
          "automatic expression preserved verbatim");

    std::array<QChar, 4> buffer{QChar('t'), QChar('e'), QChar('s'), QChar('t')};
    const QString borrowed = QString::fromRawData(buffer.data(), 4);
    CommonOptions borrowedOptions;
    borrowedOptions.outputDirectory = borrowed;
    borrowedOptions.container = borrowed;
    borrowedOptions.subtitleLanguages = borrowed;
    borrowedOptions.cookieBrowser = borrowed;
    const auto borrowedExact = DownloadRequest::create(borrowed, borrowedOptions,
        ExactSelection{borrowed, borrowed, borrowed, Evidence::Muxed});
    const auto borrowedAuto = DownloadRequest::create(borrowed, borrowedOptions,
        AutomaticSelection{borrowed});
    check(borrowedExact && borrowedAuto, "borrowed string requests created");
    if (!borrowedExact || !borrowedAuto)
        return 1;
    buffer[0] = QChar('X');
    const auto saved = borrowedExact->options();
    const auto savedExact = std::get<ExactSelection>(borrowedExact->selection());
    check(borrowedExact->url() == "test" && borrowedAuto->url() == "test",
          "request owns URL independently of external buffer");
    check(saved.outputDirectory == "test" && saved.container == "test" &&
          saved.subtitleLanguages == "test" && saved.cookieBrowser == "test",
          "all common strings detached from borrowed buffer");
    check(savedExact.sourceUrl == "test" && savedExact.formatId == "test" &&
          savedExact.audioFormatId == "test", "exact strings detached from borrowed buffer");
    check(std::get<AutomaticSelection>(borrowedAuto->selection()).expression == "test",
          "automatic string detached from borrowed buffer");

    std::cout << "DownloadRequest: " << checks << " checks, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}
