#pragma once
#include "OwnedFictionalFile.h"
#include <memory>
#include <optional>
#include <limits>

// Test-only single-threaded custodian. Not persistent credential storage.
class FictionalResourceSlot final
{
public:
    struct Ticket
    {
        QUuid custodian;
        quint64 generation = 0;
        bool operator==(const Ticket&) const = default;
    };
    enum class State { Empty, Reserved, Creating, NoFileCreated, Held, CleanupBlocked, MarkedAndClosed };
    FictionalResourceSlot() = default;
    FictionalResourceSlot(const FictionalResourceSlot&) = delete;
    FictionalResourceSlot& operator=(const FictionalResourceSlot&) = delete;
    FictionalResourceSlot(FictionalResourceSlot&&) = delete;
    FictionalResourceSlot& operator=(FictionalResourceSlot&&) = delete;
    std::optional<Ticket> reserve(QUuid registration)
    {
        if (m_state != State::Empty || registration.isNull() || m_generation == std::numeric_limits<quint64>::max())
            return std::nullopt;
        ++m_generation;
        m_registration = registration;
        m_state = State::Reserved;
        return Ticket{m_id, m_generation};
    }
    bool beginCreation(Ticket ticket)
    {
        if (!matches(ticket) || m_state != State::Reserved) return false;
        m_state = State::Creating;
        return true;
    }
    bool cancelReservation(Ticket ticket)
    {
        if (!matches(ticket) || m_state != State::Reserved) return false;
        m_state = State::Empty;
        return true;
    }
    bool handoff(Ticket ticket, std::unique_ptr<OwnedFictionalFile>& source)
    {
        if (!matches(ticket) || m_state != State::Creating || m_file || !source ||
            !source->valid() || source->deletionMarked() || source->registration() != m_registration)
            return false;
        m_file = std::move(source); // No allocation after ownership validation.
        m_state = State::Held;
        return true;
    }
    // CREATE_NEW failed without producing a handle: never delete the colliding
    // path, which may belong to someone else. Directory obligations stay external.
    bool handoffCreationFailure(Ticket ticket, std::unique_ptr<OwnedFictionalFile>& source)
    {
        if (!matches(ticket) || m_state != State::Creating || m_file || !source ||
            source->registration() != m_registration || !source->creationFailedWithoutHandle()) return false;
        m_file = std::move(source);
        m_state = State::NoFileCreated;
        return true;
    }
    bool retryCleanup(Ticket ticket)
    {
        if (!matches(ticket) || (m_state != State::Held && m_state != State::CleanupBlocked)) return false;
        if (!m_file->markAndClose()) { m_state = State::CleanupBlocked; return false; }
        m_state = State::MarkedAndClosed;
        return true;
    }
    // Caller attestation only, not a general object-disappearance proof.
    bool retire(Ticket ticket, bool registeredResourcesGone)
    {
        if (!matches(ticket) || (m_state != State::MarkedAndClosed && m_state != State::NoFileCreated) || m_file->valid() || !registeredResourcesGone)
            return false;
        m_file.reset();
        m_state = State::Empty;
        return true;
    }
    State state() const { return m_state; }
    DWORD cleanupError() const { return m_file ? m_file->lastError() : ERROR_SUCCESS; }
private:
    bool matches(Ticket ticket) const { return ticket.custodian == m_id && ticket.generation == m_generation; }
    const QUuid m_id = QUuid::createUuid();
    quint64 m_generation = 0;
    QUuid m_registration;
    State m_state = State::Empty;
    std::unique_ptr<OwnedFictionalFile> m_file;
};
