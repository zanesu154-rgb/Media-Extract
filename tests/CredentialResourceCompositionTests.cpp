#include "../src/application/CredentialLeaseManager.h"
#include "FictionalResourceSlot.h"
#include <QCoreApplication>
#include <QDir>
#include <QTemporaryDir>
#include <iostream>
#include <memory>
#include <stdexcept>

// Windows-only composition test. Link credential_lease_manager and Qt6::Core.
// No engine, real credentials, network or recursive cleanup. Quiescence and
// final removal are explicit test attestations, not production safety proofs.
int main(int argc, char** argv)
{
    int checks = 0, failures = 0;
    try
    {
    QCoreApplication app(argc, argv);
    const auto check = [&](bool ok, const char* text)
    {
        ++checks;
        if (!ok) { ++failures; std::cout << "FAIL: " << text << '\n'; }
    };
    const auto require = [&](bool ok, const char* text)
    {
        check(ok, text);
        if (!ok) throw std::runtime_error(text);
    };
    const auto scenario = [&](int mode)
    {
        // Independent lifetime per scenario: directory outlives manager, slot
        // and local owner; automatic recursive removal is never enabled.
        QTemporaryDir dir(QDir::tempPath() + "/dsh-composition-fictional-XXXXXX");
        if (!dir.isValid()) throw std::runtime_error("cannot create composition directory");
        dir.setAutoRemove(false);
        std::cout << "Probe directory (retained on failure): " << dir.path().toStdString() << '\n';
        const auto path = QDir::toNativeSeparators(dir.filePath("fictional.bin")).toStdWString();
        const auto directory = QDir::toNativeSeparators(dir.path()).toStdWString();
        CredentialLeases::CredentialLeaseManager manager;
        FictionalResourceSlot slot;
        const CredentialLeases::Token token{QUuid::createUuid(), {{1}, {1}}};
        const auto registration = QUuid::createUuid();
        const auto lease = manager.reserve(token);
        const auto ticket = slot.reserve(registration);
        require(lease.has_value() && ticket.has_value(), "reserve manager and custodian before file IO");
        require(manager.snapshot()->preparing && !manager.canAdmit(), "manager preparation reservation blocks admission");
        auto local = std::make_unique<OwnedFictionalFile>(registration);
        require(slot.beginCreation(*ticket), "begin registered creation before IO");
        require(local->create(path), "create only fictional registered file");
        if (mode == 2)
        {
            require(!local->writeFictional(OwnedFictionalFile::WriteProbe::PartialWrite) &&
                    local->observedSize() == 5 && local->writeState() == OwnedFictionalFile::WriteState::Failed,
                    "deterministic partial file preparation failure");
        }
        else require(local->writeFictional() && local->writeState() == OwnedFictionalFile::WriteState::Complete,
                     "complete fictional write before composition outcome");
        require(slot.handoff(*ticket, local) && !local, "custodian takes exact file object explicitly");

        if (mode != 0)
        {
            // Deliberate protocol outcome after an owned file was created.
            // This is not an injected OS write/flush failure or a real Cookie.
            require(manager.preparationFailed(*lease, token,
                CredentialLeases::PreparationFailure::OwnedResourcesRemain),
                "created-file preparation failure records owned residual resources");
            check(!manager.snapshot()->preparing &&
                  manager.snapshot()->state == CredentialLeases::State::CleanupPending,
                  "failed preparation enters cleanup pending without becoming prepared");
            check(!manager.borrow(*lease, token) && !manager.prepared(*lease, token),
                  "failed preparation cannot borrow or later commit");
            check(!manager.canAdmit() && !manager.reserve(token), "owned preparation remnants block next lease");
            check(slot.state() == FictionalResourceSlot::State::Held && !slot.reserve(registration),
                  "created failed preparation remains owned by blocked custodian");
        }
        else
        {
            require(manager.prepared(*lease, token), "prepared only after successful fictional write");
            require(manager.borrow(*lease, token), "borrow prepared lease");
            check(!manager.requestCleanup(*lease, token), "in-use lease forbids cleanup request");
            // No real consumer exists. The test explicitly attests quiescence.
            require(manager.settle(*lease, {token}, CredentialLeases::Disposition::Release),
                    "settle quiescent fictional borrow for release");
            require(SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY) != 0,
                    "set readonly only on registered fictional file");
            check(!slot.retryCleanup(*ticket) &&
                  slot.state() == FictionalResourceSlot::State::CleanupBlocked &&
                  slot.cleanupError() == ERROR_ACCESS_DENIED,
                  "readonly cleanup failure preserves custodian object and handle");
            require(manager.cleanupResult(*lease, token, false), "manager accepts failed cleanup result, not success");
            check(manager.snapshot()->state == CredentialLeases::State::CleanupPending &&
                  !manager.canAdmit() && !manager.reserve(token),
                  "cleanup failure keeps manager blocked");
            check(!slot.reserve(registration) && !slot.retire(*ticket, true),
                  "cleanup failure keeps custodian blocked even with premature attestation");
            require(SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL) != 0,
                    "restore registered fictional file attribute");
        }

        require(slot.retryCleanup(*ticket), "custodian explicitly marks and closes original file");
        require(slot.state() == FictionalResourceSlot::State::MarkedAndClosed,
                "closed resource still awaits namespace confirmation");
        check(!manager.canAdmit() && manager.snapshot()->state == CredentialLeases::State::CleanupPending,
              "mark and close alone does not release manager");
        check(!slot.retire(*ticket, false), "missing disappearance confirmation retains custodian record");
        const DWORD attributes = GetFileAttributesW(path.c_str());
        const DWORD absenceError = GetLastError();
        require(attributes == INVALID_FILE_ATTRIBUTES && absenceError == ERROR_FILE_NOT_FOUND,
                "fixed registered path absent after handle cleanup");
        // Only remove this exact empty test directory. Never delete by file path
        // or enumerate/recursively remove unknown directory contents.
        require(RemoveDirectoryW(directory.c_str()) != 0, "confirm exact empty test directory removed");
        require(manager.cleanupResult(*lease, token, true), "report complete fictional resource removal to manager");
        check(manager.snapshot()->state == CredentialLeases::State::Released && manager.canAdmit(),
              "confirmed cleanup releases manager admission");
        require(slot.retire(*ticket, true), "retire custodian only after resource and empty directory confirmation");
        check(slot.state() == FictionalResourceSlot::State::Empty, "custodian record retired");
    };
    scenario(0); // Successful prepare/use then blocked cleanup.
    scenario(1); // Protocol failure after full write.
    scenario(2); // Actual fixed prefix written, deterministic preparation failure.
    std::cout << "CredentialResourceComposition: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
catch (const std::exception& error)
{
    if (failures == 0) ++failures;
    std::cout << "FAIL: " << error.what() << '\n';
    // No fallback cleanup: failed scenarios leave their printed directory for
    // diagnosis rather than deleting unknown objects or changing permissions.
    std::cout << "CredentialResourceComposition: " << checks << " checks, " << failures << " failures\n";
    return 1;
    }
}
