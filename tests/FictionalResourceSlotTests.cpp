#include "FictionalResourceSlot.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QDir>
#include <iostream>
#include <stdexcept>
#include <type_traits>
static_assert(!std::is_move_constructible_v<FictionalResourceSlot>);
int main(int argc, char** argv) try
{
    QCoreApplication app(argc, argv);
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* text)
    { ++checks; if (!ok) { ++failures; std::cout << "FAIL: " << text << '\n'; } };
    QTemporaryDir dir(QDir::tempPath() + "/dsh-handoff-fictional-XXXXXX");
    if (!dir.isValid()) throw std::runtime_error("test directory failed");
    dir.setAutoRemove(false);
    std::cout << "Probe directory (retained on failure): " << dir.path().toStdString() << '\n';
    const auto path = QDir::toNativeSeparators(dir.filePath("fictional.bin")).toStdWString();
    const auto directory = QDir::toNativeSeparators(dir.path()).toStdWString();
    FictionalResourceSlot slot, other;
    const auto registration = QUuid::createUuid();
    const auto cancelled = slot.reserve(registration).value();
    check(slot.cancelReservation(cancelled), "cancel before creation");
    const auto ticket = slot.reserve(registration).value();
    check(ticket.generation == cancelled.generation + 1, "new reservation generation");
    check(!slot.beginCreation(cancelled) && !slot.cancelReservation(cancelled), "old ticket rejected");
    check(!slot.reserve(registration), "reserved slot cannot be overwritten");
    check(slot.beginCreation(ticket), "begin creation before IO");
    check(!slot.cancelReservation(ticket) && !slot.retire(ticket, true), "creation cannot be forgotten");
    const auto foreign = other.reserve(registration).value();
    {
        auto local = std::make_unique<OwnedFictionalFile>(registration); // Allocate BEFORE file IO.
        check(!local->valid() && !local->creationFailedWithoutHandle(), "preallocated object has no resource or failure");
        if (!local->create(path) || !local->writeFictional()) throw std::runtime_error("fictional file creation failed");
        check(!local->create(path), "create invoked only once");
        FictionalResourceSlot collisionSlot;
        const auto collisionRegistration = QUuid::createUuid();
        const auto collisionTicket = collisionSlot.reserve(collisionRegistration).value();
        auto collision = std::make_unique<OwnedFictionalFile>(collisionRegistration);
        check(collisionSlot.beginCreation(collisionTicket), "collision reservation begins before IO");
        check(!collision->create(path) && collision->creationFailedWithoutHandle() &&
              (collision->creationError() == ERROR_FILE_EXISTS || collision->creationError() == ERROR_ALREADY_EXISTS),
              "collision creates no owned file handle");
        check(!collisionSlot.handoff(collisionTicket, collision) && collision,
              "ordinary handoff refuses failed creation without consuming");
        check(collisionSlot.handoffCreationFailure(collisionTicket, collision) && !collision &&
              collisionSlot.state() == FictionalResourceSlot::State::NoFileCreated, "failed creation record handed off");
        check(!collisionSlot.retryCleanup(collisionTicket), "failed creation never deletes colliding path");
        check(!collisionSlot.retire(collisionTicket, false), "external obligations gate failed record retirement");
        check(collisionSlot.retire(collisionTicket, true) && local->valid(),
              "no-file record retires without touching original owner");
        const auto original = local.get();
        std::unique_ptr<OwnedFictionalFile> missing;
        check(!slot.handoff(ticket, missing), "null handoff source rejected");
        check(!slot.handoffCreationFailure(ticket, local) && local.get() == original,
              "successful created object cannot claim no file");
        check(!slot.handoff(foreign, local) && local.get() == original, "foreign ticket failure preserves owner");
        check(!slot.handoff(cancelled, local) && local.get() == original, "old ticket failure preserves owner");
        if (!SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY)) throw std::runtime_error("readonly setup failed");
        check(!local->markAndClose() && local->valid(), "local cleanup failed retains handle");
        check(slot.handoff(ticket, local) && !local, "explicit handoff consumes only on success");
        check(slot.state() == FictionalResourceSlot::State::Held, "custodian owns resource");
    }
    check(!slot.retryCleanup(ticket) && slot.state() == FictionalResourceSlot::State::CleanupBlocked &&
          slot.cleanupError() == ERROR_ACCESS_DENIED, "custodian retry keeps blocked resource");
    check(!slot.retire(ticket, true) && !slot.reserve(registration), "blocked custody prevents retirement or reuse");
    if (!SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL)) throw std::runtime_error("restore attribute failed");
    check(slot.retryCleanup(ticket) && slot.state() == FictionalResourceSlot::State::MarkedAndClosed,
          "custodian retries original object after local owner scope ends");
    check(!slot.retire(ticket, false), "missing disappearance attestation keeps record");
    const DWORD attr = GetFileAttributesW(path.c_str());
    const DWORD error = GetLastError();
    const bool gone = attr == INVALID_FILE_ATTRIBUTES && error == ERROR_FILE_NOT_FOUND;
    check(gone, "fixed path gone");
    const bool removed = gone && RemoveDirectoryW(directory.c_str()) != 0;
    check(removed, "empty test directory removed without recursion");
    check(slot.retire(ticket, removed), "retire after external cleanup confirmation");
    const auto next = slot.reserve(registration).value();
    check(next.generation == ticket.generation + 1 && !slot.retryCleanup(ticket) && !slot.retire(ticket, true),
          "old custody ticket cannot affect next reservation");
    check(slot.cancelReservation(next), "unused next reservation cancelled");
    if (!removed) std::cout << "Residual test directory: " << dir.path().toStdString() << '\n';
    for (auto probe : {OwnedFictionalFile::WriteProbe::PartialWrite, OwnedFictionalFile::WriteProbe::FlushFailure})
    {
        QTemporaryDir failedDir(QDir::tempPath() + "/dsh-write-failure-XXXXXX");
        if (!failedDir.isValid()) throw std::runtime_error("write failure directory unavailable");
        failedDir.setAutoRemove(false);
        std::cout << "Probe directory (retained on failure): " << failedDir.path().toStdString() << '\n';
        const auto failedPath = QDir::toNativeSeparators(failedDir.filePath("fictional.bin")).toStdWString();
        const auto failedDirectory = QDir::toNativeSeparators(failedDir.path()).toStdWString();
        FictionalResourceSlot failedSlot;
        const auto id = QUuid::createUuid();
        const auto t = failedSlot.reserve(id).value();
        auto source = std::make_unique<OwnedFictionalFile>(id);
        check(failedSlot.beginCreation(t), "write failure begins before IO");
        if (!source->create(failedPath)) throw std::runtime_error("write failure file creation failed");
        check(!source->writeFictional(probe) && source->valid() &&
              source->writeState() == OwnedFictionalFile::WriteState::Failed,
              "injected write/flush failure retains created object");
        check(source->observedSize() == (probe == OwnedFictionalFile::WriteProbe::PartialWrite ? 5 :
              static_cast<qint64>(sizeof("FICTIONAL-OWNED-RESOURCE"))), "injected path wrote expected fictional length");
        check(!source->writeFictional(), "failed preparation cannot silently retry writes");
        check(!failedSlot.handoffCreationFailure(t, source) && source,
              "created partial object cannot use no-file shortcut");
        std::unique_ptr<OwnedFictionalFile> empty;
        check(!failedSlot.handoff(t, empty), "empty handoff rejected");
        check(failedSlot.handoff(t, source) && !source, "partial object transferred for cleanup not execution");
        check(failedSlot.retryCleanup(t), "partial preparation cleaned via original handle");
        const DWORD a = GetFileAttributesW(failedPath.c_str());
        const DWORD e = GetLastError();
        const bool absent = a == INVALID_FILE_ATTRIBUTES && e == ERROR_FILE_NOT_FOUND;
        check(absent && RemoveDirectoryW(failedDirectory.c_str()) != 0, "partial file and empty directory removed");
        check(failedSlot.retire(t, absent && !QDir(failedDir.path()).exists()), "partial record retires after external confirmation");
    }
    std::cout << "FictionalResourceSlot: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
catch (const std::exception& error) { std::cout << "FAIL: " << error.what() << '\n'; return 1; }
