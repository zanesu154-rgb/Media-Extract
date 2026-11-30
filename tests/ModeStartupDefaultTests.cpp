#include "../src/presentation/ModeStartupDefault.h"

#include <QApplication>
#include <QTemporaryDir>
#include <cstdlib>

static void require(bool condition, const char* message)
{
    if (!condition)
        qFatal("%s", message);
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    using namespace ModeStartupDefault;
    QTemporaryDir temp;
    require(temp.isValid(), "Could not create test settings directory");
    const auto file = temp.filePath("preferences.ini");
    QSettings settings(file, QSettings::IniFormat);
    QComboBox choices;
    choices.addItem("Audio", audioOnly);
    choices.addItem("Video and audio", videoAndAudio);
    choices.addItem("Video", videoOnly);
    int changes = 0;
    QObject::connect(&choices, &QComboBox::currentIndexChanged, &choices, [&](int) { ++changes; });
    restore(settings, choices);
    require(currentCode(&choices) == videoAndAudio && changes == 0, "Missing keys must restore both streams silently");
    const int codes[] = {videoAndAudio, videoOnly, audioOnly};
    for (int index = 0; index < 3; ++index)
    {
        settings.setValue(legacyKey, index);
        restore(settings, choices);
        require(currentCode(&choices) == codes[index] && !settings.contains(key) && changes == 0,
            "Legacy index must restore by meaning, without saving or emitting a signal");
    }
    settings.setValue(key, "unknown");
    require(startupCode(settings) == audioOnly, "Invalid new ID must fall back to legacy");
    settings.setValue(legacyKey, -1);
    require(startupCode(settings) == videoAndAudio, "Invalid legacy value must fall back to both streams");
    settings.setValue(legacyKey, 2);
    settings.setValue("download/startupContainer", "mkv");
    choices.setCurrentIndex(choices.findData(videoOnly));
    require(currentCode(&choices) == videoOnly && settings.value(key).toString() == "unknown",
        "Session changes must affect the active type without writing the default");
    require(save(settings, choices) && settings.value(key).toString() == "video-only" && changes == 1,
        "Explicit save must write a stable ID without changing the active type");
    choices.setCurrentIndex(choices.findData(videoAndAudio));
    QSettings reopened(file, QSettings::IniFormat);
    restore(reopened, choices);
    require(currentCode(&choices) == videoOnly, "Explicit default must win over legacy and temporary choices");
    require(reopened.value(legacyKey).toInt() == 2 && reopened.value("download/startupContainer").toString() == "mkv",
        "Legacy or unrelated preference was changed");
    choices.setCurrentIndex(-1);
    require(!save(reopened, choices) && startupCode(reopened) == videoOnly, "Missing selection overwrote the default");
    return EXIT_SUCCESS;
}
