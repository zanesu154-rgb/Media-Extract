#include "../src/infrastructure/ytdlp/InvocationArguments.h"
#include "../core/LogSanitizer.h"

#include <iostream>

int main()
{
    int failures = 0;
    const auto check = [&](bool ok, const char* label) {
        if (ok) return;
        std::cerr << "FAIL: " << label << '\n';
        ++failures;
    };

    QStringList downloadPrefix{"--encoding", "utf-8"};
    YtDlpAdapter::appendConfigIsolation(downloadPrefix);
    check(downloadPrefix == QStringList{"--encoding", "utf-8", "--ignore-config"},
          "download prefix keeps original ordering and values");

    const QString url = "https://example.invalid/watch?v=sample&extra=hidden";
    const QStringList arguments = YtDlpAdapter::inspectionArguments(url);
    check(arguments == QStringList{"--ignore-config", "--dump-single-json", "--no-warnings",
                                   "--no-progress", "--skip-download", "--no-playlist", "--", url},
          "inspection has isolated, single-item, metadata-only argv with no app credential options");
    const auto preview = LogSanitizer::commandPreview(arguments);
    check(preview.contains("--ignore-config") && !preview.contains("example.invalid") && !preview.contains("extra=hidden"),
          "preview shows config isolation without exposing the target");

    const auto ordinary = LogSanitizer::commandPreview({"--encoding", "utf-8", "--merge-output-format=mkv",
        "--playlist-items", "1-9999", "--audio-format", "best", "--convert-thumbnails", "jpg",
        "--compat-options", "no-live-chat", "--", "--merge-output-format=mp4"});
    check(ordinary == QStringLiteral("yt-dlp --encoding utf-8 --merge-output-format=mkv --playlist-items 1-9999 "
          "--audio-format best --convert-thumbnails jpg --compat-options no-live-chat -- [链接已隐藏]"),
          "preview shows finite allowed values and the bounded list range");
    const auto masked = LogSanitizer::commandPreview({"--cookies", "--merge-output-format=mp4", "--cookies-from-browser", "firefox",
        "--playlist-items=1-10000", "--merge-output-format", "mp4/fictional", "--sub-langs", "--encoding=utf-8",
        "-P", "fictional-path", "-f", "fictional-id", "--", "fictional-url"});
    check(masked == QStringLiteral("yt-dlp --cookies [参数值已隐藏] --cookies-from-browser [参数值已隐藏] "
          "--playlist-items=[参数值已隐藏] --merge-output-format [参数值已隐藏] --sub-langs [参数值已隐藏] "
          "-P [参数值已隐藏] -f [参数值已隐藏] -- [链接已隐藏]"),
          "sensitive and invalid values stay masked even when they look like known options");
    check(LogSanitizer::commandPreview({"--future-option", "--audio-format=best", "fictional"}) ==
          QStringLiteral("yt-dlp [参数值已隐藏] [参数值已隐藏] [参数值已隐藏]"),
          "unknown option stops interpreting the remaining arguments");

    QProcessEnvironment fixture;
    fixture.insert("HTTPS_PROXY", "http://proxy.example.invalid:8080");
    fixture.insert("PATH", "synthetic-path");
    fixture.insert("PYTHONIOENCODING", "cp936");
    fixture.insert("PYTHONUTF8", "0");
    const auto environment = YtDlpAdapter::utf8OutputEnvironment(fixture);
    check(environment.value("PYTHONIOENCODING") == "utf-8" && environment.value("PYTHONUTF8") == "1",
          "child output overrides conflicting inherited Python encoding");
    check(environment.value("HTTPS_PROXY") == fixture.value("HTTPS_PROXY") &&
          environment.value("PATH") == fixture.value("PATH") && environment.keys().size() == fixture.keys().size() &&
          fixture.value("PYTHONIOENCODING") == "cp936" && fixture.value("PYTHONUTF8") == "0",
          "child preserves unrelated environment and leaves the input unchanged");

    QProcessEnvironment networkFixture;
    networkFixture.insert("http_proxy", "http://proxy.example.invalid:8080");
    networkFixture.insert("https_proxy", "http://proxy.example.invalid:8443");
    networkFixture.insert("all_proxy", "socks5://proxy.example.invalid:1080");
    networkFixture.insert("no_proxy", "localhost,.example.invalid");
    auto expected = networkFixture;
    expected.insert("PYTHONIOENCODING", "utf-8");
    expected.insert("PYTHONUTF8", "1");
    check(YtDlpAdapter::utf8OutputEnvironment(networkFixture) == expected,
          "proxy settings and bypass list pass through unchanged");
    const auto withoutProxy = YtDlpAdapter::utf8OutputEnvironment(QProcessEnvironment{});
    check(withoutProxy.keys().size() == 2 && withoutProxy.contains("PYTHONIOENCODING") &&
          withoutProxy.contains("PYTHONUTF8"), "missing proxy settings are not synthesized");

    std::cout << "InvocationArguments: 10 checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
