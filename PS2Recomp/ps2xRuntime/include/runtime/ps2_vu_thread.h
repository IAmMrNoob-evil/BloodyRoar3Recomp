#pragma once

// LOCAL: VIF1 transfers, and the VU1 programs they start, can run on their own thread while the game thread carries
// on (PCSX2 calls this MTVU). The design follows our Bloody Roar 4 port.
//
// The game thread hands each VIF1 DMA transfer over and goes on. Before it touches anything that this work also
// touches (VIF1, GIF and GS registers, VU1 memory, the GS, a PATH3 transfer, the next vblank) it waits until
// everything handed over is done. So it sees exactly what it would have seen had the work been done on the spot.
//
// Off in the library, so that tests see results at once. The game's menu switches it on; PS2X_VU1_THREAD=0/1 wins.

#include <atomic>
#include <cstdint>
#include <functional>
#include <vector>

class PS2Memory;

namespace ps2_vu_thread
{
    enum class Reason : uint8_t
    {
        Registers,   // VIF1/GIF registers and FIFOs, VU1 memory
        GsRegisters, // GS privileged registers
        Path3,       // a GIF transfer from the game thread
        Gs,          // the GS used directly by a system function
        VBlank,
        Other,
        Count
    };

    bool enabled();
    // Any thread. Takes effect with the next transfer; work already handed over is still waited for.
    void setEnabled(bool on);

    extern std::atomic<uint32_t> g_pending; // transfers handed over and not done
    inline bool busy() { return g_pending.load(std::memory_order_acquire) != 0u; }
    bool onWorker();
    void wait(Reason reason);
    // Game thread: waits until all handed-over work is done. Does nothing when idle, or on the VU1 thread itself.
    inline void sync(Reason reason)
    {
        if (busy())
            wait(reason);
    }

    // The window thread calls this once: it must never wait, because the VU1 thread can be waiting for the renderer,
    // and the renderer for the window. What the debugger shows may then be a moment old.
    void neverWaitOnThisThread();

    // Asked on the game thread before a transfer is handed over; false runs it on the spot.
    void setGate(const void *owner, std::function<bool()> gate);
    void clearGate(const void *owner);
    bool gateOpen();

    void postVif1(PS2Memory *memory, std::vector<uint8_t> &&data);
    // Tests: runs on the VU1 thread before each transfer.
    void setDelay(std::function<void()> delay);

    // An access of the game thread. Waits when the address belongs to something the VU1 thread may be using.
    inline bool isShared(uint32_t address)
    {
        const uint32_t phys = address & 0x1FFFFFFFu;
        return (phys >= 0x10003000u && phys < 0x10004000u) ||  // GIF, VIF0 and VIF1 registers
               (phys >= 0x10005000u && phys < 0x10007000u) ||  // VIF1 and GIF FIFOs
               (phys >= 0x11008000u && phys < 0x11010000u) ||  // VU1 memory
               (phys >= 0x12000000u && phys < 0x12002000u);    // GS privileged registers
    }

    // GIF_STAT has one bit that VU1 work can change, M3P (PATH3 masked by the VIF1 command MSKPATH3), so reading it
    // waits. A game that polls GIF_STAT but never looks at M3P can say so; M3P then reads as 0 while work is running.
    extern std::atomic<bool> g_path3MaskUnused;
    inline void setPath3MaskUnused(bool unused) { g_path3MaskUnused.store(unused, std::memory_order_relaxed); }

    // Reads of the GIF, VIF0 and VIF1 registers are answered from a table that only the game thread uses, so they do
    // not wait. That matters: games poll VIF1_STAT after every transfer.
    inline bool readWaits(uint32_t address)
    {
        const uint32_t phys = address & 0x1FFFFFFFu;
        if (phys < 0x10003000u || phys >= 0x10004000u)
            return true;
        return (phys & ~0xFu) == 0x10003020u && !g_path3MaskUnused.load(std::memory_order_relaxed);
    }

    // PS2X_VU1_TRACE=file[:first vblank[:vblanks]] records what the game sends, for the replay test in ps2x_tests.
    enum class Trace : uint32_t
    {
        Vu1Code = 1,
        Vu1Data,
        Vif1,       // a VIF1 DMA transfer
        Gif,        // a GIF DMA transfer
        Path3,      // a GIF packet without DMA
        Read,       // value: bytes
        Write,      // data: the value
        GsRegister, // address: the register; data: the value
        VBlank,
    };
    struct TraceHeader
    {
        uint32_t kind, address, value, size; // size bytes of data follow
    };
    extern std::atomic<bool> g_tracing;
    void trace(Trace kind, uint32_t address, uint32_t value, const void *data, uint32_t size);
    void traceVBlank(PS2Memory &memory, uint64_t tick);

    // For the top of PS2Memory's read and write functions, which call each other: only the outer one is recorded.
    class Access
    {
    public:
        Access(uint32_t address, uint32_t bytes, const void *written = nullptr)
        {
            if (!isShared(address))
                return;
            if (written || readWaits(address))
                sync((address & 0x1F000000u) == 0x12000000u ? Reason::GsRegisters : Reason::Registers);
            if (g_tracing.load(std::memory_order_relaxed))
                begin(address, bytes, written);
        }
        ~Access()
        {
            if (m_inside)
                end();
        }
        Access(const Access &) = delete;
        Access &operator=(const Access &) = delete;

    private:
        void begin(uint32_t address, uint32_t bytes, const void *written);
        void end();
        bool m_inside = false;
    };
}
