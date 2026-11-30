#include "../src/presentation/PendingBatchPanel.h"
#include <QApplication>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <iostream>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    int checks = 0, failures = 0;
    const auto check = [&](bool ok) { ++checks; if (!ok) { ++failures; std::cout << "FAIL " << checks << '\n'; } };
    PendingBatchPanel panel;
    check(panel.urls().isEmpty() && !panel.startButton->isEnabled() && !panel.clearButton->isEnabled());
    check(!panel.append({}));
    const QString a = "https://example.invalid/a?token=FICTIONAL_PRIVATE";
    const QString b = "https://example.invalid/b";
    check(panel.append({a, b, a}));
    check(panel.urls() == QStringList({a, b, a}));
    check(!panel.summary->text().contains("FICTIONAL_PRIVATE") && !panel.summary->text().contains("example.invalid"));
    auto copy = panel.urls(); copy.clear(); check(panel.urls().size() == 3);
    const auto links = [](const QList<PendingDownloadItem>& items) { QStringList result; for (const auto& item : items) result.append(item.url); return result; };
    int requests = 0;
    panel.requestStart = [&](const QList<PendingDownloadItem>& snapshot) {
        ++requests;
        check(links(snapshot) == QStringList({a, b, a}));
        check(!panel.startButton->isEnabled() && !panel.clearButton->isEnabled());
        check(!panel.append({b}));
        panel.clear(); check(panel.urls().size() == 3);
        check(!panel.removeSelected() && !panel.removeButton->isEnabled());
        panel.setExecutionBusy(false); check(!panel.startButton->isEnabled());
        panel.startButton->click();
        return false; // Confirmation cancelled or admission/validation failed.
    };
    panel.table->selectRow(2);
    panel.startButton->click();
    check(requests == 1 && panel.urls().size() == 3 && panel.startButton->isEnabled());
    check(panel.table->selectionModel()->selectedRows().first().row() == 2);
    panel.setExecutionBusy(true);
    check(!panel.append({b}) && !panel.startButton->isEnabled() && !panel.clearButton->isEnabled());
    panel.clear(); check(panel.urls().size() == 3);
    check(!panel.removeSelected() && !panel.removeButton->isEnabled());
    const auto* originalItem = panel.table->item(2, 0);
    panel.startButton->click(); check(requests == 1);
    panel.setExecutionBusy(false);
    check(panel.table->item(2, 0) == originalItem && panel.removeButton->isEnabled());
    panel.requestStart = [&](const QList<PendingDownloadItem>& snapshot) {
        ++requests; check(snapshot.size() == 3);
        panel.setExecutionBusy(true);
        return true; // Registered, even if execution later fails.
    };
    panel.startButton->click();
    check(requests == 2 && panel.urls().isEmpty() && !panel.startButton->isEnabled());
    panel.setExecutionBusy(false);
    check(panel.append({b}));
    int clearPrompts = 0;
    panel.confirmClear = {};
    panel.clearButton->click();
    check(panel.urls() == QStringList{b});
    panel.confirmClear = [&](qsizetype count) {
        ++clearPrompts;
        check(count == 1 && !panel.clearButton->isEnabled() && !panel.startButton->isEnabled());
        check(!panel.append({a}) && !panel.removeSelected() && !panel.toggleAllChecked());
        panel.table->item(0, 2)->setCheckState(Qt::Unchecked);
        check(panel.table->item(0, 2)->checkState() == Qt::Checked);
        panel.clear(); panel.clearButton->click(); panel.startButton->click();
        check(panel.urls() == QStringList{b} && requests == 2);
        return false;
    };
    panel.clearButton->click();
    check(clearPrompts == 1 && panel.urls() == QStringList{b} && panel.clearButton->isEnabled());
    panel.confirmClear = [&](qsizetype) { panel.setExecutionBusy(true); return true; };
    panel.clearButton->click();
    check(panel.urls() == QStringList{b} && !panel.clearButton->isEnabled());
    panel.setExecutionBusy(false);
    panel.confirmClear = [](qsizetype) { return true; };
    panel.clearButton->click();
    check(panel.urls().isEmpty() && !panel.clearButton->isEnabled());
    check(panel.append({a})); panel.requestStart = {};
    panel.startButton->click(); check(panel.urls().size() == 1);
    PendingBatchPanel localFormat;
    const QString malformed = "https://";
    check(localFormat.append({a, malformed, a}));
    localFormat.table->item(1, 2)->setCheckState(Qt::Unchecked);
    localFormat.table->selectRow(1);
    check(localFormat.detail->text().contains(QStringLiteral("本地链接格式：异常")) &&
          localFormat.detail->text().contains(QStringLiteral("未联网检查")));
    localFormat.table->selectRow(2);
    check(localFormat.detail->text().contains(QStringLiteral("本地链接格式：通过")) &&
          localFormat.detail->text().contains(QStringLiteral("无法判断是否可下载")) &&
          !localFormat.detail->text().contains("FICTIONAL_PRIVATE") &&
          !localFormat.detail->text().contains("example.invalid"));
    check(localFormat.urls() == QStringList({a, malformed, a}) &&
          localFormat.table->item(1, 2)->checkState() == Qt::Unchecked);
    int checkRequests = 0;
    localFormat.requestCheck = [&](int row, const QString& url) {
        ++checkRequests;
        check(row == 2 && url == a);
        check(!localFormat.removeSelected());
        localFormat.setExecutionBusy(true);
        localFormat.showCheckResult(row, QStringLiteral("检查中…"));
    };
    localFormat.setExecutionBusy(false);
    localFormat.precheckButton->click();
    check(checkRequests == 1 && !localFormat.precheckButton->isEnabled() && !localFormat.startButton->isEnabled());
    localFormat.showCheckResult(2, QStringLiteral("解析通过；不保证可下载。"));
    localFormat.setExecutionBusy(false);
    localFormat.table->selectRow(0);
    check(localFormat.detail->text().contains(QStringLiteral("未联网检查")) && localFormat.removeSelected());
    localFormat.table->selectRow(1);
    check(localFormat.detail->text().contains(QStringLiteral("解析通过；不保证可下载")) &&
          localFormat.table->item(0, 2)->checkState() == Qt::Unchecked);
    PendingBatchPanel fresh; check(fresh.urls().isEmpty());
    fresh.append({a, b});
    fresh.table->item(1, 2)->setCheckState(Qt::Unchecked);
    bool sawClearDialog = false;
    QTimer::singleShot(0, &fresh, [&] {
        auto* box = fresh.findChild<QMessageBox*>();
        if (!box) return;
        sawClearDialog = true;
        check(box->defaultButton() && box->standardButton(box->defaultButton()) == QMessageBox::No);
        check(box->text().contains(QStringLiteral("全部 2 个")) &&
            !box->text().contains(a) && !box->text().contains(b));
        if (box->defaultButton()) box->defaultButton()->click();
        else box->reject();
    });
    fresh.clearButton->click();
    check(sawClearDialog && fresh.urls() == QStringList({a, b}) &&
        fresh.table->item(1, 2)->checkState() == Qt::Unchecked);
    panel.clear(); check(panel.append({a, b, a}));
    check(panel.table->rowCount() == 3 && panel.table->columnCount() == 3);
    check(!panel.table->isSortingEnabled() && panel.table->editTriggers() == QAbstractItemView::NoEditTriggers);
    for (int row = 0; row < 3; ++row)
    {
        check(panel.table->item(row, 0)->text() == QString::number(row + 1));
        check(panel.table->item(row, 1)->text() == QStringLiteral("自动规则（未检查）"));
        for (int col = 0; col < 3; ++col)
        {
            const auto roles = panel.table->model()->itemData(panel.table->model()->index(row, col));
            for (auto it = roles.cbegin(); it != roles.cend(); ++it)
                check(!it.value().toString().contains("example.invalid") && !it.value().toString().contains("FICTIONAL_PRIVATE"));
        }
    }
    panel.table->selectRow(2); check(panel.removeButton->isEnabled());
    check(panel.removeSelected() && panel.urls() == QStringList({a, b}));
    check(panel.table->rowCount() == 2 && panel.table->selectionModel()->selectedRows().isEmpty() && !panel.removeButton->isEnabled());
    panel.table->selectRow(0); panel.table->clearSelection();
    check(panel.table->currentIndex().isValid() && !panel.removeSelected() && panel.urls().size() == 2);
    panel.table->selectRow(0); panel.removeButton->click();
    check(panel.urls() == QStringList({b}) && panel.table->item(0, 0)->text() == "1");
    panel.table->selectRow(0); panel.removeButton->click();
    check(panel.urls().isEmpty() && panel.table->rowCount() == 0 && !panel.startButton->isEnabled());
    QScrollArea scroll; scroll.setWidgetResizable(true); scroll.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* card = new QWidget; auto* cardLayout = new QVBoxLayout(card); cardLayout->setContentsMargins(24, 18, 24, 18);
    cardLayout->setSizeConstraint(QLayout::SetMinimumSize);
    auto* visual = new PendingBatchPanel(card); cardLayout->addWidget(visual); visual->append({a, b, a});
    scroll.setWidget(card); scroll.show();
    for (const QSize size : {QSize(820, 370), QSize(600, 250)})
    {
        scroll.resize(size); app.processEvents(); app.processEvents();
        check(card->width() <= scroll.viewport()->width());
        check(visual->rect().contains(visual->table->geometry()));
        check(visual->startButton->geometry().bottom() < visual->table->geometry().top());
        scroll.ensureWidgetVisible(visual->removeButton, 0, 0); app.processEvents();
        check(visual->removeButton->isVisible());
    }
    PendingBatchPanel subset;
    subset.append({a, b, a});
    check(subset.table->item(0, 2)->checkState() == Qt::Checked);
    subset.table->item(1, 2)->setCheckState(Qt::Unchecked);
    subset.table->selectRow(1); // Highlight does not opt this unchecked row back in.
    QStringList received;
    subset.requestStart = [&](const QList<PendingDownloadItem>& snapshot) {
        received = links(snapshot);
        subset.table->item(1, 2)->setCheckState(Qt::Checked);
        check(subset.table->item(1, 2)->checkState() == Qt::Unchecked);
        subset.setExecutionBusy(false);
        check(!subset.table->isEnabled());
        return false;
    };
    subset.startButton->click();
    check(received == QStringList({a, a}) && subset.urls().size() == 3);
    check(subset.table->item(1, 2)->checkState() == Qt::Unchecked);
    subset.requestStart = [&](const QList<PendingDownloadItem>& snapshot) {
        check(links(snapshot) == QStringList({a, a})); subset.setExecutionBusy(true); return true;
    };
    subset.startButton->click();
    check(subset.urls() == QStringList({b}) && subset.table->rowCount() == 1);
    check(subset.table->item(0, 2)->checkState() == Qt::Unchecked && !subset.startButton->isEnabled());
    subset.setExecutionBusy(false); check(!subset.startButton->isEnabled() && subset.clearButton->isEnabled());
    subset.table->item(0, 2)->setCheckState(Qt::Checked); check(subset.startButton->isEnabled());
    subset.setExecutionBusy(true); subset.table->item(0, 2)->setCheckState(Qt::Unchecked);
    check(subset.table->item(0, 2)->checkState() == Qt::Checked);
    subset.setExecutionBusy(false);
    subset.append({a}); check(subset.table->item(1, 2)->checkState() == Qt::Checked);
    subset.table->item(0, 2)->setCheckState(Qt::Unchecked);
    subset.table->selectRow(1); subset.removeSelected();
    check(subset.urls() == QStringList({b}) && subset.table->item(0, 2)->checkState() == Qt::Unchecked);
    subset.clear(); check(subset.urls().isEmpty() && subset.table->rowCount() == 0);
    check(!subset.toggleAllChecked() && subset.table->horizontalHeaderItem(2)->text() == QStringLiteral("下载 0/0"));
    subset.append({a,b,a}); subset.table->selectRow(1);
    const auto* preserved = subset.table->item(1,0);
    check(subset.toggleAllChecked() && !subset.startButton->isEnabled());
    check(subset.table->horizontalHeaderItem(2)->text() == QStringLiteral("下载 0/3"));
    check(subset.table->selectionModel()->selectedRows().first().row() == 1 && subset.table->item(1,0) == preserved);
    check(subset.detail->text().contains(QStringLiteral("未勾选")));
    subset.table->horizontalHeader()->sectionClicked(0);
    check(!subset.startButton->isEnabled());
    subset.table->horizontalHeader()->sectionClicked(2);
    check(subset.table->horizontalHeaderItem(2)->text() == QStringLiteral("下载 3/3"));
    for (int row=0;row<3;++row) check(subset.table->item(row,2)->checkState()==Qt::Checked);
    subset.table->item(0,2)->setCheckState(Qt::Unchecked);
    check(subset.table->horizontalHeaderItem(2)->text() == QStringLiteral("下载 2/3"));
    check(subset.toggleAllChecked() && subset.table->item(0,2)->checkState()==Qt::Checked);
    subset.setExecutionBusy(true);
    check(!subset.toggleAllChecked());
    subset.table->horizontalHeader()->sectionClicked(2);
    check(subset.table->horizontalHeaderItem(2)->text() == QStringLiteral("下载 3/3"));
    subset.setExecutionBusy(false);
    subset.requestStart = [&](const QList<PendingDownloadItem>& items) {
        check(links(items)==QStringList({a,b,a}));
        check(!subset.toggleAllChecked());
        subset.setExecutionBusy(false); subset.table->horizontalHeader()->sectionClicked(2);
        check(subset.table->horizontalHeaderItem(2)->text()==QStringLiteral("下载 3/3"));
        return false;
    };
    subset.startButton->click();
    check(subset.urls()==QStringList({a,b,a}) && subset.table->selectionModel()->selectedRows().first().row()==1);
    subset.table->item(1,2)->setCheckState(Qt::Unchecked);
    subset.requestStart = [&](const QList<PendingDownloadItem>& items) { check(links(items)==QStringList({a,a})); return true; };
    subset.startButton->click();
    check(subset.urls()==QStringList({b}) && subset.table->horizontalHeaderItem(2)->text()==QStringLiteral("下载 0/1"));
    std::cout << "PendingBatchPanel: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
