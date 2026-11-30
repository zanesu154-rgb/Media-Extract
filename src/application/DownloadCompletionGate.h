#pragma once

// Single-threaded settlement latch for the current legacy engine operation.
// No event identity: does NOT reject an old signal after a new begin().
class DownloadCompletionGate final
{
public:
    void begin() { m_pending = true; }
    bool consume()
    {
        if (!m_pending) return false;
        m_pending = false;
        return true;
    }
private:
    bool m_pending = false;
};
