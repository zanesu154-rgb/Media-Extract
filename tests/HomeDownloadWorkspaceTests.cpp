#include "../src/presentation/HomeDownloadWorkspace.h"
#include <QApplication>
#include <QPushButton>
#include <QLabel>
#include <QProgressBar>
#include <QScrollBar>
#include <QStackedWidget>
#include <iostream>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    int checks = 0, failures = 0;
    const auto check = [&](bool ok) { ++checks; if (!ok) { ++failures; std::cout << "FAIL " << checks << '\n'; } };
    auto* content = new QWidget;
    auto* contentLayout = new QVBoxLayout(content);
    for (int i = 0; i < 12; ++i) { auto* label = new QLabel(QString::number(i)); label->setMinimumHeight(100); contentLayout->addWidget(label); }
    auto* controls = new QWidget;
    auto* controlLayout = new QVBoxLayout(controls);
    controlLayout->setContentsMargins(18, 12, 18, 12); controlLayout->setSpacing(8);
    auto* row = new QHBoxLayout;
    auto* start = new QPushButton(QStringLiteral("开始下载"));
    auto* cancel = new QPushButton(QStringLiteral("取消下载"));
    start->setMinimumSize(132, 50); cancel->setMinimumHeight(46);
    start->setStyleSheet("QPushButton { padding: 10px 20px; font-size: 10pt; font-weight: 700; }");
    cancel->setStyleSheet("QPushButton { padding: 10px 20px; font-size: 10pt; }");
    auto* status = new QLabel(QStringLiteral("状态：等待开始")); status->setWordWrap(true);
    status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    row->addWidget(start); row->addWidget(cancel); row->addStretch(); row->addWidget(status, 1); controlLayout->addLayout(row);
    auto* title = new QLabel(QStringLiteral("当前视频：等待开始")); title->setWordWrap(true); title->setMaximumHeight(72);
    title->setTextFormat(Qt::PlainText);
    title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred); controlLayout->addWidget(title);
    auto* progress = new QProgressBar; progress->setMinimumHeight(28); controlLayout->addWidget(progress);
    auto* meta = new QLabel(QStringLiteral("速度：--    剩余时间：--")); controlLayout->addWidget(meta);
    HomeDownloadWorkspace workspace(content, controls);
    workspace.show();
    int starts = 0, cancels = 0;
    QObject::connect(start, &QPushButton::clicked, [&] { ++starts; });
    QObject::connect(cancel, &QPushButton::clicked, [&] { ++cancels; });
    for (const QSize size : {QSize(1120, 540), QSize(820, 370)})
    {
        workspace.resize(size); app.processEvents(); app.processEvents();
        check(workspace.rect().contains(controls->geometry()));
        check(workspace.scroll->geometry().bottom() < controls->geometry().top());
        check(workspace.scroll->viewport()->height() >= 80);
        const auto position = controls->geometry();
        auto* bar = workspace.scroll->verticalScrollBar();
        check(bar->maximum() > 0);
        bar->setValue(bar->maximum()); app.processEvents();
        check(controls->geometry() == position && start->isVisible() && cancel->isVisible());
        title->setText(QString(2048, QChar(0x4e2d))); status->setText(QStringLiteral("状态：正在停止下载，等待用户决定"));
        progress->setValue(42); app.processEvents(); app.processEvents();
        check(workspace.rect().contains(controls->geometry()) && title->height() <= 72);
        check(workspace.scroll->viewport()->height() >= 80);
        check(start->geometry().right() < cancel->geometry().left());
        start->click(); cancel->click(); check(starts == cancels);
        start->setEnabled(false); cancel->setEnabled(false);
        bar->setValue(0); bar->setValue(bar->maximum()); app.processEvents();
        check(!start->isEnabled() && !cancel->isEnabled() && progress->value() == 42);
        start->setEnabled(true); cancel->setEnabled(true);
    }
    check(starts == 2 && cancels == 2);
    check(!workspace.scroll->isAncestorOf(controls));
    check(title->textFormat() == Qt::PlainText);
    QStackedWidget pages;
    auto* pageContent = new QLabel("content");
    auto* pageControls = new QPushButton("controls");
    auto* home = new HomeDownloadWorkspace(pageContent, pageControls);
    pages.addWidget(home); pages.addWidget(new QWidget);
    pages.resize(820, 370); pages.show(); app.processEvents();
    pageControls->setEnabled(false);
    check(pageControls->isVisible());
    pages.setCurrentIndex(1); app.processEvents();
    check(!pageControls->isVisible());
    pages.setCurrentIndex(0); app.processEvents();
    check(pageControls->isVisible() && !pageControls->isEnabled() && pageControls->parentWidget() == home);
    std::cout << "HomeDownloadWorkspace: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
