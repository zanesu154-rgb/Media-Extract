#pragma once

#include <memory>
#include <utility>

// Same-thread instance lifetime fence, not a session/attempt token. A connection
// retains only a weak reference, so address reuse cannot revive retired callbacks.
class EngineSignalFence final
{
public:
    EngineSignalFence() = default;
    EngineSignalFence(const EngineSignalFence&) = delete;
    EngineSignalFence& operator=(const EngineSignalFence&) = delete;
    void rotate() { m_identity = std::make_shared<const int>(0); }
    void invalidate() { m_identity.reset(); }
    std::weak_ptr<const int> identity() const { return m_identity; }

    template<class... Args, class Callback>
    auto guard(Callback callback) const
    {
        return [identity = identity(), callback = std::move(callback)](Args... args)
        {
            if (!identity.expired())
                callback(std::forward<decltype(args)>(args)...);
        };
    }
private:
    std::shared_ptr<const int> m_identity;
};
