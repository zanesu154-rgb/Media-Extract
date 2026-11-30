#include "../src/application/BatchUrlInput.h"
#include <iostream>
int main()
{
    int checks = 0, failures = 0;
    const auto check = [&](bool ok) { ++checks; if (!ok) ++failures; };
    check(parseBatchUrlInput("").urls.isEmpty());
    check(parseBatchUrlInput(" \n\t\r\n").ignoredNonemptyLines == 0);
    const auto mixed = parseBatchUrlInput(" ignored\r\n HTTPS://example.invalid/a \r\n\nftp://bad\nhttp://example.invalid/b\nHTTPS://example.invalid/a");
    check(mixed.urls == QStringList{"HTTPS://example.invalid/a", "http://example.invalid/b", "HTTPS://example.invalid/a"});
    check(mixed.ignoredNonemptyLines == 2);
    check(parseBatchUrlInput("http://").urls == QStringList{"http://"}); // legacy prefix-only rule
    check(parseBatchUrlInput("https://a https://b").urls.size() == 1); // one line, no whitespace splitting
    check(parseBatchUrlInput("prefix https://a").urls.isEmpty());
    check(parseBatchUrlInput("prefix https://a").ignoredNonemptyLines == 1);
    auto snapshot = parseBatchUrlInput("https://example.invalid/a");
    snapshot.urls.clear();
    check(parseBatchUrlInput("https://example.invalid/a").urls.size() == 1);
    std::cout << "BatchUrlInput: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
