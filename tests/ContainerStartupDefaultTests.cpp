#include "../src/presentation/ContainerStartupDefault.h"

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
    using namespace ContainerStartupDefault;
    QTemporaryDir temp;
    require(temp.isValid(), "Could not create test settings directory");
    const auto file = temp.filePath("preferences.ini");
    QSettings settings(file, QSettings::IniFormat);
    QComboBox choices;
    choices.addItem("WebM", QStringLiteral("webm"));
    choices.addItem("MKV", QStringLiteral("mkv"));
    choices.addItem("MP4", QStringLiteral("mp4"));
    int changes = 0;
    QObject::connect(&choices, &QComboBox::currentIndexChanged, &choices, [&](int) { ++changes; });
    restore(settings, choices);
    require(currentId(choices) == "mp4" && changes == 0, "Missing keys must silently restore MP4");
    for (int old = 0; old < 3; ++old)
    {
        const char* ids[] = {"mp4", "mkv", "webm"};
        settings.setValue(legacyKey, old);
        restore(settings, choices);
        require(currentId(choices) == QLatin1String(ids[old]) && !settings.contains(key) && changes == 0,
            "Legacy index must restore by its historical meaning without writing");
    }
    settings.setValue(key, "unknown");
    require(startupId(settings) == "webm", "Invalid new ID must fall back to legacy");
    settings.setValue(legacyKey, "bad");
    require(startupId(settings) == "mp4", "Invalid legacy value must fall back to MP4");
    settings.setValue(legacyKey, 2);
    settings.setValue("download/startupMaxHeight", 720);
    choices.setCurrentIndex(choices.findData(QStringLiteral("mkv")));
    require(settings.value(key).toString() == "unknown", "Session switch must not write");
    require(save(settings, choices), "Explicit save failed");
    require(currentId(choices) == "mkv", "Saving changed the active selection");
    choices.setCurrentIndex(choices.findData(QStringLiteral("mp4")));
    QSettings reopened(file, QSettings::IniFormat);
    restore(reopened, choices);
    require(currentId(choices) == "mkv", "Saved ID must win over session and legacy values");
    require(reopened.value(legacyKey).toInt() == 2 && reopened.value("download/startupMaxHeight").toInt() == 720,
        "Legacy or unrelated preference was changed");
    choices.setCurrentIndex(-1);
    require(!save(reopened, choices) && startupId(reopened) == "mkv", "Missing selection overwrote the default");
    return EXIT_SUCCESS;
}
