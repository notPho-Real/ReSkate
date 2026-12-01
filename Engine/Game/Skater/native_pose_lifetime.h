#pragma once
#include <atomic>
#include <cstdint>
#include <limits>
#include <mutex>

namespace dingosdk {
// The existing before-level-transition hook is the teardown boundary. Close
// admission first, then wait for the one local composition to release its
// native objects. No asset reference or lifetime is inferred from readability.
class NativePoseLifetime {
    mutable std::mutex mutex_;
    std::atomic<bool> open_{};
    std::atomic<std::uint64_t> epoch_{};
public:
    class Lease {
        NativePoseLifetime& source_;
        std::unique_lock<std::mutex> lock_;
        std::uint64_t epoch_{};
    public:
        explicit Lease(NativePoseLifetime& source)
            :source_(source),lock_(source.mutex_),epoch_(source.open_?source.epoch_.load():0) {}
        Lease(const Lease&)=delete;
        Lease& operator=(const Lease&)=delete;
        std::uint64_t epoch() const noexcept {return epoch_;}
        bool current() const noexcept {
            return epoch_ && source_.open_.load(std::memory_order_acquire) &&
                source_.epoch_.load(std::memory_order_acquire)==epoch_;
        }
    };
    bool open() const noexcept {return open_.load(std::memory_order_acquire);}
    void before_level_transition(unsigned next) noexcept {
        const bool active=next==13 || next==21;
        if(!active)open_.store(false,std::memory_order_release);
        std::lock_guard lock(mutex_);
        if(active && open_.load(std::memory_order_relaxed))return;
        const auto epoch=epoch_.load(std::memory_order_relaxed);
        if(epoch==std::numeric_limits<std::uint64_t>::max()) {
            open_.store(false,std::memory_order_release);return;
        }
        epoch_.store(epoch+1,std::memory_order_release);
        open_.store(active,std::memory_order_release);
    }
};
}
