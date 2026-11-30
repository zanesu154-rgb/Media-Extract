#include "../src/presentation/PlaylistStartupDefault.h"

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
    using namespace PlaylistStartupDefault;
    QTemporaryDir temp;
    require(temp.isValid(), "Cannot create test directory");
    QSettings settings(temp.filePath("preferences.ini"), QSettings::IniFormat);
    require(load(settings) == Values{} && !settings.contains(key), "Missing preferences must not write a default");

    constexpr auto legacySwitch = "download/allowPlaylist";
    constexpr auto legacyLimit = "download/playlistLimit";
    settings.setValue(legacySwitch, true);
    settings.setValue(legacyLimit, -1);
    require(load(settings) == Values{true, 0}, "Legacy negative limit must clamp to zero");
    settings.setValue(legacyLimit, 10000);
    require(load(settings) == Values{true, 9999}, "Legacy large limit must clamp to the old maximum");
    settings.setValue(legacyLimit, 17);
    const Values legacy{true, 17};
    require(load(settings) == legacy && !settings.contains(key), "Legacy settings must load without backfill");

    const auto allowed = QStringLiteral("allowPlaylist");
    const auto limit = QStringLiteral("playlistLimit");
    settings.setValue(key, QVariantMap{{allowed, false}});
    require(load(settings) == legacy, "An incomplete group must fall back as a whole");
    settings.setValue(key, QVariantMap{{allowed, 0}, {limit, 7}});
    require(load(settings) == legacy, "The switch must be boolean");
    settings.setValue(key, QVariantMap{{allowed, false}, {limit, QStringLiteral("7")}});
    require(load(settings) == legacy, "The limit must be an integer");
    settings.setValue(key, QVariantMap{{allowed, false}, {limit, 10000}});
    require(load(settings) == legacy, "An out-of-range new limit must fall back as a whole");

    constexpr auto unrelated = "download/directory";
    settings.setValue(unrelated, QStringLiteral("synthetic folder"));
    const Values disabled{false, 7};
    require(save(settings, disabled), "Saving a disabled pair failed");
    const auto copy = temp.filePath("independent-read.ini");
    require(QFile::copy(settings.fileName(), copy), "Cannot copy persisted fixture");
    QSettings reopened(copy, QSettings::IniFormat);
    require(load(reopened) == disabled, "An off switch must retain the saved limit on independent read");
    require(reopened.value(legacySwitch).toBool() && reopened.value(legacyLimit).toInt() == 17 &&
        reopened.value(unrelated).toString() == QStringLiteral("synthetic folder"), "Saving must preserve legacy and unrelated values");
    require(!save(reopened, Values{true, -1}) && !save(reopened, Values{true, 10000}) && load(reopened) == disabled,
        "Rejecting invalid values must keep the previous group");
    require(save(reopened, Values{true, 9999}) && load(reopened) == Values{true, 9999}, "Maximum limit must round-trip");
    require(save(reopened, Values{true, 0}) && load(reopened) == Values{true, 0}, "Zero (all) must round-trip");
    return EXIT_SUCCESS;
}
