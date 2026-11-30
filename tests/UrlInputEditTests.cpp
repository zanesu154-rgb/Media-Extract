#include "../src/presentation/UrlInputEdit.h"
#include "../src/application/SingleUrlInput.h"
#include <QApplication>
#include <QPushButton>
#include <QVBoxLayout>
#include <iostream>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    int checks = 0, failures = 0;
    const auto check = [&](bool ok) { ++checks; if (!ok) { ++failures; std::cout << "FAIL " << checks << '\n'; } };
    check(singleUrlInput({}).isEmpty());
    check(singleUrlInput(" \n\t ").isEmpty());
    check(singleUrlInput(" \nhttps://example.invalid/one\n ") == "https://example.invalid/one");
    check(singleUrlInput("non-http-token") == "non-http-token");
    for (const auto& separator : {QString(" "), QString("\n"), QString("\t"), QString("\r\n")})
        check(singleUrlInput("https://example.invalid/one" + separator + "https://example.invalid/one").isEmpty());
    QWidget window;
    auto* layout = new QVBoxLayout(&window);
    auto* edit = new UrlInputEdit;
    auto* next = new QPushButton("next");
    layout->addWidget(edit); layout->addWidget(next);
    int inspections = 0;
    edit->inspectRequested = [&] { ++inspections; };
    window.show(); window.activateWindow(); edit->setFocus(); app.processEvents();
    check(edit->height() == 112 && edit->tabChangesFocus());
    edit->setPlainText("https://example.invalid/one");
    edit->moveCursor(QTextCursor::End);
    QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(edit, &enter);
    check(edit->text() == "https://example.invalid/one\n" && inspections == 0);
    for (const int key : {Qt::Key_Return, Qt::Key_Enter})
    {
        QKeyEvent shortcut(QEvent::KeyPress, key, Qt::ControlModifier);
        QApplication::sendEvent(edit, &shortcut);
    }
    check(inspections == 2 && edit->text().endsWith('\n'));
    QKeyEvent repeat(QEvent::KeyPress, Qt::Key_Return, Qt::ControlModifier, {}, true);
    QApplication::sendEvent(edit, &repeat); check(inspections == 2);
    next->setFocus(); app.processEvents();
    QKeyEvent unfocused(QEvent::KeyPress, Qt::Key_Return, Qt::ControlModifier);
    QApplication::sendEvent(edit, &unfocused); check(inspections == 2);
    edit->setFocus(); edit->setEnabled(false); app.processEvents();
    QApplication::sendEvent(edit, &unfocused); check(inspections == 2);
    edit->setEnabled(true); edit->setFocus(); app.processEvents();
    QKeyEvent tab(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
    QApplication::sendEvent(edit, &tab); app.processEvents();
    check(next->hasFocus());
    check(edit->text() == "https://example.invalid/one\n");
    edit->setPlainText("https://example.invalid/one\nhttps://example.invalid/two");
    check(singleUrlInput(edit->text()).isEmpty());
    check(edit->text().contains("\nhttps://example.invalid/two"));
    const QString inspected = "https://example.invalid/original";
    edit->setPlainText("https://example.invalid/later-edit");
    check(inspectedDownloadUrl({}, inspected) == inspected);
    check(inspectedDownloadUrl(" https://example.invalid/canonical ", inspected) == "https://example.invalid/canonical");
    check(inspectedDownloadUrl({}, {}).isEmpty());
    check(inspectedDownloadUrl({}, "first second").isEmpty());
    check(inspectedDownloadUrl({}, inspected) != edit->text());
    std::cout << "UrlInputEdit: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
