#include "../src/domain/AutomaticFormatSort.h"
#include "../core/LogSanitizer.h"
#include <iostream>

int main()
{
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* name)
    {
        ++checks;
        if (!ok) { ++failures; std::cout << "FAIL: " << name << '\n'; }
    };
    check(AutomaticFormatSort::arguments(false, false).isEmpty(), "exact video untouched");
    check(AutomaticFormatSort::arguments(false, true).isEmpty(), "exact audio untouched");
    const QStringList video{"--format-sort-force", "--format-sort", "height,fps,vbr,abr"};
    const QStringList audio{"--format-sort-force", "--format-sort", "abr"};
    check(AutomaticFormatSort::arguments(true, false) == video, "video height/fps/vbr then audio abr");
    check(AutomaticFormatSort::arguments(true, true) == audio, "audio abr highest priority");
    check(video.size() == 3 && audio.size() == 3, "no selector/credentials or extra options");
    const auto preview = LogSanitizer::commandPreview(video);
    check(preview.contains("--format-sort-force") && preview.contains("--format-sort"), "preview exposes option names");
    check(!preview.contains("height,fps") && preview.contains("[参数值已隐藏]"), "preview still hides values");
    const auto secret = LogSanitizer::commandPreview({"--format-sort", "FAKE_SECRET_VALUE", "--", "https://example.invalid/?token=FAKE"});
    check(!secret.contains("FAKE"), "no parameter or URL leakage");
    std::cout << "AutomaticFormatSort: " << checks << " checks, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}
