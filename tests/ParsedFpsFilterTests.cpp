#include "../src/presentation/ParsedFpsFilter.h"

#include <QApplication>
#include <cstdlib>

static void require(bool condition, const char* message)
{
    if (!condition)
        qFatal("%s", message);
}

static VideoFormat video(double fps)
{
    VideoFormat format;
    format.videoCodec = "avc1";
    format.audioCodec = "none";
    format.fps = fps;
    return format;
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QComboBox box;
    int changes = 0;
    QObject::connect(&box, &QComboBox::currentIndexChanged, &box, [&](int) { ++changes; });
    using namespace ParsedFpsFilter;

    reset(box);
    updateEnabled(box, false, false);
    require(box.count() == 1 && box.currentData().toInt() == 0 && !box.isEnabled(), "Unparsed must be automatic and disabled");

    VideoFormat audio;
    audio.videoCodec = "none";
    audio.audioCodec = "aac";
    audio.fps = 120;
    reset(box, {video(60), video(29.97), video(30), video(0), video(0.2),
                video(std::numeric_limits<double>::infinity()), video(1e20), audio});
    updateEnabled(box, true, false);
    require(box.count() == 3 && box.itemData(1).toInt() == 30 && box.itemData(2).toInt() == 60,
        "Options must use sorted, distinct positive categories from video streams only");
    require(box.isEnabled() && changes == 0 && box.currentData().toInt() == 0, "Parsed drop-down starts at automatic without intermediate signals");
    box.setCurrentIndex(2);
    updateEnabled(box, true, true);
    require(!box.isEnabled() && box.currentData().toInt() == 60, "Busy disables without clearing the selection");
    updateEnabled(box, true, false);
    require(box.isEnabled() && box.currentData().toInt() == 60, "Idle restores the filter without changing its selection");

    reset(box);
    updateEnabled(box, false, true);
    require(box.count() == 1 && !box.isEnabled() && box.currentData().toInt() == 0, "New inspection drops the previous options and selection");
    reset(box, {video(60), video(24)});
    updateEnabled(box, true, false);
    require(box.count() == 3 && box.itemData(1).toInt() == 24 && box.currentData().toInt() == 0 && changes == 1,
        "A new result rebuilds options and starts at automatic even when the old FPS is present");
    reset(box, {video(24), video(59.94)}, 60);
    require(box.currentData().toInt() == 60 && changes == 1, "Startup preference selects the available FPS category without intermediate signals");
    reset(box, {video(24), video(30)}, 60);
    require(box.currentData().toInt() == 0 && changes == 1, "An unavailable startup preference falls back to automatic");
    reset(box, {audio, video(0)});
    updateEnabled(box, true, false);
    require(box.count() == 1 && !box.isEnabled(), "No usable rates must leave the filter disabled");
    QVector<VideoFormat> sample{video(29.412), video(30.019), video(30.303)};
    sample[0].videoBitrate = 3298.526;
    sample[1].videoBitrate = 1659.182;
    sample[2].videoBitrate = 1837.08;
    reset(box, sample);
    require(box.count() == 3 && box.itemData(1).toInt() == 29 && box.itemData(2).toInt() == 30,
        "The sample exposes distinct 29 and 30 FPS categories");
    for (int index = 0; index < box.count(); ++index)
    {
        const auto fps = box.itemData(index).toDouble();
        const FormatSelectionPolicy::Criteria criteria{0, 1080, fps};
        for (int row = 0; row < sample.size(); ++row)
            require(FormatSelectionPolicy::isVisible(sample.at(row), criteria) ==
                    (index == 0 || (index == 1 ? row == 0 : row != 0)),
                "The actual filter must keep every sample row in its displayed category");
        require(FormatSelectionPolicy::recommendedIndex(sample, criteria) == (index == 2 ? 2 : 0),
            "Recommendation ignores fractional differences within the group but honors visibility");
    }
    return EXIT_SUCCESS;
}
