#pragma once
#include <QUuid>
#include <optional>

// In-memory, single-threaded UI timer gate. Not engine callback identity.
class BatchDispatchGate final
{
public:
    struct Ticket
    {
        QUuid batch;
        QUuid dispatch;
        int index = -1;
        bool operator==(const Ticket&) const = default;
    };
    BatchDispatchGate() = default;
    BatchDispatchGate(const BatchDispatchGate&) = delete;
    BatchDispatchGate& operator=(const BatchDispatchGate&) = delete;
    void begin() { m_batch = QUuid::createUuid(); m_pending.reset(); }
    void end() { m_batch = {}; m_pending.reset(); }
    std::optional<Ticket> schedule(int index)
    {
        if (m_batch.isNull() || index < 0) return std::nullopt;
        m_pending = Ticket{m_batch, QUuid::createUuid(), index};
        return m_pending;
    }
    bool consume(const Ticket& ticket, int currentIndex)
    {
        if (!m_pending || ticket != *m_pending || ticket.batch != m_batch || ticket.index != currentIndex)
            return false;
        m_pending.reset();
        return true;
    }
private:
    QUuid m_batch;
    std::optional<Ticket> m_pending;
};
