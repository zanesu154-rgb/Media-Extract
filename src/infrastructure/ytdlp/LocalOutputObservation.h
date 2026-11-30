#pragma once

#include "../../domain/LocalOutputStatus.h"
#include <QDir>
#include <QString>
#include <QStringList>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

namespace LocalOutputObservation
{
#ifdef Q_OS_WIN
    inline bool plainComponent(const QString& name)
    {
        if (name.isEmpty() || name.endsWith(u'.') || name.endsWith(u' ')) return false;
        for (const auto c : name)
            if (c.unicode() < 32 || QStringLiteral("<>:\"|?*").contains(c)) return false;
        const auto stem = name.section(u'.', 0, 0).trimmed().toUpper();
        if (stem == "CON" || stem == "PRN" || stem == "AUX" || stem == "NUL" ||
            stem == "CONIN$" || stem == "CONOUT$") return false;
        return !((stem.startsWith("COM") || stem.startsWith("LPT")) && stem.size() == 4 &&
            QStringLiteral("0123456789\u00b9\u00b2\u00b3").contains(stem.back()));
    }
#endif

    // A metadata snapshot only. This is not an identity check or authorization
    // to use the path later; directory entries can change between calls.
    inline QList<Status> inspect(const QString& savedDirectory, const QStringList& reports)
    {
        QList<Status> result(reports.size(), Status::NotChecked);
#ifdef Q_OS_WIN
        if (reports.isEmpty()) return result;
        const auto saved = QDir::fromNativeSeparators(savedDirectory);
        if (saved.size() < 3 || !QStringLiteral("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz").contains(saved[0]) ||
            saved.mid(1, 2) != ":/" || QDir::cleanPath(saved) != saved) return result;
        auto directory = saved.left(3);
        if (GetDriveTypeW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(directory).utf16())) != DRIVE_FIXED)
            return result;
        for (const auto& component : saved.mid(3).split(u'/', Qt::SkipEmptyParts))
        {
            if (!plainComponent(component)) return result;
            if (!directory.endsWith(u'/')) directory += u'/';
            directory += component;
            const auto attrs = GetFileAttributesW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(directory).utf16()));
            if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY) ||
                (attrs & FILE_ATTRIBUTE_REPARSE_POINT)) return result;
        }
        const auto prefix = directory.endsWith(u'/') ? directory : directory + u'/';
        for (qsizetype i = 0; i < reports.size(); ++i)
        {
            const auto path = QDir::fromNativeSeparators(reports.at(i));
            if (!path.startsWith(prefix)) continue;
            const auto name = path.mid(prefix.size());
            if (name.contains(u'/') || !plainComponent(name)) continue;
            const auto attrs = GetFileAttributesW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(prefix + name).utf16()));
            if (attrs == INVALID_FILE_ATTRIBUTES)
            {
                if (GetLastError() == ERROR_FILE_NOT_FOUND) result[i] = Status::NotFound;
            }
            else if (!(attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE)))
                result[i] = Status::Present;
        }
#else
        Q_UNUSED(savedDirectory);
#endif
        return result;
    }
}
