// LOCAL: see runtime/ps2_vu_thread.h.
#include "runtime/ps2_vu_thread.h"

#include "runtime/ps2_memory.h"
#include "ThreadNaming.h"

#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <exception>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

void ps2KeepChainBuffer(std::vector<uint8_t> &&buffer); // ps2_memory.cpp

namespace ps2_vu_thread
{
    std::atomic<uint32_t> g_pending{0u};
    std::atomic<bool> g_tracing{false};
    std::atomic<bool> g_path3MaskUnused{false};

    namespace
    {
        using Clock = std::chrono::steady_clock;
        thread_local bool t_onWorker = false;
        thread_local bool t_neverWaits = false;
        thread_local bool t_insideAccess = false;

        uint64_t nanoseconds(Clock::duration time)
        {
            return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(time).count());
        }

        struct Job
        {
            PS2Memory *memory;
            std::vector<uint8_t> data;
        };

        class Worker
        {
        public:
            void post(Job &&job)
            {
                bool wake = false;
                {
                    std::lock_guard<std::mutex> lock(m_lock);
                    if (!m_thread.joinable())
                        m_thread = std::thread([this] { run(); });
                    wake = m_queue.empty(); // otherwise it looks here again before it sleeps
                    m_queue.push_back(std::move(job));
                    g_pending.fetch_add(1u, std::memory_order_acq_rel);
                    ++m_posted;
                }
                if (wake)
                    m_wake.notify_one();
            }

            void wait(Reason reason)
            {
                const auto start = Clock::now();
                {
                    std::unique_lock<std::mutex> lock(m_lock);
                    m_idle.wait(lock, [] { return g_pending.load(std::memory_order_acquire) == 0u; });
                }
                ++m_waits[static_cast<size_t>(reason)];
                m_waitNs[static_cast<size_t>(reason)] += nanoseconds(Clock::now() - start);
                report();
            }

            void setDelay(std::function<void()> delay)
            {
                std::lock_guard<std::mutex> lock(m_lock);
                m_delay = std::move(delay);
            }

        private:
            void run()
            {
                ThreadNaming::SetCurrentThreadName("VU1Thread");
                t_onWorker = true;
                for (;;)
                {
                    Job job;
                    std::function<void()> delay;
                    {
                        std::unique_lock<std::mutex> lock(m_lock);
                        m_wake.wait(lock, [this] { return !m_queue.empty(); });
                        job = std::move(m_queue.front());
                        m_queue.pop_front();
                        delay = m_delay;
                    }
                    if (delay)
                        delay();
                    const auto start = Clock::now();
                    try
                    {
                        job.memory->processVIF1Data(job.data.data(), static_cast<uint32_t>(job.data.size()));
                    }
                    catch (const std::exception &error)
                    {
                        // On the game thread this would have ended the game with a message; do not end it silently.
                        std::fprintf(stderr, "[vu1thread] a VIF1 transfer failed: %s\n", error.what());
                    }
                    m_busyNs.fetch_add(nanoseconds(Clock::now() - start), std::memory_order_relaxed);
                    ps2KeepChainBuffer(std::move(job.data));
                    bool idle = false;
                    {
                        std::lock_guard<std::mutex> lock(m_lock);
                        idle = g_pending.fetch_sub(1u, std::memory_order_acq_rel) == 1u;
                    }
                    if (idle)
                        m_idle.notify_all();
                }
            }

            // PS2X_PERF_LOG: every 5 seconds, how much the VU1 thread did and what the game thread waited for.
            void report()
            {
                static const bool log = std::getenv("PS2X_PERF_LOG") != nullptr;
                const double seconds = std::chrono::duration<double>(Clock::now() - m_reported).count();
                if (!log || seconds < 5.0)
                    return;
                static constexpr const char *names[] = {"registers", "gs registers", "path3", "gs", "vblank", "other"};
                std::string line;
                char text[96];
                for (size_t i = 0; i < m_waits.size(); ++i)
                    if (m_waits[i] != 0u)
                    {
                        std::snprintf(text, sizeof(text), " %s %.0fx %.1f ms", names[i], m_waits[i] / seconds, m_waitNs[i] / seconds / 1e6);
                        line += text;
                    }
                uint64_t posted = 0;
                {
                    std::lock_guard<std::mutex> lock(m_lock);
                    posted = std::exchange(m_posted, 0u);
                }
                std::fprintf(stderr, "[vu1thread] per s: transfers %.0f, busy %.0f ms; the game waited:%s\n", posted / seconds,
                             m_busyNs.exchange(0u) / seconds / 1e6, line.c_str());
                m_waits = {};
                m_waitNs = {};
                m_reported = Clock::now();
            }

            std::mutex m_lock;
            std::condition_variable m_wake, m_idle;
            std::deque<Job> m_queue;
            std::thread m_thread;
            std::function<void()> m_delay;
            uint64_t m_posted = 0;
            std::atomic<uint64_t> m_busyNs{0};
            // Game thread only.
            std::array<uint64_t, static_cast<size_t>(Reason::Count)> m_waits{}, m_waitNs{};
            Clock::time_point m_reported = Clock::now();
        };

        // Never destroyed: the thread lives as long as the process.
        Worker &worker()
        {
            static Worker *const instance = new Worker;
            return *instance;
        }

        const char *forced()
        {
            static const char *const value = std::getenv("PS2X_VU1_THREAD");
            return value && *value ? value : nullptr;
        }
        std::atomic<bool> g_enabled{false};

        const void *g_gateOwner = nullptr;
        std::function<bool()> g_gate;

        std::FILE *g_traceFile = nullptr;
    }

    bool enabled() { return forced() ? *forced() != '0' : g_enabled.load(std::memory_order_relaxed); }
    void setEnabled(bool on) { g_enabled.store(on, std::memory_order_relaxed); }
    bool onWorker() { return t_onWorker; }

    void wait(Reason reason)
    {
        if (!t_onWorker && !t_neverWaits)
            worker().wait(reason);
    }

    void neverWaitOnThisThread() { t_neverWaits = true; }

    void setGate(const void *owner, std::function<bool()> gate)
    {
        sync(Reason::Other);
        g_gateOwner = owner;
        g_gate = std::move(gate);
    }

    void clearGate(const void *owner)
    {
        sync(Reason::Other);
        if (g_gateOwner == owner)
            g_gate = nullptr;
    }

    bool gateOpen() { return !g_gate || g_gate(); }
    void postVif1(PS2Memory *memory, std::vector<uint8_t> &&data) { worker().post({memory, std::move(data)}); }
    void setDelay(std::function<void()> delay) { worker().setDelay(std::move(delay)); }

    // ---- Recording --------------------------------------------------------------------------------------------
    void trace(Trace kind, uint32_t address, uint32_t value, const void *data, uint32_t size)
    {
        if (!g_tracing.load(std::memory_order_relaxed) || t_onWorker || t_neverWaits || t_insideAccess)
            return;
        const TraceHeader header{static_cast<uint32_t>(kind), address, value, size};
        std::fwrite(&header, sizeof(header), 1, g_traceFile);
        if (size != 0u)
            std::fwrite(data, 1, size, g_traceFile);
    }

    // At the vblank, before its tick counts: the VU1 thread is idle here.
    void traceVBlank(PS2Memory &memory, uint64_t tick)
    {
        static const std::string setting = std::getenv("PS2X_VU1_TRACE") ? std::getenv("PS2X_VU1_TRACE") : "";
        if (setting.empty())
            return;
        static uint64_t first = 0, count = 600;
        static std::string path;
        if (path.empty())
        {
            // From the right, because the path has a drive letter with a colon.
            path = setting;
            uint64_t numbers[2] = {};
            size_t found = 0;
            for (size_t colon = path.rfind(':'); found < 2u && colon != std::string::npos && colon > 1u; colon = path.rfind(':'))
            {
                numbers[found++] = std::strtoull(path.c_str() + colon + 1, nullptr, 10);
                path.resize(colon);
            }
            if (found == 2u)
                first = numbers[1], count = numbers[0];
            else if (found == 1u)
                first = numbers[0];
        }
        if (tick == first)
        {
            g_traceFile = std::fopen(path.c_str(), "wb");
            if (!g_traceFile)
                return;
            g_tracing.store(true, std::memory_order_relaxed);
            trace(Trace::Vu1Code, 0u, 0u, memory.getVU1Code(), PS2_VU1_CODE_SIZE);
            trace(Trace::Vu1Data, 0u, 0u, memory.getVU1Data(), PS2_VU1_DATA_SIZE);
        }
        trace(Trace::VBlank, 0u, 0u, nullptr, 0u);
        if (g_traceFile && tick == first + count)
        {
            g_tracing.store(false, std::memory_order_relaxed);
            std::fclose(std::exchange(g_traceFile, nullptr));
            std::fprintf(stderr, "[vu1thread] recorded %llu vblanks\n", static_cast<unsigned long long>(count));
        }
    }

    void Access::begin(uint32_t address, uint32_t bytes, const void *written)
    {
        if (t_onWorker || t_neverWaits || t_insideAccess)
            return;
        trace(written ? Trace::Write : Trace::Read, address, bytes, written, written ? bytes : 0u);
        t_insideAccess = m_inside = true;
    }

    void Access::end() { t_insideAccess = false; }
}
