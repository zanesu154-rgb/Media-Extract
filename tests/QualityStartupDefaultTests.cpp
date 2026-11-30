#include "../src/presentation/QualityStartupDefault.h"

#include <QApplication>
#include <QTemporaryDir>
#include <cstdlib>

static void require(bool condition, const char* message)
{
    if (!condition)
        qFatal("%s", message);
}

static void addChoices(QComboBox& combo)
{
    // Deliberately put the automatic entry away from row zero.
    combo.addItem("480", 480);
    combo.addItem("720", 720);
    combo.addItem("Automatic", 0);
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QTemporaryDir temporary;
    require(temporary.isValid(), "Could not create test settings directory");
    const auto file = temporary.filePath("preferences.ini");
    QSettings settings(file, QSettings::IniFormat);
    settings.setValue("download/container", 2);
    QComboBox combo;
    addChoices(combo);
    int changes = 0;
    QObject::connect(&combo, &QComboBox::currentIndexChanged, &combo, [&changes](int) { ++changes; });
    using namespace QualityStartupDefault;
    restore(settings, combo);
    require(combo.currentData().toInt() == 0 && changes == 0, "Missing key must silently restore automatic");
    require(!settings.contains(key), "Loading a missing key must not save it");

    combo.setCurrentIndex(combo.findData(720));
    require(changes == 1 && !settings.contains(key), "Session change must not write the setting");
    require(save(settings, combo), "Explicit save failed");
    require(changes == 1, "Saving must not change the active selection");
    combo.setCurrentIndex(combo.findData(480));

    QSettings reopened(file, QSettings::IniFormat);
    QComboBox nextSession;
    nextSession.addItem("Automatic", 0);
    nextSession.addItem("480", 480);
    nextSession.addItem("720", 720);
    restore(reopened, nextSession);
    require(nextSession.currentData().toInt() == 720 && reopened.value(key).toInt() == 720,
        "Restore must use the saved height, not the last session value or original row");
    require(reopened.value("download/container").toInt() == 2, "Unrelated setting changed");

    nextSession.setCurrentIndex(-1);
    require(!save(reopened, nextSession) && reopened.value(key).toInt() == 720,
        "A missing selection must not overwrite the default");
    nextSession.setCurrentIndex(nextSession.findData(0));
    require(save(reopened, nextSession) && reopened.value(key).toInt() == 0,
        "Automatic must be explicitly savable");
    for (const QString& invalid : {QStringLiteral("bad"), QStringLiteral("999"), QStringLiteral("-1")})
    {
        reopened.setValue(key, invalid);
        nextSession.setCurrentIndex(nextSession.findData(480));
        restore(reopened, nextSession);
        require(nextSession.currentData().toInt() == 0 && reopened.value(key).toString() == invalid,
            "Invalid or unavailable height must fall back without rewriting the preference");
    }
    return EXIT_SUCCESS;
}
