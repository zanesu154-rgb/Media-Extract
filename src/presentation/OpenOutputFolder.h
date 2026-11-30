#pragma once

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QUrl>

namespace OpenOutputFolder
{
    inline bool available(const QString& path)
    {
        return !path.isEmpty() && QDir::isAbsolutePath(path) && QFileInfo(path).isDir();
    }

    inline void open(QWidget* parent, const QString& path)
    {
        if (!available(path))
        {
            QMessageBox::warning(parent, QStringLiteral("无法打开文件夹"), QStringLiteral("保存目录不存在或不可用。"));
            return;
        }
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(QDir::cleanPath(path))))
            QMessageBox::warning(parent, QStringLiteral("无法打开文件夹"), QStringLiteral("无法启动文件管理器，请手动打开界面显示的目录。"));
    }
}
