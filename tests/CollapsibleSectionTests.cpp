#include "../src/presentation/CollapsibleSection.h"
#include <QApplication>
#include <QTableWidget>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QComboBox>
#include <QCheckBox>
#include <QLineEdit>
#include <QSpinBox>
#include <iostream>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    int checks = 0, failures = 0;
    const auto check = [&](bool ok) { ++checks; if (!ok) { ++failures; std::cout << "FAIL " << checks << '\n'; } };
    QScrollArea scroll;
    scroll.setWidgetResizable(true);
    auto* page = new QWidget;
    auto* outer = new QVBoxLayout(page);
    auto* section = new CollapsibleSection(QStringLiteral("专业格式信息"), page);
    auto* content = new QVBoxLayout(section->content());
    auto* recommend = new QPushButton(QStringLiteral("自动选择最佳格式"));
    auto* table = new QTableWidget(2, 16);
    table->setMinimumHeight(300);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setItem(0, 0, new QTableWidgetItem("first"));
    table->setItem(1, 0, new QTableWidgetItem("second"));
    content->addWidget(recommend); content->addWidget(table);
    outer->addWidget(section);
    auto* summary = new QLabel(QStringLiteral("当前格式：second"));
    outer->addWidget(summary);
    scroll.setWidget(page); scroll.resize(900, 600); scroll.show(); app.processEvents();
    auto* toggle = section->toggleButton();
    check(!toggle->isChecked() && section->content()->isHidden());
    const auto collapsedIcon = toggle->icon().pixmap(10, 10).toImage();
    check(!collapsedIcon.isNull() && toggle->iconSize() == QSize(10, 10) && summary->isVisible());
    check(toggle->text() == QStringLiteral("专业格式信息"));
    table->selectRow(1);
    const int collapsedHeight = page->sizeHint().height();
    int selectionChanges = 0;
    QObject::connect(table, &QTableWidget::itemSelectionChanged, [&] { ++selectionChanges; });
    toggle->click(); app.processEvents();
    check(toggle->isChecked() && section->content()->isVisible());
    const auto expandedIcon = toggle->icon().pixmap(10, 10).toImage();
    check(!expandedIcon.isNull() && expandedIcon != collapsedIcon);
    check(page->sizeHint().height() > collapsedHeight);
    check(table->rowCount() == 2 && table->selectedItems().size() == 1 && table->currentRow() == 1);
    for (int i = 0; i < 4; ++i) toggle->click();
    app.processEvents();
    check(selectionChanges == 0 && table->currentRow() == 1);
    table->setEnabled(false); recommend->setEnabled(false);
    toggle->click(); toggle->click(); app.processEvents();
    check(toggle->isEnabled() && !table->isEnabled() && !recommend->isEnabled());
    check(table->rowCount() == 2 && table->currentRow() == 1);
    QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(toggle, &enter); app.processEvents();
    check(!toggle->isChecked() && section->content()->isHidden());
    QKeyEvent spaceDown(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier);
    QKeyEvent spaceUp(QEvent::KeyRelease, Qt::Key_Space, Qt::NoModifier);
    QApplication::sendEvent(toggle, &spaceDown); QApplication::sendEvent(toggle, &spaceUp); app.processEvents();
    check(toggle->isChecked() && section->content()->isVisible());
    for (const QSize size : {QSize(900, 600), QSize(420, 220)})
    {
        scroll.resize(size); app.processEvents(); app.processEvents();
        check(summary->geometry().top() > section->geometry().bottom());
        check(page->rect().contains(summary->geometry()));
        toggle->click(); app.processEvents();
        check(summary->isVisible() && section->content()->isHidden());
        toggle->click(); app.processEvents();
        check(table->currentRow() == 1 && !table->isEnabled());
    }
    CollapsibleSection fresh(QStringLiteral("专业格式信息"));
    check(!fresh.toggleButton()->isChecked() && fresh.content()->isHidden());
    auto* advanced = new CollapsibleSection(QStringLiteral("高级选项"), page);
    auto* advancedLayout = new QVBoxLayout(advanced->content());
    auto* fps = new QComboBox; fps->addItem("auto", 0); fps->addItem("60 FPS", 60); fps->setCurrentIndex(1);
    auto* subtitles = new QCheckBox(QStringLiteral("下载字幕")); subtitles->setChecked(true);
    auto* languages = new QLineEdit("zh-Hans");
    auto* limit = new QSpinBox; limit->setRange(0, 9999); limit->setValue(7);
    advancedLayout->addWidget(fps); advancedLayout->addWidget(subtitles);
    advancedLayout->addWidget(languages); advancedLayout->addWidget(limit);
    outer->addWidget(advanced);
    int valueChanges = 0;
    QObject::connect(fps, QOverload<int>::of(&QComboBox::currentIndexChanged), [&](int) { ++valueChanges; });
    QObject::connect(subtitles, &QCheckBox::toggled, [&](bool) { ++valueChanges; });
    QObject::connect(languages, &QLineEdit::textChanged, [&](const QString&) { ++valueChanges; });
    QObject::connect(limit, QOverload<int>::of(&QSpinBox::valueChanged), [&](int) { ++valueChanges; });
    const bool formatOpen = toggle->isChecked();
    check(!advanced->toggleButton()->isChecked() && advanced->content()->isHidden());
    for (int i = 0; i < 6; ++i) advanced->toggleButton()->click();
    check(fps->currentIndex() == 1 && fps->currentData().toInt() == 60);
    check(subtitles->isChecked() && languages->text() == "zh-Hans" && limit->value() == 7);
    check(valueChanges == 0 && toggle->isChecked() == formatOpen);
    fps->setEnabled(false); subtitles->setEnabled(false); languages->setEnabled(false); limit->setEnabled(false);
    advanced->toggleButton()->click(); app.processEvents();
    check(advanced->content()->isVisible() && advanced->toggleButton()->isEnabled());
    check(!fps->isEnabled() && !subtitles->isEnabled() && !languages->isEnabled() && !limit->isEnabled());
    check(valueChanges == 0);
    toggle->click(); check(advanced->toggleButton()->isChecked());
    advanced->toggleButton()->click();
    // Simulate loading an existing non-secret setting while hidden: must not reveal/reset it.
    fps->setCurrentIndex(0); subtitles->setChecked(false); languages->setText("en"); limit->setValue(0);
    check(advanced->content()->isHidden());
    const int loadedChanges = valueChanges;
    advanced->toggleButton()->click();
    check(fps->currentData().toInt() == 0 && !subtitles->isChecked() && languages->text() == "en" && limit->value() == 0);
    check(valueChanges == loadedChanges);
    check(advanced->toggleButton()->toolTip().contains(QStringLiteral("不重置")));
    std::cout << "CollapsibleSection: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
