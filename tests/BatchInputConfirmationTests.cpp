#include "../src/presentation/BatchInputConfirmation.h"
#include "../src/infrastructure/ytdlp/OptionalPlaylistPublish.h"
#include <QApplication>
#include <QKeyEvent>
#include <QPlainTextEdit>
#include <QLineEdit>
#include <iostream>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    int checks = 0, failures = 0;
    const auto check = [&](bool ok) { ++checks; if (!ok) { ++failures; std::cout << "FAIL " << checks << '\n'; } };
    check(parseHomeUrlInput({}).urls.isEmpty());
    check(parseHomeUrlInput(" \n\t ").ignoredTokens == 0);
    const auto input = parseHomeUrlInput("ignored https://example.invalid/a\nHTTPS://example.invalid/b\thttps://example.invalid/a bad");
    check(input.urls.size() == 3 && input.ignoredTokens == 2);
    check(input.urls.at(0) == input.urls.at(2));
    check(input.urls.at(1) == "HTTPS://example.invalid/b");
    check(parseHomeUrlInput("http:// https://").urls.size() == 2); // legacy prefix-only behavior
    check(parseHomeUrlInput("ftp://example.invalid").ignoredTokens == 1);
    const auto fictional = parseHomeUrlInput("https://example.invalid/?token=FICTIONAL_PRIVATE invalid=FICTIONAL_PRIVATE");
    const auto summary = homeUrlInputSummary(fictional.urls.size(), fictional.ignoredTokens);
    check(!summary.contains("FICTIONAL_PRIVATE") && !summary.contains("example.invalid"));
    BatchInputConfirmation confirm(input.urls.size(), input.ignoredTokens);
    check(confirm.cancelButton->isDefault() && !confirm.startButton->autoDefault());
    check(confirm.startButton->isEnabled());
    check(confirm.findChildren<QPlainTextEdit*>().isEmpty() && confirm.findChildren<QLineEdit*>().isEmpty());
    QString labels;
    for (auto* label : confirm.findChildren<QLabel*>()) { labels += label->text(); check(label->textFormat() == Qt::PlainText); }
    check(labels.contains(QStringLiteral("执行自动项")) && labels.contains(QStringLiteral("精确Format ID")));
    check(!labels.contains("example.invalid") && !labels.contains("FICTIONAL_PRIVATE"));
    confirm.show(); app.processEvents();
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&confirm, &escape); app.processEvents();
    check(!confirm.isVisible() && confirm.result() == QDialog::Rejected);
    confirm.show(); confirm.startButton->setFocus(); app.processEvents();
    QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(&confirm, &enter); app.processEvents();
    check(!confirm.isVisible() && confirm.result() == QDialog::Rejected);
    confirm.show(); confirm.startButton->click();
    check(confirm.result() == QDialog::Accepted && !confirm.isVisible());
    BatchInputConfirmation empty(0, 4);
    check(!empty.startButton->isEnabled() && empty.cancelButton->isDefault());
    empty.startButton->click(); check(empty.result() == QDialog::Rejected);
    empty.show(); empty.cancelButton->click(); check(!empty.isVisible() && empty.result() == QDialog::Rejected);
    BatchInputConfirmation staged(2, -1);
    QString stagedText;
    for (auto* label : staged.findChildren<QLabel*>()) stagedText += label->text();
    check(stagedText.contains(QStringLiteral("本次待执行链接：2")));
    check(!stagedText.contains(QStringLiteral("忽略的非链接片段：0")));
    for (const int exact : {0, 1, 2})
    {
        BatchInputConfirmation mixed(2, -1, nullptr, exact);
        QString text;
        for (auto* label : mixed.findChildren<QLabel*>()) text += label->text();
        check(text.contains(QStringLiteral("精确快照：%1；自动规则：%2").arg(exact).arg(2 - exact)));
        check(mixed.cancelButton->isDefault() && !mixed.startButton->autoDefault());
        check(!text.contains("example.invalid") && !text.contains("FICTIONAL_PRIVATE"));
    }
    check(!staged.findChild<QLabel*>(QStringLiteral("batchPlaylistScope")));
    for (const int limit : {0, 2})
    {
        BatchInputConfirmation playlist(2, -1, nullptr, 1, false, false, limit);
        const auto* scope = playlist.findChild<QLabel*>(QStringLiteral("batchPlaylistScope"));
        check(scope && scope->textFormat() == Qt::PlainText &&
            scope->text().contains(limit == 0 ? QStringLiteral("不限制列表项数") : QStringLiteral("最多处理 2 项")) &&
            scope->text().contains(QStringLiteral("按输入链接计数，不是视频数")));
        check(playlist.startButton->isEnabled() && playlist.findChildren<QCheckBox*>().isEmpty());
        BatchInputConfirmation onlyExact(2, -1, nullptr, 2, false, false, limit);
        check(!onlyExact.findChild<QLabel*>(QStringLiteral("batchPlaylistScope")));
    }
    for (const bool useLogin : {false, true})
    {
        BatchInputConfirmation dialog(1, -1, nullptr, 0, true);
        auto* anonymous = dialog.findChild<QRadioButton*>("batchAnonymous");
        auto* imported = dialog.findChild<QRadioButton*>("batchImportedCookie");
        check(anonymous && imported && anonymous->isChecked() && !imported->isChecked() && dialog.startButton->isEnabled());
        if (!anonymous || !imported) continue;
        if (useLogin) imported->click();
        check(!dialog.useAnonymous() && !dialog.useImportedCookie());
        dialog.startButton->click();
        check(dialog.useAnonymous() == !useLogin && dialog.useImportedCookie() == useLogin);
    }
    BatchInputConfirmation cancelledAnonymous(1, -1, nullptr, 0, true);
    cancelledAnonymous.cancelButton->click();
    check(!cancelledAnonymous.useAnonymous() && !cancelledAnonymous.useImportedCookie());

    for (const bool imported : {true, false})
    {
        const auto unauthorized = [](const BatchInputConfirmation& dialog) {
            return !dialog.useImportedCookie() && !dialog.useFirefox();
        };
        BatchInputConfirmation credentialOffer(2, -1, nullptr, 1, imported, !imported);
        const auto boxes = credentialOffer.findChildren<QCheckBox*>();
        check(boxes.size() == 1);
        if (boxes.size() != 1) continue;
        auto* authorization = boxes.first();
        credentialOffer.show(); app.processEvents();
        check(authorization->isEnabled() && !authorization->isChecked() &&
              !credentialOffer.startButton->isEnabled() && unauthorized(credentialOffer));
        credentialOffer.startButton->click();
        check(credentialOffer.isVisible() && credentialOffer.result() == QDialog::Rejected && unauthorized(credentialOffer));
        authorization->setChecked(true);
        check(credentialOffer.startButton->isEnabled() && unauthorized(credentialOffer));
        authorization->setChecked(false);
        check(!credentialOffer.startButton->isEnabled() && unauthorized(credentialOffer));
        authorization->setChecked(true);
        credentialOffer.cancelButton->click();
        check(!credentialOffer.isVisible() && credentialOffer.result() == QDialog::Rejected && unauthorized(credentialOffer));

        // The main window constructs a new confirmation each time the batch prompt is opened.
        BatchInputConfirmation reopened(2, -1, nullptr, 1, imported, !imported);
        const auto reopenedBoxes = reopened.findChildren<QCheckBox*>();
        check(reopenedBoxes.size() == 1);
        if (reopenedBoxes.size() != 1) continue;
        reopened.show(); app.processEvents();
        check(!reopenedBoxes.first()->isChecked() && !reopened.startButton->isEnabled() && unauthorized(reopened));
        reopenedBoxes.first()->setChecked(true);
        reopened.startButton->click();
        check(!reopened.isVisible() && reopened.result() == QDialog::Accepted &&
              reopened.useImportedCookie() == imported && reopened.useFirefox() == !imported);

        BatchInputConfirmation exactOnly(2, -1, nullptr, 2, imported, !imported);
        check(exactOnly.findChildren<QCheckBox*>().isEmpty() && exactOnly.startButton->isEnabled() && unauthorized(exactOnly));
    }
    for (const bool cancel : {true, false})
    {
        BatchInputConfirmation publicTest(2, -1, nullptr, 0, false, false, 2, true);
        const auto boxes = publicTest.findChildren<QCheckBox*>();
        check(boxes.size() == 1 && !publicTest.startButton->isEnabled() && !publicTest.usePublicBatchTest());
        if (boxes.size() != 1) continue;
        check(!boxes.first()->isChecked());
        boxes.first()->setChecked(true);
        check(publicTest.startButton->isEnabled() && !publicTest.usePublicBatchTest());
        boxes.first()->setChecked(false);
        check(!publicTest.startButton->isEnabled());
        boxes.first()->setChecked(true);
        (cancel ? publicTest.cancelButton : publicTest.startButton)->click();
        check(publicTest.usePublicBatchTest() == !cancel && !publicTest.useImportedCookie() && !publicTest.useFirefox());
    }
    for (const bool cancel : {true, false})
    {
        BatchInputConfirmation trial(2, -1, nullptr, 0, false, false, 2, false, false, true);
        auto* consent = trial.findChild<QCheckBox*>(QStringLiteral("r08HomeTrialConsent"));
        check(consent && !trial.startButton->isEnabled() && !trial.useHomeTrial());
        if (!consent) continue;
        trial.startButton->click();
        check(trial.result() == QDialog::Rejected && !trial.useHomeTrial());
        consent->setChecked(true);
        check(trial.startButton->isEnabled() && !trial.useHomeTrial());
        (cancel ? trial.cancelButton : trial.startButton)->click();
        check(trial.useHomeTrial() == !cancel && !trial.usePublicBatchTest() && !trial.useFirefox() && !trial.useImportedCookie());
    }
    BatchInputConfirmation stagedPublish(2, -1, nullptr, 0, false, false, 2, false, false, true, true);
    auto* publishConsent = stagedPublish.findChild<QCheckBox*>(QStringLiteral("r08HomeTrialConsent"));
    QString publishText;
    for (auto* label : stagedPublish.findChildren<QLabel*>()) publishText += label->text();
    check(publishConsent && !publishConsent->isChecked() && !stagedPublish.startButton->isEnabled() &&
          publishText.contains(QStringLiteral("final")) && publishText.contains(QStringLiteral("同名目标不覆盖")));
    if (publishConsent)
    {
        publishConsent->setChecked(true);
        stagedPublish.cancelButton->click();
        check(!stagedPublish.useHomeTrial());
    }
    for (const bool enable : {false, true})
    {
        BatchInputConfirmation optional(1, -1, nullptr, 0, false, false, 2, false, false, false, true, false, true);
        auto* consent = optional.findChild<QCheckBox*>(QStringLiteral("r08HomeTrialConsent"));
        check(consent && !consent->isChecked() && optional.startButton->isEnabled() && !optional.useHomeTrial());
        if (!consent) continue;
        consent->setChecked(true);
        consent->setChecked(enable);
        check(optional.startButton->isEnabled() && !optional.useHomeTrial());
        optional.startButton->click();
        check(optional.result() == QDialog::Accepted && optional.useHomeTrial() == enable);
    }
    {
        BatchInputConfirmation field(1, -1, nullptr, 0, false, false, 2, false, false, true, true, false, true, true, true);
        auto* consent = field.findChild<QCheckBox*>(QStringLiteral("r08HomeTrialConsent"));
        check(consent && !consent->isChecked() && !field.startButton->isEnabled());
        if (consent)
        {
            consent->setChecked(true);
            consent->setChecked(false);
            check(!field.startButton->isEnabled() && !field.useHomeTrial());
            consent->setChecked(true);
            field.cancelButton->click();
            check(!field.useHomeTrial());
        }
    }
    {
        DownloadOptions options;
        options.mode = DownloadMode::VideoOnly;
        options.allowPlaylist = true;
        options.playlistLimit = 2;
        const QList<PendingDownloadItem> ready{{"https://playlist.example.test/fixture", {}}};
        using YtDlpAdapter::canOfferOptionalPlaylistPublish;
        check(canOfferOptionalPlaylistPublish(options, ready, false));
        check(!canOfferOptionalPlaylistPublish(options, ready, true));
        check(!canOfferOptionalPlaylistPublish(options, {ready.first(), ready.first(), ready.first()}, false));
        check(!canOfferOptionalPlaylistPublish(options, {{"http://playlist.example.test/fixture", {}}}, false));
        options.playlistLimit = 0;
        check(!canOfferOptionalPlaylistPublish(options, ready, false));
        options.playlistLimit = 1;
        check(!canOfferOptionalPlaylistPublish(options, ready, false, true));
        options.playlistLimit = 2;
        check(canOfferOptionalPlaylistPublish(options, ready, false, true));
        check(!canOfferOptionalPlaylistPublish(options, {ready.first(), ready.first()}, false, true));
        options.cookieBrowser = "firefox";
        check(!canOfferOptionalPlaylistPublish(options, ready, false));
        options.cookieBrowser.clear();
        options.writeSubtitles = true;
        check(!canOfferOptionalPlaylistPublish(options, ready, false));
        options.writeSubtitles = false;
        options.mode = DownloadMode::AudioOnly;
        check(!canOfferOptionalPlaylistPublish(options, ready, false));
    }
    BatchInputConfirmation invalidTrial(2, -1, nullptr, 1, false, false, 2, false, false, true);
    check(!invalidTrial.startButton->isEnabled() && !invalidTrial.findChild<QCheckBox*>(QStringLiteral("r08HomeTrialConsent")));
    std::cout << "BatchInputConfirmation: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
