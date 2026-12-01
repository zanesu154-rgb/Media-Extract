#include "../src/domain/FormatSelectionPolicy.h"
#include "../src/domain/VideoAudioSelector.h"
#include "../src/domain/DownloadOptionValidation.h"
#include <QCoreApplication>
#include <iostream>
#include <algorithm>
#include <cmath>
#include <limits>

namespace Policy = FormatSelectionPolicy;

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

    VideoFormat video(int height = 1080, double fps = 30, double bitrate = 1000)
    {
        VideoFormat f;
        f.videoCodec = "avc1";
        f.audioCodec = "none";
        f.height = height;
        f.fps = fps;
        f.videoBitrate = bitrate;
        return f;
    }

    VideoFormat audio(double bitrate = 128, int sampleRate = 48000)
    {
        VideoFormat f;
        f.videoCodec = "none";
        f.audioCodec = "aac";
        f.audioBitrate = bitrate;
        f.audioSampleRate = sampleRate;
        return f;
    }

    void classification()
    {
        VideoFormat f;
        check(Policy::streamKind(f) == Policy::StreamKind::Unknown, "empty is unknown");
        check(!Policy::videoCandidate(f) && !Policy::audioCandidate(f), "empty has no eligible stream");
        f.videoCodec = " AVC1 ";
        check(Policy::streamKind(f) == Policy::StreamKind::Unknown, "video codec with absent audio codec is unknown");
        check(Policy::videoCandidate(f), "unknown kind can be video candidate");
        f.audioCodec = " NoNe ";
        check(Policy::streamKind(f) == Policy::StreamKind::VideoOnly, "explicit none recognizes video only");
        f.audioCodec = " AAC ";
        check(Policy::streamKind(f) == Policy::StreamKind::Muxed, "trimmed codecs recognize muxed");
        f = VideoFormat{};
        f.hasVideo = true;
        f.hasAudio = true;
        check(Policy::streamKind(f) == Policy::StreamKind::Muxed, "flags recognize muxed");
        f = VideoFormat{};
        f.extension = " FLAC ";
        f.height = 2160;
        check(Policy::streamKind(f) == Policy::StreamKind::AudioOnly, "audio extension fallback");
        check(Policy::audioCandidate(f) && !Policy::videoCandidate(f), "audio kind overrides height video eligibility");
        f.hasVideo = true;
        check(Policy::streamKind(f) == Policy::StreamKind::Unknown, "video evidence blocks audio extension fallback");
        f = VideoFormat{};
        f.width = 1920;
        check(Policy::videoCandidate(f), "width alone is video candidate");
        f = VideoFormat{};
        f.audioCodec = "aac";
        check(Policy::streamKind(f) == Policy::StreamKind::Unknown && Policy::audioCandidate(f), "absent video codec stays unknown but audio eligible");
        check(Policy::streamKind(audio()) == Policy::StreamKind::AudioOnly, "explicit video none recognizes audio only");
        for (const char* ext : {"m4a", "aac", "mp3", "opus", "ogg", "flac", "wav", "wma"})
        {
            f = VideoFormat{};
            f.extension = ext;
            check(Policy::audioCandidate(f), "supported audio extension");
        }
    }

    void heightsAndFps()
    {
        VideoFormat f;
        f.height = 720; f.resolution = "1920x1080"; f.formatNote = "4K"; f.formatId = "8K";
        check(Policy::effectiveHeight(f) == 720, "numeric height first");
        f.height = 0;
        check(Policy::effectiveHeight(f) == 1080, "resolution before note");
        f.resolution = "unknown";
        check(Policy::effectiveHeight(f) == 2160, "note before ID");
        f.formatNote.clear();
        check(Policy::effectiveHeight(f) == 4320, "format ID fallback");
        struct HeightCase { const char* text; int expected; };
        const HeightCase cases[] = {{"1920 X 1080",1080},{"1080p60",1080},{"8K",4320},{"UHD",2160},{"2k",1440},{"full-hd",1080},{"80x99",0},{"1080",0},{"1920x10001",0},{"unknown",0}};
        for (const auto& c : cases)
        {
            f = VideoFormat{}; f.resolution = c.text;
            check(Policy::effectiveHeight(f) == c.expected, c.text);
        }
        f.height = 1;
        check(Policy::effectiveHeight(f) == 1, "positive raw height not range validated");
        check(Policy::matchesFps(0, 0), "unrestricted FPS accepts unknown");
        check(!Policy::matchesFps(0, 30), "direct FPS match rejects unknown");
        check(Policy::matchesFps(29.97, 30), "29.97 matches 30");
        check(Policy::matchesFps(59.94, 60), "59.94 matches 60");
        check(!Policy::matchesFps(29.8, 30), "outside FPS tolerance");
        check(Policy::fpsCategory(23.976) == 24, "FPS category 24");
        check(Policy::fpsCategory(59.94) == 60, "FPS category 60");
        check(Policy::fpsCategory(27.6) == 28, "uncommon FPS rounds");
        check(Policy::fpsCategory(0) == 0, "unknown FPS category");
    }

    void visibilityAndFallback()
    {
        Policy::Criteria c;
        VideoFormat v = video();
        VideoFormat a = audio();
        VideoFormat unknown;
        check(Policy::isVisible(a,c), "mode0 does not hide audio rows");
        c.maxHeight = 720;
        check(!Policy::isVisible(v,c), "quality upper bound");
        check(Policy::isVisible(unknown,c), "unknown height passes upper bound");
        v.height = 720; c.targetFps = 60;
        check(!Policy::isVisible(v,c), "known mismatching FPS hidden");
        v.fps = 0;
        check(Policy::isVisible(v,c), "unknown FPS remains visible despite direct match rejection");
        v.fps = 59.94;
        check(Policy::isVisible(v,c), "matching FPS remains visible");
        c.mode = 1;
        check(!Policy::isVisible(a,c), "mode1 hides audio only");
        check(Policy::isVisible(unknown,c), "mode1 preserves unknown kind");
        c.mode = 2;
        check(!Policy::isVisible(video(),c), "mode2 hides recognized video only");
        VideoFormat muxed = video(2160,120); muxed.audioCodec = "aac";
        check(Policy::isVisible(muxed,c), "mode2 accepts muxed and ignores height/FPS filters");
        check(Policy::isVisible(unknown,c), "mode2 preserves unknown without audio evidence");
        check(Policy::recommendedIndex({unknown, VideoFormat{}},c) == 0, "mode2 falls back first visible with no eligible");
        c = Policy::Criteria{};
        check(Policy::recommendedIndex({a,unknown},c) == 0, "mode0 can fall back to audio row");
        check(Policy::recommendedIndex({a,video()},c) == 1, "eligible video beats first visible audio fallback");
        c.mode = 1;
        check(Policy::recommendedIndex({a,unknown},c) == 1, "fallback is first visible not first source");
        check(Policy::recommendedIndex({a},c) == -1, "no visible rows");
        check(Policy::recommendedIndex({},c) == -1, "empty vector");
        c = Policy::Criteria{}; c.maxHeight = 720;
        check(Policy::recommendedIndex({video()},c) == -1, "quality filters all rows");
    }

    // Independent copy of the former table scan for fully explicit codec/height
    // fixtures only. No policy calls in this oracle; inference is covered by the
    // fixed expectations above. This is not a second production implementation.
    int legacyExplicitVideoScan(const QVector<VideoFormat>& formats, const Policy::Criteria& c)
    {
        auto kind = [](const VideoFormat& f) {
            if (f.videoCodec == "avc1" && f.audioCodec == "aac") return 0;
            if (f.videoCodec == "avc1" && f.audioCodec == "none") return 1;
            if (f.videoCodec == "none" && f.audioCodec == "aac") return 2;
            return 3;
        };
        auto vbr = [](const VideoFormat& f) {
            if (f.videoBitrate > 0) return f.videoBitrate;
            if (f.totalBitrate > f.audioBitrate && f.audioBitrate > 0)
                return f.totalBitrate - f.audioBitrate;
            return std::max(0.0, f.totalBitrate);
        };
        int best = -1;
        int fallback = -1;
        for (int i = 0; i < formats.size(); ++i)
        {
            const auto& f = formats.at(i);
            const int k = kind(f);
            bool visible = true;
            if (c.mode == 1) visible = k != 2;
            if (visible && c.mode != 2 && c.maxHeight > 0 && f.height > c.maxHeight)
                visible = false;
            if (visible && c.mode != 2 && c.targetFps > 0 && f.fps > 0 && std::abs(f.fps - c.targetFps) > 0.15)
                visible = false;
            if (!visible) continue;
            if (fallback < 0) fallback = i;
            if (f.videoCodec != "avc1") continue;
            if (best < 0) { best = i; continue; }
            const auto& b = formats.at(best);
            bool better = false;
            if (f.height != b.height) better = f.height > b.height;
            else if (std::abs(f.fps - b.fps) > 0.001) better = f.fps > b.fps;
            else if (std::abs(vbr(f) - vbr(b)) > 0.001) better = vbr(f) > vbr(b);
            else if (k != kind(b)) better = c.mode == 1 ? k == 1 : k == 0;
            if (better) best = i;
        }
        return best < 0 ? fallback : best;
    }

    void legacyComparisons()
    {
        VideoFormat muxed = video(1080, 60, 1500); muxed.audioCodec = "aac"; muxed.audioBitrate = 192;
        const QVector<VideoFormat> fixtures{audio(), video(720,30), VideoFormat{}, video(1080,0), muxed, video(2160,60), video(1080,60,1500), audio(256)};
        for (int mode : {0,1})
            for (int height : {0,480,720,1080,2160})
                for (double fps : {0.0,30.0,60.0})
                {
                    const Policy::Criteria c{mode,height,fps};
                    check(Policy::recommendedIndex(fixtures,c) == legacyExplicitVideoScan(fixtures,c), "legacy unsorted table scan comparison");
                }
    }

    void rankings()
    {
        Policy::Criteria c;
        check(Policy::recommendedIndex({video(720,120,9000),video(1080,24,100)},c) == 1, "height dominates FPS and bitrate");
        check(Policy::recommendedIndex({video(1080,30,9000),video(1080,60,100)},c) == 1, "FPS dominates bitrate");
        check(Policy::recommendedIndex({video(1080,30,100),video(1080,30,200)},c) == 1, "video bitrate ranking");
        for (const auto& [low, high] : {std::pair{23., 26.}, {29., 31.}, {49., 51.}, {59., 61.}, {119., 121.}})
        {
            check(Policy::recommendedIndex({video(1080, high, 100), video(1080, low, 200)}, c) == 1,
                "Inclusive FPS group endpoints compare bitrate instead of raw FPS");
            check(Policy::recommendedIndex({video(1080, low, 200), video(1080, high + 0.01, 100)}, c) == 1,
                "FPS just above a group remains a distinct rate");
            check(Policy::recommendedIndex({video(1080, low - 0.01, 200), video(1080, low, 100)}, c) == 1,
                "FPS just below a group remains a distinct rate");
        }
        check(Policy::recommendedIndex({video(1080, 23.976, 300), video(1080, 25, 100)}, c) == 0,
            "24 and 25 belong to the same recommendation group");
        check(Policy::recommendedIndex({video(1080, 30, 9000), video(1080, 60, 8000), video(1080, 119.88, 100)}, c) == 2,
            "30, 60 and 120 remain distinct recommendation groups");
        check(Policy::recommendedIndex({video(1080, 48, 9000), video(1080, 49, 100)}, c) == 1,
            "Ungrouped 48 FPS keeps its raw rank below the 50 FPS group");
        check(Policy::recommendedIndex({video(1080, 0, 9000), video(1080, 23, 100)}, c) == 1,
            "Unknown FPS does not outrank a known group");
        VideoFormat v = video();
        VideoFormat muxed = v; muxed.audioCodec = "aac";
        check(Policy::recommendedIndex({v,muxed},c) == 1, "mode0 muxed tie preference");
        c.mode = 1;
        check(Policy::recommendedIndex({muxed,v},c) == 1, "mode1 video-only tie preference");
        check(Policy::recommendedIndex({v,v},c) == 0, "video ties stable in source order");
        VideoFormat almost = v; almost.fps += 0.0005; almost.videoBitrate += 0.0005;
        check(Policy::recommendedIndex({v,almost},c) == 0, "sub-tolerance differences remain stable");
        VideoFormat derived = video(); derived.videoBitrate = 0; derived.totalBitrate = 1500; derived.audioBitrate = 100;
        check(Policy::videoBitrate(derived) == 1400, "video bitrate total minus audio fallback");
        derived.totalBitrate = 50;
        check(Policy::videoBitrate(derived) == 50, "total not greater than audio uses total");
        derived.totalBitrate = -1;
        check(Policy::videoBitrate(derived) == 0, "negative total bitrate clamped");
        VideoFormat af = audio();
        VideoFormat mf = af; mf.videoCodec = "avc1";
        VideoFormat totalAudio = audio(0); totalAudio.totalBitrate = 256;
        check(Policy::betterAudio(totalAudio,af), "unchanged split-audio helper uses audio-only total bitrate");
        mf.audioBitrate = 0; mf.totalBitrate = 9000;
        check(!Policy::betterAudio(mf,af), "split-audio helper does not use muxed total bitrate");
    }

    void admittedVideoCodecRankings()
    {
        const auto row = [](const char* id, const char* codec, double vbr, bool muxed = true) {
            auto f = video(1080, 30, vbr);
            f.formatId = id;
            f.videoCodec = codec;
            if (muxed) f.audioCodec = "aac";
            return f;
        };
        auto aac = audio(); aac.formatId = "track-aac";
        const auto winner = [](const QVector<VideoFormat>& formats, const QString& container = "mp4",
            const Policy::Criteria& criteria = {}) -> QString {
            const auto plans = Policy::videoAudioPlans(formats, container);
            const int index = Policy::recommendedIndex(formats, criteria, &plans);
            return index < 0 ? QString{} : formats.at(index).formatId;
        };

        const char* descending[] = {" AV01.0.08M.08 ", "vp9.2", "vp09.00.51.08", "hvc1.1.6.L93",
            "avc3.640028", "vp8", "h263", "theora", "unrecognized"};
        for (int i = 0; i < 8; ++i)
        {
            const auto higher = row("preferred", descending[i], 100);
            const auto lower = row("other", descending[i + 1], 9000);
            check(winner({lower, higher}) == "preferred" && winner({higher, lower}) == "preferred",
                "codec rank dominates cross-codec bitrate in either source order");
        }
        auto av1 = row("low-rated-av1", "av1", 200, false);
        auto avc = row("native-avc", "h264", 9000);
        av1.fps = 29.97;
        check(winner({avc, av1, aac}) == av1.formatId, "same FPS group, codec outranks muxed and raw FPS");
        check(winner({avc, av1}) == avc.formatId, "preferred codec without audio plan stays excluded");
        check(winner({av1}).isEmpty(), "no admitted video means no fallback");
        check(winner({av1, aac}, "webm").isEmpty(), "incompatible split audio stays excluded");
        auto larger = avc; larger.height = 1440;
        check(winner({av1, larger, aac}) == avc.formatId, "height outranks codec preference");
        check(winner({av1, larger, aac}, "mp4", {0, 1080}) == av1.formatId, "height filter precedes codec ranking");
        auto faster = avc; faster.fps = 60;
        check(winner({av1, faster, aac}) == avc.formatId, "FPS group outranks codec preference");
        check(winner({av1, avc, aac}, "mp4", {0, 0, 60}).isEmpty(), "FPS filter precedes codec ranking");
        check(Policy::recommendedIndex({av1, avc}, {}) == 1, "no-plan mode keeps legacy bitrate");
        check(winner({av1, avc, aac}, "mp4", {1}) == avc.formatId, "video-only ranking ignores codec preference");

        auto native = row("native-av1", "av01.0.08M.08", 150);
        native.totalBitrate = 10000;
        check(winner({native, av1, aac}) == av1.formatId, "within codec explicit vbr outranks muxed or total bitrate");
        native.videoBitrate = av1.videoBitrate;
        check(winner({av1, native, aac}) == native.formatId, "same codec and equal vbr prefer native muxed");
        for (double missing : {0., -1., std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()})
        {
            native.videoBitrate = missing;
            check(winner({native, av1, aac}) == av1.formatId, "missing or invalid vbr never beats explicit finite vbr");
        }
        av1.videoBitrate = 0;
        check(winner({av1, native, aac}) == native.formatId, "no usable vbr leaves native muxed tie-breaker");
        auto vp9 = row("profile-two", "vp09.02.51.10", 100);
        auto vp9Alias = row("profile-two-alias", "vp9.2", 200);
        check(winner({vp9, vp9Alias}) == vp9Alias.formatId, "VP9 profile-2 aliases compare explicit vbr together");
        const auto other = row("other-a", "unknown-a", 100);
        const auto unknown = row("other-b", "unknown-b", 9000);
        check(winner({other, unknown}) == other.formatId && winner({unknown, other}) == unknown.formatId,
            "unrecognized codecs do not use bitrate and keep source order on ties");
    }

    void audioVersionRankings()
    {
        auto anchor = audio(128, 44100);
        anchor.formatId = "140";
        anchor.protocol = "https";
        anchor.formatNote = "English (original), medium";
        anchor.audioLanguage = "en";
        anchor.audioChannels = 2;
        auto faster = anchor;
        faster.formatId = "141";
        faster.formatNote = " English (ORIGINAL), high";
        faster.audioBitrate = 192;
        faster.audioSampleRate = 32000;
        const Policy::Criteria ordinary{2, 0, 0, false, "youtube"};
        const Policy::Criteria strict{2, 0, 0, true, "youtube"};
        for (const auto& c : {ordinary, strict})
        {
            check(Policy::recommendedIndex({faster, anchor}, c) == 0, "comparable ABR beats source order and sample rate");
            check(Policy::recommendedIndex({anchor, faster}, c) == 1, "higher ABR version wins in either input order");
        }
        auto alternative = faster;
        alternative.audioBitrate = anchor.audioBitrate;
        alternative.audioSampleRate = 96000;
        check(Policy::recommendedIndex({alternative, anchor}, ordinary) == 1, "higher sample rate does not break ABR tie");
        alternative.audioBitrate = 0;
        alternative.totalBitrate = 999;
        check(Policy::recommendedIndex({alternative, anchor}, ordinary) == 1, "TBR must not substitute for ABR");
        alternative.audioBitrate = std::numeric_limits<double>::infinity();
        check(Policy::recommendedIndex({alternative, anchor}, ordinary) == 1, "nonfinite ABR does not rank");
        alternative = anchor;
        alternative.audioBitrate = 0;
        check(Policy::recommendedIndex({faster, alternative}, ordinary) == 1, "missing anchor ABR preserves upstream order");
        alternative = faster;
        alternative.audioCodec = "opus";
        check(Policy::recommendedIndex({alternative, anchor}, ordinary) == 1, "no cross-codec ABR ranking");
        check(Policy::recommendedIndex({alternative, faster, anchor}, ordinary) == 1, "incomparable row does not block comparable version");
        alternative = faster; alternative.audioLanguage = "fr";
        check(Policy::recommendedIndex({alternative, anchor}, ordinary) == 1, "no ABR ranking across languages");
        alternative = faster; alternative.audioChannels = 6;
        check(Policy::recommendedIndex({alternative, anchor}, ordinary) == 1, "more channels are not a bonus");
        alternative.audioChannels = 0;
        check(Policy::recommendedIndex({alternative, anchor}, ordinary) == 1, "missing channel counts prevent ABR ranking");
        alternative = faster; alternative.formatNote = "English commentary (original)";
        check(Policy::recommendedIndex({alternative, anchor}, ordinary) == 1, "conflicting role is not comparable");
        alternative = faster; alternative.formatNote = "English alternate (original)";
        check(Policy::recommendedIndex({alternative, anchor}, ordinary) == 1, "different track label is not comparable");
        alternative = faster; alternative.formatId += "-drc";
        check(Policy::recommendedIndex({alternative, anchor}, ordinary) == 1, "DRC version does not displace another mix by ABR");
        alternative = faster; alternative.protocol = "m3u8_native";
        check(Policy::recommendedIndex({alternative, anchor}, ordinary) == 1, "manifest language-derived label is not version evidence");
        alternative = faster; alternative.formatNote = "English (default)";
        check(Policy::recommendedIndex({alternative, anchor}, ordinary) == 1, "default marker and same language do not establish same track");
        check(Policy::recommendedIndex({anchor, alternative}, ordinary) == 1, "strict original is not silently enabled");
        check(Policy::recommendedIndex({anchor, alternative}, strict) == 0, "strict original visibility applies before ranking");
        check(Policy::recommendedIndex({faster, anchor}, {2, 0, 0, false, "generic"}) == 1, "unknown extractor preserves upstream order");
        alternative = faster; alternative.videoCodec = "avc1";
        check(Policy::recommendedIndex({anchor, alternative}, ordinary) == 0, "standalone audio anchors ahead of muxed");
        check(Policy::recommendedIndex({alternative}, ordinary) == 0, "muxed remains available if no standalone audio");
        alternative = faster; alternative.formatId.clear();
        check(Policy::recommendedIndex({anchor, alternative}, ordinary) == 0, "missing ID cannot anchor or displace usable version");
        alternative = faster; alternative.audioCodec = "flac"; alternative.extension = "flac"; alternative.audioBitrate = 0;
        check(Policy::recommendedIndex({alternative, anchor}, ordinary) == 0, "same group standalone FLAC preferred without comparing codecs by ABR");
        alternative.extension = "mp4";
        check(Policy::recommendedIndex({alternative, anchor}, ordinary) == 1, "non-standalone FLAC is not a lossless preference");
        const QVector<VideoFormat> source{faster, anchor};
        check(Policy::recommendedIndex(source, ordinary) == 0 && source.at(0).audioBitrate == 192 && source.at(1).audioBitrate == 128,
            "audio version ranking does not mutate or reorder the source");
    }
}

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    classification();
    heightsAndFps();
    visibilityAndFallback();
    rankings();
    admittedVideoCodecRankings();
    legacyComparisons();
    audioVersionRankings();
    {
        auto original = audio(128);
        original.formatId = "140";
        original.formatNote = "English (original), medium";
        auto unmarked = audio(256);
        unmarked.formatId = "251";
        unmarked.formatNote = "English (default)";
        unmarked.audioLanguage = original.audioLanguage = "en";
        auto dub = original; dub.formatNote += ", dubbed";
        auto description = original; description.audioLanguage = "en-desc";
        auto videoOnly = original; videoOnly.audioCodec = "none";
        auto missingId = original; missingId.formatId.clear();
        auto muxed = original; muxed.videoCodec = "avc1";
        const Policy::Criteria strict{2, 0, 0, true, "youtube"};
        check(Policy::isVisible(original, strict) && Policy::isVisible(muxed, strict), "explicit original marker permits audio-only and muxed audio");
        check(Policy::recommendedIndex({unmarked, dub, description, videoOnly, missingId}, strict) == -1,
              "strict original audio cannot fall back to unmarked or conflicting evidence");
        check(Policy::recommendedIndex({unmarked, original}, strict) == 1, "strict original beats higher bitrate default track");
        auto unsupported = strict; unsupported.extractor = "generic";
        check(Policy::recommendedIndex({original}, unsupported) == -1, "other extractors cannot promote free-form notes to original evidence");
        check(Policy::recommendedIndex({original, unmarked}, {2, 0, 0, false, "youtube"}) == 1,
              "opt-out permits the unmarked upstream choice");
        check(Policy::isVisible(videoOnly, {1, 0, 0, true, "youtube"}), "strict audio setting does not filter video mode");
    }
    using Evidence = VideoAudioSelector::StreamEvidence;
    {
        VideoFormat lower;
        lower.formatId = "2";
        lower.extension = "mp4";
        lower.protocol = "m3u8_native";
        lower.width = 720;
        lower.height = 1280;
        lower.fps = 30;
        lower.totalBitrate = 2000;
        auto higher = lower;
        higher.formatId = "3";
        higher.width = 1080;
        higher.height = 1920;
        higher.totalBitrate = 3230;
        auto best = higher;
        best.formatId = "4";
        best.totalBitrate = 5710;
        VideoInfo info;
        info.extractorKey = "AcFunVideo";
        info.formats = {lower, higher, best};
        const auto recommend = [&](int height = 0, double fps = 0) {
            return Policy::recommendVideoAudio(info, {0, height, fps}, Policy::videoAudioPlans(info.formats, "mp4"));
        };
        check(recommend().index == 2 && recommend().acFunNativeHls &&
            Policy::streamKind(best) == Policy::StreamKind::Unknown,
            "AcFun native HLS ranks the reported vertical formats without claiming audio evidence");
        check(recommend(1440, 30).index == 0 && recommend(1080).index < 0 && recommend(0, 60).index < 0,
            "AcFun fallback preserves the resolution and FPS filters");
        auto confirmed = lower;
        confirmed.videoCodec = "avc1";
        confirmed.audioCodec = "mp4a";
        info.formats.append(confirmed);
        info.formats.last().formatId = "verified-av";
        check(recommend().index == 3 && !recommend().acFunNativeHls, "a verified plan beats unknown HLS");
        info.formats = {best, best};
        check(recommend().index < 0, "ambiguous AcFun format IDs remain ineligible");
        info.formats = {best};
        info.formats[0].audioCodec = "none";
        check(recommend().index < 0, "explicitly missing audio remains ineligible");
        info.formats = {best};
        info.extractorKey = "Generic";
        check(recommend().index < 0, "generic HLS does not enter the AcFun compatibility rule");
        info.extractorKey = "AcFunVideo";
        info.isLive = true;
        check(recommend().index < 0, "live media does not enter the AcFun VOD rule");
    }
    check(VideoAudioSelector::build("4", "", true, Evidence::AcFunNativeHls) == "4",
          "AcFun compatibility requests the exact original ID");
    check(VideoAudioSelector::build("5", "", true, Evidence::UnknownConfirmed) == "5",
          "consented unknown format uses exact ID without acodec or bestaudio");
    check(VideoAudioSelector::build("137", "140", true, Evidence::Unspecified) == "137+140",
          "known separate streams preserve explicit audio combination");
    check(VideoAudioSelector::build("137", "", true, Evidence::Unspecified) == "137[acodec!=none]/(137+bestaudio)",
          "known stream without explicit audio preserves previous fallback");
    check(VideoAudioSelector::build("18", "", false, Evidence::Unspecified) == "18",
          "merge disabled preserves direct format");
    check(VideoAudioSelector::build("", "", true, Evidence::Unspecified) == "bestvideo*+bestaudio/best",
          "no exact ID preserves automatic rule");
    check(VideoAudioSelector::build("5", "140", true, Evidence::UnknownConfirmed) == "5",
          "confirmed exact format does not silently append an audio track");
    check(VideoAudioSelector::build("muxed-id", "", true, Evidence::Muxed) == "muxed-id",
          "identified muxed format is downloaded directly");
    check(VideoAudioSelector::build("muxed-id", "audio-id", true, Evidence::Muxed) == "muxed-id",
          "identified muxed format never appends another audio");
    check(VideoAudioSelector::build("video-id", "audio-id", true, Evidence::VideoOnly) == "video-id+audio-id",
          "identified video-only format combines the selected separate audio");
    check(VideoAudioSelector::build("video-id", "", true, Evidence::VideoOnly) == "video-id+bestaudio",
          "known silent video requires audio without silent fallback");
    check(VideoAudioSelector::build("video-id", "", false, Evidence::VideoOnly) == "video-id+bestaudio",
          "video-and-audio still requires audio when merge container option is off");
    for (const char* valid : {"", "zh.*,en.*", "zh-Hans", "en_US", "all,-live_chat", "123"})
        check(DownloadOptionValidation::isValidSubtitleLanguages(QString::fromLatin1(valid)),
              "existing subtitle allowlist accepts supported input");
    for (const char* invalid : {"zh en", "en;test", "https://example.invalid", "(en)", "en[0]", "en=1"})
        check(!DownloadOptionValidation::isValidSubtitleLanguages(QString::fromLatin1(invalid)),
              "existing subtitle allowlist rejects unsupported input");
    check(!DownloadOptionValidation::isValidSubtitleLanguages(QString::fromUtf8("中文")),
          "language display name is not a language code");
    check(DownloadOptionValidation::isValidSubtitleLanguages(QStringLiteral(" zh.*,en.* ").trimmed()),
          "UI trimmed language list preserves previous acceptance");
    std::cout << "FormatSelectionPolicy: " << checks << " checks, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}
