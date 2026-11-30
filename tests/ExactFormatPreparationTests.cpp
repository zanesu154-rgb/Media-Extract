#include "../src/infrastructure/ytdlp/ExactFormatPreparation.h"
#include <QCoreApplication>
#include <iostream>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    int checks = 0, failures = 0;
    const auto check = [&](bool ok) { ++checks; if (!ok) { ++failures; std::cout << "FAIL " << checks << '\n'; } };
    using namespace YtDlpAdapter;
    using Evidence = VideoAudioSelector::StreamEvidence;
    // Independent legacy branch oracle; synthetic metadata, no engine instance/IO.
    for (const auto mode : {DownloadMode::VideoAndAudio, DownloadMode::VideoOnly, DownloadMode::AudioOnly})
    for (const auto& video : {QString{}, QString("none"), QString("avc1")})
    for (const auto& audio : {QString{}, QString("none"), QString("mp4a")})
    for (const bool hasVideo : {false, true})
    for (const bool hasAudio : {false, true})
    for (const int height : {0, 1080})
    for (const auto& extension : {QString("mp4"), QString("m4a")})
    for (const auto& audioId : {QString{}, QString("fictional-audio")})
    {
        VideoFormat f;
        f.formatId = "fictional-video"; f.videoCodec = video; f.audioCodec = audio;
        f.hasVideo = hasVideo; f.hasAudio = hasAudio; f.height = height; f.extension = extension;
        const auto result = prepareExactFormat(mode, f, audioId);
        auto expected = ExactPreparationStatus::Ready;
        QString expectedVideo, expectedAudio;
        auto evidence = Evidence::Unspecified;
        const auto kind = FormatSelectionPolicy::streamKind(f);
        if (mode == DownloadMode::AudioOnly)
        {
            if (!FormatSelectionPolicy::audioCandidate(f)) expected = ExactPreparationStatus::AudioMismatch;
            else expectedAudio = f.formatId;
        }
        else if (!FormatSelectionPolicy::videoCandidate(f)) expected = ExactPreparationStatus::VideoMismatch;
        else
        {
            expectedVideo = f.formatId;
            if (mode == DownloadMode::VideoOnly)
            {
                if (kind == FormatSelectionPolicy::StreamKind::Muxed) expected = ExactPreparationStatus::MuxedVideoNotice;
            }
            else if (kind == FormatSelectionPolicy::StreamKind::Muxed) evidence = Evidence::Muxed;
            else if (kind == FormatSelectionPolicy::StreamKind::VideoOnly) { evidence = Evidence::VideoOnly; expectedAudio = audioId; }
            else if (kind == FormatSelectionPolicy::StreamKind::Unknown) expected = ExactPreparationStatus::UnknownConsentNeeded;
        }
        check(result.status == expected);
        check(result.formatId == expectedVideo && result.audioFormatId == expectedAudio);
        check(result.evidence == evidence);
        check(f.formatId == "fictional-video" && f.videoCodec == video && f.audioCodec == audio);
    }
    VideoFormat unknown; unknown.height = 1080; unknown.formatId = "";
    const auto unconfirmed = prepareExactFormat(DownloadMode::VideoAndAudio, unknown);
    check(unconfirmed.status == ExactPreparationStatus::UnknownConsentNeeded && unconfirmed.evidence == Evidence::Unspecified);
    check(prepareExactFormat(DownloadMode::VideoOnly, unknown).status == ExactPreparationStatus::Ready);
    VideoFormat pure; pure.videoCodec = "avc1"; pure.audioCodec = "none"; pure.formatId = "v";
    check(prepareExactFormat(DownloadMode::VideoAndAudio, pure).audioFormatId.isEmpty());
    using namespace FormatSelectionPolicy;
    pure.height = 1080;
    VideoFormat muxed = pure; muxed.formatId = "muxed"; muxed.height = 720; muxed.audioCodec = "mp4a.40.2";
    unknown.formatId = "unknown-4k"; unknown.height = 2160;
    VideoFormat aac; aac.formatId = "aac-128"; aac.videoCodec = "none"; aac.audioCodec = "mp4a.40.2"; aac.audioBitrate = 128;
    VideoFormat opus = aac; opus.formatId = "opus-160"; opus.audioCodec = "opus"; opus.audioBitrate = 160;
    VideoFormat vp9 = pure; vp9.formatId = "vp9-hd"; vp9.videoCodec = "vp09.00"; vp9.height = 1440;
    const QVector<VideoFormat> formats{unknown, pure, muxed, opus, aac, vp9};
    const auto mp4 = videoAudioPlans(formats, "mp4");
    const auto webm = videoAudioPlans(formats, "webm");
    const auto mkv = videoAudioPlans(formats, "mkv");
    check(mp4.size() == 2 && mp4.value("v") == aac.formatId && mp4.contains("muxed") && mp4.value("muxed").isEmpty());
    check(webm.size() == 2 && webm.value(vp9.formatId) == opus.formatId && !webm.contains("v"));
    check(mkv.size() == 3 && mkv.value("v") == opus.formatId && mkv.value(vp9.formatId) == opus.formatId);
    check(recommendedIndex(formats, {}, &mp4) == 1 && recommendedIndex(formats, {}, &webm) == 5);
    check(recommendedIndex(formats, {0, 720}, &mp4) == 2);
    const QVector<VideoFormat> insufficient{unknown, pure, muxed, opus};
    const auto insufficientMp4 = videoAudioPlans(insufficient, "mp4");
    check(recommendedIndex(insufficient, {}, &insufficientMp4) == 2);
    check(recommendedIndex(insufficient, {0, 480}, &insufficientMp4) == -1);
    const auto split = prepareExactFormat(DownloadMode::VideoAndAudio, pure, {}, &mp4);
    check(split.status == ExactPreparationStatus::Ready && split.evidence == Evidence::VideoOnly &&
        VideoAudioSelector::build(split.formatId, split.audioFormatId, true, split.evidence) == "v+aac-128");
    const auto direct = prepareExactFormat(DownloadMode::VideoAndAudio, muxed, {}, &webm);
    check(direct.status == ExactPreparationStatus::Ready && direct.evidence == Evidence::Muxed &&
        VideoAudioSelector::build(direct.formatId, direct.audioFormatId, true, direct.evidence) == "muxed");
    for (const auto& f : {pure, unknown, aac})
    {
        const auto rejected = prepareExactFormat(DownloadMode::VideoAndAudio, f, "legacy-audio", &webm);
        check(rejected.status == ExactPreparationStatus::NoVideoAudioPlan && rejected.formatId.isEmpty() &&
            rejected.audioFormatId.isEmpty());
    }
    check(prepareExactFormat(DownloadMode::VideoOnly, pure, {}, &webm).status == ExactPreparationStatus::Ready);
    check(prepareExactFormat(DownloadMode::AudioOnly, aac, {}, &webm).audioFormatId == aac.formatId);
    for (const auto* id : {"", "bad+id", "bestaudio", "m4a", " v ", "v"})
    {
        auto invalid = aac; invalid.formatId = id;
        check(videoAudioPlans({pure, invalid}, "mp4").isEmpty());
    }
    auto duplicate = unknown; duplicate.formatId = aac.formatId;
    check(videoAudioPlans({pure, aac, duplicate}, "mp4").isEmpty());
    auto inferred = aac; inferred.videoCodec.clear(); inferred.extension = "m4a";
    check(videoAudioPlans({pure, inferred}, "mp4").isEmpty());
    auto contradictory = aac; contradictory.hasVideo = true;
    check(videoAudioPlans({pure, contradictory}, "mp4").isEmpty());
    auto inferredVideo = muxed; inferredVideo.videoCodec.clear(); inferredVideo.hasVideo = true;
    check(videoAudioPlans({inferredVideo}, "mp4").isEmpty());
    const auto awaiting = prepareUnknownVideoAudioAttempt(formats, unknown, false);
    check(awaiting.status == ExactPreparationStatus::UnknownConsentNeeded && awaiting.formatId.isEmpty() &&
        awaiting.audioFormatId.isEmpty() && awaiting.evidence == Evidence::Unspecified);
    const auto accepted = prepareUnknownVideoAudioAttempt(formats, unknown, true);
    check(accepted.status == ExactPreparationStatus::Ready && accepted.audioFormatId.isEmpty() &&
        accepted.evidence == Evidence::UnknownConfirmed &&
        VideoAudioSelector::build(accepted.formatId, accepted.audioFormatId, false, accepted.evidence) == unknown.formatId);
    const auto unknownOnly = videoAudioPlans({unknown}, "mp4");
    check(recommendedIndex({unknown}, {}, &unknownOnly) == -1);
    for (const auto& f : {pure, muxed, aac})
        check(prepareUnknownVideoAudioAttempt(formats, f, true).status == ExactPreparationStatus::NoVideoAudioPlan);
    auto silent = unknown; silent.audioCodec = "none";
    auto noVideo = unknown; noVideo.videoCodec = "none";
    auto noClue = unknown; noClue.height = 0; noClue.formatId = "unknown";
    for (const auto& f : {silent, noVideo, noClue})
        check(!canTryUnknownVideoAudio({f}, f));
    for (const auto* id : {"", "best", "bestaudio", "mp4", "a+b", " 720 "})
    {
        auto invalid = unknown; invalid.formatId = id;
        check(!canTryUnknownVideoAudio({invalid}, invalid));
    }
    auto alias = unknown; alias.formatId += ' ';
    check(!canTryUnknownVideoAudio({unknown, alias}, unknown));
    check(!canTryUnknownVideoAudio({}, unknown));
    std::cout << "ExactFormatPreparation: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
