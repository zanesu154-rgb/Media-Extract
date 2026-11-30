#include "../src/presentation/SubtitleStartupDefault.h"

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <cstdlib>

static void require(bool condition, const char* message)
{
    if (!condition)
        qFatal("%s", message);
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    using namespace SubtitleStartupDefault;
    QTemporaryDir temp;
    require(temp.isValid(), "Cannot create temporary test directory");
    QSettings settings(temp.filePath("preferences.ini"), QSettings::IniFormat);
    require(load(settings) == Values{} && !settings.contains(key), "No preferences must yield defaults without writing");

    settings.setValue("download/subtitles", true);
    settings.setValue("download/autoSubtitles", false);
    settings.setValue("download/excludeLiveChat", true);
    settings.setValue("download/subtitleLangs", "zh.*,en");
    const Values legacy{true, false, true, QStringLiteral("zh.*,en")};
    require(load(settings) == legacy && !settings.contains(key), "Legacy settings must be read without migrating them");
    settings.setValue(key, QVariantMap{{QStringLiteral("subtitles"), false}});
    require(load(settings) == legacy, "Incomplete group must fall back as a whole");
    settings.setValue("download/embedMetadata", true);

    const Values current{false, true, false, QStringLiteral("  en-US,all,-danmaku  ")};
    require(save(settings, current), "Explicit group save failed");
    const auto copiedFile = temp.filePath("reopened.ini");
    require(QFile::copy(settings.fileName(), copiedFile), "Could not copy flushed fixture for independent read");
    QSettings reopened(copiedFile, QSettings::IniFormat);
    require(load(reopened) == Values{false, true, false, QStringLiteral("en-US,all,-danmaku")},
        "The persisted group must override all legacy values and preserve the trimmed expression");
    require(reopened.value("download/subtitles").toBool() && !reopened.value("download/autoSubtitles").toBool() &&
        reopened.value("download/excludeLiveChat").toBool() && reopened.value("download/subtitleLangs").toString() == "zh.*,en" &&
        reopened.value("download/embedMetadata").toBool(), "Saved group changed a legacy or unrelated setting");
    require(save(reopened, Values{}) && load(reopened) == Values{}, "Explicit empty language and unchecked options must override legacy");
    auto invalid = reopened.value(key).toMap();
    invalid[QStringLiteral("excludeLiveChat")] = QStringLiteral("false");
    reopened.setValue(key, invalid);
    require(load(reopened) == legacy, "Wrong field type must fall back as a whole");
    return EXIT_SUCCESS;
}
