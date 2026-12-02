#pragma once
#include <atomic>
#include <array>

namespace tf
{
/**
    Lock-free single-writer / single-reader "latest value" channel.

    The writer fills a private back slot, then atomically swaps it into the
    middle. The reader swaps the middle into its private front slot only when
    something new has been published. Neither side ever waits or allocates
    (as long as copying T does not allocate - true for the POD types we send
    to the audio thread).
*/
template <typename T>
class TripleBuffer
{
public:
    // ---- writer side ----
    T& backSlot() noexcept { return slots[(size_t) back]; }

    void publish() noexcept
    {
        const int prev = middle.exchange (back | dirtyBit, std::memory_order_acq_rel);
        back = prev & indexMask;
    }

    void write (const T& value)
    {
        backSlot() = value;
        publish();
    }

    // ---- reader side ----
    /** Returns true if a new value was taken; front() then holds it. */
    bool update() noexcept
    {
        if ((middle.load (std::memory_order_acquire) & dirtyBit) == 0)
            return false;

        const int prev = middle.exchange (front, std::memory_order_acq_rel);
        front = prev & indexMask;
        return true;
    }

    const T& current() const noexcept { return slots[(size_t) front]; }

private:
    static constexpr int dirtyBit = 4, indexMask = 3;
    std::array<T, 3> slots {};
    int back = 0, front = 2;
    std::atomic<int> middle { 1 };
};
} // namespace tf
