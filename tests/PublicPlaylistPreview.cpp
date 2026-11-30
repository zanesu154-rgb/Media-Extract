#include "../core/YtDlpDownloadEngine.h"
#include "../src/infrastructure/ytdlp/OfflinePlaylistEngineGate.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTimer>
#include <QVariant>
#include <QVBoxLayout>
#include <QWidget>
#include <functional>
#include <iostream>
#include <memory>
#include <utility>

namespace
{
constexpr int previewLimit = 2;
constexpr auto directoryEntries = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System;

enum class LaunchMode { Preview, DownloadTest };

QString confirmationText(int position, LaunchMode mode = LaunchMode::Preview)
{
    return (mode == LaunchMode::DownloadTest ? QStringLiteral("列表实下载选流：位置 %1 已确认格式。") :
        QStringLiteral("列表模拟选流：位置 %1 已确认格式。")).arg(position);
}

QString emptyDirectoryPath(const QString& path)
{
    if (path.isEmpty())
        return {};
    const QDir directory(path);
    if (!directory.exists() || !directory.isReadable() || !directory.isEmpty(directoryEntries))
        return {};
    return directory.canonicalPath();
}

class PublicPlaylistPreview final : public QWidget
{
public:
    using Launch = std::function<void(const DownloadOptions&)>;
    using Cancel = std::function<void()>;

    // The offline self-test substitutes the engine at the point of dispatch.
    explicit PublicPlaylistPreview(LaunchMode mode, Launch testLaunch = {}, Cancel testCancel = {})
        : m_mode(mode), m_testLaunch(std::move(testLaunch)), m_testCancel(std::move(testCancel))
    {
        setWindowTitle(isDownloadTest() ? QStringLiteral("公开播放列表 · 实际下载测试") :
            QStringLiteral("公开播放列表 · 模拟选流预览"));
        resize(520, isDownloadTest() ? 380 : 320);

        auto* layout = new QVBoxLayout(this);
        auto* summary = new QLabel(isDownloadTest() ? QStringLiteral(
            "请手动粘贴一个公开且无需登录的 HTTPS 播放列表链接，并选择已有的空目录。确认后将匿名联网，"
            "仅下载前两项的视频流（无音频），实际写入所选目录。失败或取消时保留已有文件。") : QStringLiteral(
            "请手动粘贴一个公开且无需登录的 HTTPS 播放列表链接。确认后才会联网，"
            "仅模拟前两项的仅视频选流，不执行媒体下载。"), this);
        summary->setWordWrap(true);
        layout->addWidget(summary);

        auto* inputLabel = new QLabel(QStringLiteral("公开播放列表链接（输入已遮蔽）"), this);
        m_input = new QLineEdit(this);
        m_input->setEchoMode(QLineEdit::Password);
        m_input->setPlaceholderText(QStringLiteral("在此粘贴链接"));
        inputLabel->setBuddy(m_input);
        layout->addWidget(inputLabel);
        layout->addWidget(m_input);

        if (isDownloadTest())
        {
            auto* directoryRow = new QHBoxLayout;
            m_chooseDirectory = new QPushButton(QStringLiteral("选择已有的空目录…"), this);
            m_directoryDisplay = new QLineEdit(this);
            m_directoryDisplay->setReadOnly(true);
            m_directoryDisplay->setAccessibleName(QStringLiteral("下载测试输出目录"));
            m_directoryDisplay->setPlaceholderText(QStringLiteral("尚未选择目录"));
            directoryRow->addWidget(m_chooseDirectory);
            directoryRow->addWidget(m_directoryDisplay, 1);
            layout->addLayout(directoryRow);
            connect(m_chooseDirectory, &QPushButton::clicked, this, &PublicPlaylistPreview::chooseDirectory);
        }

        auto* actions = new QHBoxLayout;
        m_preview = new QPushButton(isDownloadTest() ? QStringLiteral("开始实下载测试…") :
            QStringLiteral("预览选流…"), this);
        m_cancel = new QPushButton(isDownloadTest() ? QStringLiteral("取消下载") : QStringLiteral("取消预览"), this);
        actions->addWidget(m_preview);
        actions->addWidget(m_cancel);
        actions->addStretch();
        layout->addLayout(actions);

        m_confirmations = new QPlainTextEdit(this);
        m_confirmations->setReadOnly(true);
        m_confirmations->setAccessibleName(QStringLiteral("条目选流确认"));
        layout->addWidget(m_confirmations, 1);
        m_result = new QLabel(this);
        m_result->setTextFormat(Qt::PlainText);
        m_result->setWordWrap(true);
        layout->addWidget(m_result);

        connect(m_preview, &QPushButton::clicked, this, &PublicPlaylistPreview::askToStart);
        connect(m_cancel, &QPushButton::clicked, this, &PublicPlaylistPreview::requestCancel);
        updateControls();
    }

    ~PublicPlaylistPreview() override
    {
        // Keep the private directory alive until the engine (and its process) is gone.
        if (m_engine)
            m_engine->disconnect(this);
    }

protected:
    void closeEvent(QCloseEvent* event) override
    {
        if (m_active)
        {
            event->ignore();
            m_closeRequested = true;
            requestCancel();
            return;
        }
        QWidget::closeEvent(event);
    }

private:
    friend int runSelfTest();

    bool isDownloadTest() const { return m_mode == LaunchMode::DownloadTest; }

    void updateControls()
    {
        const bool idle = !m_active && !m_closeRequested;
        m_input->setEnabled(idle);
        m_preview->setEnabled(idle);
        m_cancel->setEnabled(m_active && !m_cancelling);
        if (m_chooseDirectory)
            m_chooseDirectory->setEnabled(idle);
    }

    void chooseDirectory()
    {
        QFileDialog dialog(this, QStringLiteral("选择已有的空目录"));
        dialog.setFileMode(QFileDialog::Directory);
        dialog.setOptions(QFileDialog::ShowDirsOnly | QFileDialog::ReadOnly);
        if (dialog.exec() == QDialog::Accepted && !dialog.selectedFiles().isEmpty())
            selectDirectory(dialog.selectedFiles().constFirst());
    }

    void selectDirectory(const QString& path)
    {
        m_directory = emptyDirectoryPath(path);
        m_directoryDisplay->setText(QDir::toNativeSeparators(m_directory));
        m_result->setText(m_directory.isEmpty() ?
            QStringLiteral("未开始：请选择一个已有的空目录（含隐藏文件和子目录均不允许）。") : QString{});
    }

    void askToStart()
    {
        if (m_active || m_closeRequested)
            return;

        m_confirmations->clear();
        const QString url = m_input->text().trimmed();
        if (!YtDlpAdapter::isPublicPlaylistPreviewUrl(url))
        {
            m_result->setText(QStringLiteral("未开始：请粘贴一个有效的公开 HTTPS 播放列表链接。"));
            return;
        }

        const QString directory = m_directory;
        if (isDownloadTest() && (directory.isEmpty() || emptyDirectoryPath(directory) != directory))
        {
            m_result->setText(QStringLiteral("未开始：请选择一个已有的空目录（含隐藏文件和子目录均不允许）。"));
            return;
        }

        m_result->clear();
        QMessageBox confirm(QMessageBox::Question,
            isDownloadTest() ? QStringLiteral("确认实际下载") : QStringLiteral("确认联网预览"),
            isDownloadTest() ? QStringLiteral(
                "是否允许 yt-dlp 匿名联网，下载列表前两项的视频流（无音频）？这会实际写入以下目录，"
                "失败或取消时不会自动删除已写入的文件。\n\n%1").arg(QDir::toNativeSeparators(directory)) :
            QStringLiteral("是否允许将刚输入的链接交给 yt-dlp 联网访问？仅模拟前两个列表条目的仅视频选流，"
                "不使用已保存的登录凭证，也不执行媒体下载。"), QMessageBox::Yes | QMessageBox::No, this);
        confirm.setTextFormat(Qt::PlainText);
        confirm.button(QMessageBox::Yes)->setText(isDownloadTest() ? QStringLiteral("确认联网并写入文件") :
            QStringLiteral("确认联网预览"));
        confirm.button(QMessageBox::No)->setText(isDownloadTest() ? QStringLiteral("不下载") : QStringLiteral("不联网"));
        confirm.setDefaultButton(QMessageBox::No);
        confirm.setEscapeButton(QMessageBox::No);
        if (confirm.exec() != QMessageBox::Yes)
        {
            m_result->setText(isDownloadTest() ? QStringLiteral("未开始：未授权实际下载。") :
                QStringLiteral("未开始：未授权联网。"));
            return;
        }

        DownloadOptions options;
        options.url = url;
        if (isDownloadTest())
        {
            if (emptyDirectoryPath(directory) != directory)
            {
                m_result->setText(QStringLiteral("未开始：确认后目录已变化或不再为空，请重新选择。"));
                return;
            }
            options.outputDirectory = directory;
            options.formatExpression = QString::fromLatin1(YtDlpAdapter::PublicPlaylistDownloadMarker);
        }
        else
        {
            m_scratch = std::make_unique<QTemporaryDir>();
            if (!m_scratch->isValid())
            {
                m_scratch.reset();
                m_result->setText(QStringLiteral("未开始：无法创建临时目录。"));
                return;
            }
            options.outputDirectory = m_scratch->path();
            options.formatExpression = QString::fromLatin1(YtDlpAdapter::PublicPlaylistPreviewMarker);
        }
        options.mode = DownloadMode::VideoOnly;
        options.mergeAudioVideo = false;
        options.allowPlaylist = true;
        options.playlistLimit = previewLimit;

        m_count = 0;
        m_active = true;
        m_cancelling = false;
        m_input->clear();
        m_result->setText(isDownloadTest() ? QStringLiteral("正在下载前两项的视频流…") :
            QStringLiteral("正在模拟选流…"));
        updateControls();

        if (m_testLaunch)
        {
            m_testLaunch(options);
            return;
        }

        if (!m_engine)
        {
            m_engine = std::make_unique<YtDlpDownloadEngine>();
            connect(m_engine.get(), &YtDlpDownloadEngine::logMessage, this, &PublicPlaylistPreview::recordConfirmation);
            connect(m_engine.get(), &YtDlpDownloadEngine::downloadFinished, this, &PublicPlaylistPreview::finished);
            connect(m_engine.get(), &YtDlpDownloadEngine::downloadFailed, this, &PublicPlaylistPreview::failed);
            connect(m_engine.get(), &YtDlpDownloadEngine::downloadCancelled, this, &PublicPlaylistPreview::cancelled);
        }
        m_engine->startDownload(options);
    }

    void recordConfirmation(const QString& message)
    {
        if (!m_active || m_cancelling || m_count >= previewLimit)
            return;
        static const QRegularExpression previewConfirmation(QStringLiteral(
            R"(\A列表模拟选流：位置 ([12]) 已确认格式 [A-Za-z0-9_.-]{1,128}。\z)"));
        static const QRegularExpression downloadConfirmation(QStringLiteral(
            R"(\A列表实下载选流：位置 ([12]) 已确认格式 [A-Za-z0-9_.-]{1,128}。\z)"));
        const auto match = (isDownloadTest() ? downloadConfirmation : previewConfirmation).match(message);
        if (!match.hasMatch() || match.captured(1).toInt() != m_count + 1)
            return;
        // Only render a fixed template and our counter, not the tool's format ID or log text.
        m_confirmations->appendPlainText(confirmationText(++m_count, m_mode));
    }

    void requestCancel()
    {
        if (!m_active || m_cancelling)
            return;
        m_cancelling = true;
        m_result->setText(isDownloadTest() ? QStringLiteral("正在取消下载…") :
            QStringLiteral("正在取消预览…"));
        updateControls();
        if (m_testLaunch)
        {
            if (m_testCancel)
                m_testCancel();
        }
        else if (m_engine)
            m_engine->cancelDownload();
    }

    bool hasCheckedDownloadOutputs(const QString& outputFile) const
    {
        // The engine emits the last checked file only after verifying both item outputs.
        // Check the directory independently, without displaying file names or deleting anything.
        const QDir directory(m_directory);
        const QFileInfo reported(outputFile);
        if (!directory.isReadable() || directory.canonicalPath() != m_directory ||
            !reported.isAbsolute() || reported.isSymLink() || !reported.isFile())
            return false;
        const auto entries = directory.entryInfoList(directoryEntries);
        if (entries.size() != previewLimit)
            return false;
        bool foundReported = false;
        for (const auto& entry : entries)
        {
            if (!entry.isFile() || entry.isSymLink() || entry.size() <= 0)
                return false;
            foundReported |= entry == reported;
        }
        return foundReported;
    }

    void finished(const QString& outputFile)
    {
        if (!m_active)
            return;
        if (isDownloadTest())
        {
            if (m_cancelling)
                cancelled();
            else if (m_count != previewLimit || !hasCheckedDownloadOutputs(outputFile))
                settle(QStringLiteral("下载测试失败：未确认两项有效输出，已写入的文件保留。"));
            else
                settle(QStringLiteral("下载测试完成：已确认两项选流并检查两个输出文件。"));
            return;
        }
        const QDir scratch(m_scratch->path());
        if (!outputFile.isEmpty() || !scratch.exists() || !scratch.isEmpty(directoryEntries))
        {
            settle(QStringLiteral("预览异常：出现非预期输出，未将本次标记为成功。"));
            return;
        }
        if (m_count != previewLimit)
        {
            settle(QStringLiteral("预览失败：未收到两项模拟选流确认。"));
            return;
        }
        settle(QStringLiteral("预览完成：已确认两项模拟选流，未生成媒体输出。"));
    }

    void failed(const QString&)
    {
        settle(isDownloadTest() ? QStringLiteral("下载测试失败：本次下载未正常完成，已写入的文件保留。") :
            QStringLiteral("预览失败：本次模拟选流未正常完成。"));
    }

    void cancelled()
    {
        settle(isDownloadTest() ? QStringLiteral("下载测试已取消，已写入的文件保留。") :
            QStringLiteral("预览已取消。"));
    }

    void settle(const QString& result)
    {
        if (!m_active)
            return;
        m_active = false;
        m_cancelling = false;
        m_scratch.reset();
        m_result->setText(result);
        updateControls();
        if (m_closeRequested)
            QTimer::singleShot(0, this, [this] { close(); });
    }

    const LaunchMode m_mode;
    QString m_directory;
    QLineEdit* m_input = nullptr;
    QLineEdit* m_directoryDisplay = nullptr;
    QPushButton* m_chooseDirectory = nullptr;
    QPushButton* m_preview = nullptr;
    QPushButton* m_cancel = nullptr;
    QPlainTextEdit* m_confirmations = nullptr;
    QLabel* m_result = nullptr;
    Launch m_testLaunch;
    Cancel m_testCancel;
    int m_count = 0;
    bool m_active = false;
    bool m_cancelling = false;
    bool m_closeRequested = false;
    std::unique_ptr<QTemporaryDir> m_scratch;
    std::unique_ptr<YtDlpDownloadEngine> m_engine;
};

int runSelfTest()
{
    int starts = 0;
    int cancels = 0;
    bool validOptions = false;
    const QString link = QStringLiteral("https://example.com/playlist?list=test-only");
    PublicPlaylistPreview window(LaunchMode::Preview, [&](const DownloadOptions& options) {
        ++starts;
        validOptions = options.url == link && QDir(options.outputDirectory).exists() &&
            options.formatExpression == QStringLiteral("r08-public-playlist-preview") &&
            options.mode == DownloadMode::VideoOnly && options.allowPlaylist && options.playlistLimit == 2 &&
            !options.mergeAudioVideo && options.cookieFile.isEmpty() && options.cookieBrowser.isEmpty() &&
            !options.requireCookieFile;
    }, [&] { ++cancels; });
    const auto check = [](bool ok, const char* context) {
        if (!ok)
            std::cerr << "FAIL: " << context << '\n';
        return ok;
    };

    if (!check(!window.m_engine && !window.m_scratch && !window.m_cancel->isEnabled() &&
        window.m_input->echoMode() == QLineEdit::Password, "idle and masked before user action")) return 1;
    window.m_input->setText(QStringLiteral("not a URL"));
    window.m_preview->click();
    if (!check(starts == 0 && !window.m_scratch, "invalid input rejected before dispatch")) return 1;

    const auto clickAndAnswer = [](PublicPlaylistPreview& target, QMessageBox::StandardButton button,
        std::function<void(const QMessageBox&)> observe = {}) {
        QTimer click;
        click.setSingleShot(true);
        QObject::connect(&click, &QTimer::timeout, &target, [&] {
            if (auto* dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
            {
                if (observe)
                    observe(*dialog);
                dialog->button(button)->click();
            }
        });
        // If the dialog cannot be observed, don't hang in a test runner.
        QTimer guard;
        guard.setSingleShot(true);
        QObject::connect(&guard, &QTimer::timeout, &target, [] {
            if (auto* dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
                dialog->reject();
        });
        guard.start(1000);
        click.start(0);
        target.m_preview->click();
    };
    const auto answer = [&](QMessageBox::StandardButton button) { clickAndAnswer(window, button); };
    window.m_input->setText(link);
    answer(QMessageBox::No);
    if (!check(starts == 0 && !window.m_scratch && window.m_result->text() ==
        QStringLiteral("未开始：未授权联网。"), "declining confirmation makes no request")) return 1;
    answer(QMessageBox::Yes);
    if (!check(starts == 1 && validOptions && !window.m_engine && window.m_input->text().isEmpty() &&
        window.m_cancel->isEnabled() && !window.m_preview->isEnabled(), "confirmed request and controls")) return 1;

    window.recordConfirmation(link);
    window.recordConfirmation(QStringLiteral("列表模拟选流：位置 1 已确认格式 301。\n") + link);
    window.recordConfirmation(QStringLiteral("列表模拟选流：位置 2 已确认格式 302。"));
    if (!check(window.m_confirmations->toPlainText().isEmpty(), "reject raw, appended, and out-of-order text")) return 1;
    window.recordConfirmation(QStringLiteral("列表模拟选流：位置 1 已确认格式 301。"));
    window.recordConfirmation(QStringLiteral("列表模拟选流：位置 2 已确认格式 302。"));
    window.finished(QString{});
    if (!check(window.m_confirmations->toPlainText() == confirmationText(1) + u'\n' + confirmationText(2) &&
        window.m_result->text() == QStringLiteral("预览完成：已确认两项模拟选流，未生成媒体输出。") &&
        !window.m_active && !window.m_scratch, "show only fixed confirmations and verified success")) return 1;

    window.m_input->setText(link);
    answer(QMessageBox::Yes);
    window.finished(link);
    if (!check(starts == 2 && !window.m_active && window.m_result->text() ==
        QStringLiteral("预览异常：出现非预期输出，未将本次标记为成功。"), "unexpected output path is not echoed")) return 1;

    window.m_input->setText(link);
    answer(QMessageBox::Yes);
    window.m_cancel->click();
    window.m_cancel->click();
    window.recordConfirmation(QStringLiteral("列表模拟选流：位置 1 已确认格式 301。"));
    if (!check(starts == 3 && cancels == 1 && window.m_active && !window.m_cancel->isEnabled() &&
        window.m_confirmations->toPlainText().isEmpty(), "cancel once and ignore queued confirmations")) return 1;
    window.cancelled();
    if (!check(!window.m_active && !window.m_scratch && window.m_preview->isEnabled(), "cancel completion restores idle")) return 1;

    window.m_input->setText(link);
    answer(QMessageBox::Yes);
    window.failed(link);
    if (!check(starts == 4 && !window.m_active && window.m_result->text() ==
        QStringLiteral("预览失败：本次模拟选流未正常完成。"), "raw failure is replaced with fixed text")) return 1;

    int downloadStarts = 0;
    int downloadCancels = 0;
    bool validDownloadOptions = false;
    bool noDefault = false;
    QTemporaryDir output;
    QTemporaryDir nonempty;
    QTemporaryDir changedDuringConfirmation;
    QTemporaryDir canceledOutput;
    QTemporaryDir failedOutput;
    if (!check(output.isValid() && nonempty.isValid() && changedDuringConfirmation.isValid() &&
        canceledOutput.isValid() && failedOutput.isValid(), "download self-test directories")) return 1;
    const auto writeFixture = [](const QString& path) {
        QFile file(path);
        return file.open(QIODevice::WriteOnly | QIODevice::NewOnly) && file.write("fake", 4) == 4 && file.flush();
    };
    QString expectedDirectory;
    PublicPlaylistPreview download(LaunchMode::DownloadTest, [&](const DownloadOptions& options) {
        ++downloadStarts;
        validDownloadOptions = options.url == link && options.outputDirectory == expectedDirectory &&
            options.formatExpression == QString::fromLatin1(YtDlpAdapter::PublicPlaylistDownloadMarker) &&
            options.mode == DownloadMode::VideoOnly && options.allowPlaylist && options.playlistLimit == 2 &&
            !options.mergeAudioVideo && options.cookieFile.isEmpty() && options.cookieBrowser.isEmpty() &&
            !options.requireCookieFile;
    }, [&] { ++downloadCancels; });
    const auto selectFixture = [&](const QTemporaryDir& dir) {
        expectedDirectory = QDir(dir.path()).canonicalPath();
        download.selectDirectory(dir.path());
        download.m_input->setText(link);
    };
    const auto downloadConfirmation = [&](QMessageBox::StandardButton button) {
        clickAndAnswer(download, button);
    };
    if (!check(download.windowTitle() != window.windowTitle() && download.m_chooseDirectory &&
        download.m_directoryDisplay->isReadOnly() && !window.m_chooseDirectory && !download.m_engine,
        "distinct download-test window, manual directory and no engine at startup")) return 1;
    selectFixture(output);
    clickAndAnswer(download, QMessageBox::No, [&](const QMessageBox& dialog) {
        noDefault = dialog.defaultButton() == dialog.button(QMessageBox::No) &&
            dialog.escapeButton() == dialog.button(QMessageBox::No) &&
            dialog.text().contains(QDir::toNativeSeparators(expectedDirectory));
    });
    if (!check(noDefault && downloadStarts == 0 && QDir(output.path()).isEmpty(directoryEntries) &&
        download.m_result->text() == QStringLiteral("未开始：未授权实际下载。"),
        "No is default and escape, decline launches nothing and writes nothing")) return 1;

    const auto hiddenFile = QDir(nonempty.path()).filePath(QStringLiteral(".existing"));
    if (!check(writeFixture(hiddenFile), "create existing fixture")) return 1;
    selectFixture(nonempty);
    downloadConfirmation(QMessageBox::Yes);
    if (!check(downloadStarts == 0 && download.m_directory.isEmpty() && QFileInfo(hiddenFile).size() == 4,
        "reject nonempty directory and keep existing file")) return 1;

    selectFixture(changedDuringConfirmation);
    const auto interveningFile = QDir(expectedDirectory).filePath(QStringLiteral(".intervening"));
    bool changed = false;
    clickAndAnswer(download, QMessageBox::Yes, [&](const QMessageBox&) { changed = writeFixture(interveningFile); });
    if (!check(changed && downloadStarts == 0 && QFileInfo(interveningFile).size() == 4 &&
        download.m_result->text() == QStringLiteral("未开始：确认后目录已变化或不再为空，请重新选择。"),
        "validate directory again after confirmation and keep intervening file")) return 1;

    selectFixture(output);
    downloadConfirmation(QMessageBox::Yes);
    if (!check(downloadStarts == 1 && validDownloadOptions && download.m_active && !download.m_engine &&
        !download.m_scratch && !download.m_chooseDirectory->isEnabled(), "confirmed anonymous download options")) return 1;
    download.recordConfirmation(link);
    download.recordConfirmation(QStringLiteral("列表模拟选流：位置 1 已确认格式 preview-id。"));
    download.recordConfirmation(QStringLiteral("列表实下载选流：位置 1 已确认格式 fake-id-1。\n") + link);
    download.recordConfirmation(QStringLiteral("列表实下载选流：位置 2 已确认格式 fake-id-2。"));
    if (!check(download.m_confirmations->toPlainText().isEmpty(), "download ignores raw, wrong-mode and out-of-order logs")) return 1;
    const auto confirmBothDownloads = [&] {
        download.recordConfirmation(QStringLiteral("列表实下载选流：位置 1 已确认格式 fake-id-1。"));
        download.recordConfirmation(QStringLiteral("列表实下载选流：位置 2 已确认格式 fake-id-2。"));
    };
    confirmBothDownloads();
    const QDir outputDir(expectedDirectory);
    const auto lastOutput = outputDir.filePath(QStringLiteral("second.mp4"));
    if (!check(writeFixture(outputDir.filePath(QStringLiteral("first.mp4"))) && writeFixture(lastOutput),
        "create two fake checked outputs")) return 1;
    download.finished(lastOutput);
    if (!check(download.m_confirmations->toPlainText() == confirmationText(1, LaunchMode::DownloadTest) + u'\n' +
            confirmationText(2, LaunchMode::DownloadTest) &&
        download.m_result->text() == QStringLiteral("下载测试完成：已确认两项选流并检查两个输出文件。") &&
        !download.m_active && outputDir.entryList(directoryEntries).size() == 2,
        "show fixed download completion only after two outputs, and keep both")) return 1;

    selectFixture(failedOutput);
    downloadConfirmation(QMessageBox::Yes);
    confirmBothDownloads();
    const auto firstOnly = QDir(expectedDirectory).filePath(QStringLiteral("first-only.mp4"));
    if (!check(writeFixture(firstOnly), "create one fake checked output")) return 1;
    download.finished(firstOnly);
    if (!check(downloadStarts == 2 && QFileInfo(firstOnly).size() == 4 && !download.m_active &&
        download.m_result->text() == QStringLiteral("下载测试失败：未确认两项有效输出，已写入的文件保留。"),
        "refuse false completion on one output and keep that output")) return 1;

    selectFixture(canceledOutput);
    downloadConfirmation(QMessageBox::Yes);
    const auto partial = QDir(expectedDirectory).filePath(QStringLiteral("partial.mp4.part"));
    if (!check(writeFixture(partial), "create fake partial output")) return 1;
    download.m_cancel->click();
    download.m_cancel->click();
    download.cancelled();
    if (!check(downloadStarts == 3 && downloadCancels == 1 && !download.m_active &&
        download.m_chooseDirectory->isEnabled() && QFileInfo(partial).size() == 4 &&
        download.m_result->text() == QStringLiteral("下载测试已取消，已写入的文件保留。"),
        "cancel once and preserve partial output")) return 1;

    QTemporaryDir engineFailureOutput;
    if (!check(engineFailureOutput.isValid(), "engine failure fixture directory")) return 1;
    selectFixture(engineFailureOutput);
    downloadConfirmation(QMessageBox::Yes);
    const auto recovered = QDir(expectedDirectory).filePath(QStringLiteral("keep.mp4"));
    if (!check(writeFixture(recovered), "create fake output before failure")) return 1;
    download.failed(link);
    if (!check(downloadStarts == 4 && !download.m_active && QFileInfo(recovered).size() == 4 &&
        download.m_result->text() == QStringLiteral("下载测试失败：本次下载未正常完成，已写入的文件保留。"),
        "engine failure keeps output and replaces raw errors with fixed text")) return 1;

    std::cout << "PASS: public playlist preview and download test GUI (offline)\n";
    return 0;
}
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    const auto args = app.arguments().mid(1);
    if (args == QStringList{QStringLiteral("--self-test")})
        return runSelfTest();

    auto mode = LaunchMode::Preview;
#ifndef NDEBUG
    if (args == QStringList{QStringLiteral("--download-test")})
        mode = LaunchMode::DownloadTest;
    else
#endif
    if (!args.isEmpty())
        return 2;

    if (mode == LaunchMode::DownloadTest)
        app.setProperty("r08PublicPlaylistDownload", true);
    else
        app.setProperty("r08PublicPlaylistPreview", true);
    PublicPlaylistPreview window(mode);
    window.show();
    return app.exec();
}
