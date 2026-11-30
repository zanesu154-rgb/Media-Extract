#include "../src/presentation/PostProcessingStartupDefault.h"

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
    using namespace PostProcessingStartupDefault;
    QTemporaryDir temp;
    require(temp.isValid(), "Cannot create test directory");
    QSettings settings(temp.filePath("preferences.ini"), QSettings::IniFormat);
    require(load(settings) == Values{} && !settings.contains(key), "Missing preferences must not write a default");

    settings.setValue("download/embedThumbnail", true);
    settings.setValue("download/embedMetadata", false);
    const Values legacy{true, false};
    require(load(settings) == legacy && !settings.contains(key), "Legacy pair must load without backfill");
    settings.setValue(key, QVariantMap{{QStringLiteral("embedThumbnail"), false}});
    require(load(settings) == legacy, "An incomplete new group must not mix with legacy values");
    settings.setValue("download/allowPlaylist", false);
    require(save(settings, Values{false, true}), "Saving a new pair failed");
    const auto copy = temp.filePath("independent-read.ini");
    require(QFile::copy(settings.fileName(), copy), "Cannot copy persisted fixture");
    QSettings reopened(copy, QSettings::IniFormat);
    require(load(reopened) == Values{false, true}, "Saved pair must override legacy on independent read");
    require(reopened.value("download/embedThumbnail").toBool() && !reopened.value("download/embedMetadata").toBool() &&
        !reopened.value("download/allowPlaylist").toBool(), "Saving must preserve legacy and unrelated values");
    require(save(reopened, Values{}) && load(reopened) == Values{}, "Both explicitly unchecked must override legacy");
    reopened.setValue(key, QVariantMap{{QStringLiteral("embedThumbnail"), false},
                                      {QStringLiteral("embedMetadata"), QStringLiteral("true")}});
    require(load(reopened) == legacy, "Wrong field type must fall back as a whole");
    return EXIT_SUCCESS;
}
