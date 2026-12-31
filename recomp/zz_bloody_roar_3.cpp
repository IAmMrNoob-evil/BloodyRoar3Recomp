// Bloody Roar 3 (USA) SLUS-20212 - game overrides. A copy is kept in game/.
#include "runtime/ps2_vu_thread.h"
#include "game_overrides.h"
#include "ps2_runtime.h"
#include "runtime/ee_scheduler.h"
#include "ps2_stubs.h"
#include "ps2_syscalls.h"
#include "br3_menu.h"
#include "mods.h"
#include "raylib.h"

#include "ps2_recompiled_functions.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace ps2_stubs // defined in PS2Recomp's Pad.cpp
{
    void setPadOverrideState(uint16_t buttons, uint8_t lx, uint8_t ly, uint8_t rx, uint8_t ry);
}
#if defined(_WIN32)
extern "C" __declspec(dllimport) int __stdcall ShowWindow(void *window, int command); // windows.h clashes with raylib.h
#endif

namespace
{
    // BR3_START_MINIMIZED=1 (set by Tools/run_game.ps1): create the window hidden, before main() opens it, and
    // then show it minimized without taking the focus, so that it never flashes up.
    // BR3_OFFSCREEN=1: keep it open beside the screen instead, for pictures that a minimized window can't give.
    const bool startOffscreen = std::getenv("BR3_OFFSCREEN") != nullptr;
    const bool startMinimized = []
    {
        const char *setting = std::getenv("BR3_START_MINIMIZED");
        const bool wanted = setting && setting[0] == '1';
        if (wanted || startOffscreen)
            SetConfigFlags(FLAG_WINDOW_HIDDEN);
        return wanted;
    }();

    // Debug aid: BR3_PRESS="seconds:mask,seconds:mask" holds buttons (hex, layout above) for a quarter second.
    uint16_t scriptedButtons()
    {
        static const auto start = std::chrono::steady_clock::now();
        static const auto script = []
        {
            std::vector<std::pair<double, uint16_t>> out;
            const char *text = std::getenv("BR3_PRESS");
            while (text && *text)
            {
                char *end = nullptr;
                const double when = std::strtod(text, &end);
                if (end == text || *end != ':')
                    break;
                text = end + 1;
                out.emplace_back(when, static_cast<uint16_t>(std::strtoul(text, &end, 16)));
                text = (*end == ',') ? end + 1 : end;
                if (end == text && *end != '\0')
                    break;
            }
            return out;
        }();
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        uint16_t buttons = 0xFFFFu;
        for (const auto &[when, mask] : script)
            if (now >= when && now < when + 0.25)
                buttons &= static_cast<uint16_t>(~mask);
        return buttons;
    }

    void readPad(uint8_t *rdram, R5900Context *ctx, PS2Runtime *rt)
    {
        ctx->pc = getRegU32(ctx, 31);
        // The override applies to whichever port is read next.
        const int port = static_cast<int>(getRegU32(ctx, 4));
        br3::PadState pad = br3::padState(port);
        if (port == 0)
            pad.buttons &= scriptedButtons();
        ps2_stubs::setPadOverrideState(pad.buttons, pad.lx, pad.ly, pad.rx, pad.ry);
        ps2_stubs::scePadRead(rdram, ctx, rt);
    }

    // Debug aid: BR3_SCREENSHOT=<file> keeps the current picture in that file, refreshed every 2 seconds.
    // Layout: width, height, displayFbp, sourceFbp as uint32, then RGBA rows. Tools/shot2png.py converts it.
    void keepScreenshot(PS2Runtime &runtime, std::string path)
    {
        std::vector<uint8_t> pixels;
        for (;;)
        {
            std::this_thread::sleep_for(std::chrono::seconds(2));
            uint32_t header[4] = {};
            if (!runtime.gs().copyLatchedHostPresentationFrame(pixels, header[0], header[1], &header[2], &header[3], nullptr))
                continue;
            const std::string temporary = path + ".tmp";
            if (std::FILE *file = std::fopen(temporary.c_str(), "wb"))
            {
                std::fwrite(header, sizeof(header), 1, file);
                std::fwrite(pixels.data(), 1, pixels.size(), file);
                std::fclose(file);
                std::error_code ignored;
                std::filesystem::rename(temporary, path, ignored);
            }
        }
    }

    // Debug aid: BR3_TRACE_THREADS=1 prints every guest thread to stderr every 2 seconds.
    void traceThreads(PS2Runtime &runtime)
    {
        for (;;)
        {
            std::this_thread::sleep_for(std::chrono::seconds(2));
            const auto snapshot = runtime.eeScheduler().snapshot();
            std::fprintf(stderr, "[br3:threads] cycle=%llu running=%d\n",
                         static_cast<unsigned long long>(snapshot.eeCycle), snapshot.runningThreadId);
            // The main loop at 0x11E844 counts its frames at 0x1F4204; a frame may last several vblanks.
            uint32_t frames = 0;
            std::memcpy(&frames, runtime.memory().getRDRAM() + 0x001F4204u, sizeof(frames));
            std::fprintf(stderr, "[br3:frames] game frames=%u\n", frames);
            for (const auto &t : snapshot.threads)
                std::fprintf(stderr, "[br3:threads]   id=%d entry=%x pc=%x ra=%x sp=%x prio=%d status=%d wait=%d/%d depth=%u\n",
                             t.id, t.entry, t.pc, t.ra, t.sp, t.currentPriority, static_cast<int>(t.status),
                             static_cast<int>(t.waitReason), t.waitId, t.invocationDepth);
            std::fflush(stderr);
        }
    }

    // Length of the whole MPEG packets at data (up to available bytes, in a ring buffer) whose sound fits into the
    // game's movie sound buffer. That buffer is described at 0x1F9188: +0x38 bytes used, +0x3C size.
    uint32_t wholePackets(const uint8_t *rdram, uint32_t data, uint32_t available, uint32_t ring, uint32_t ringSize)
    {
        if (ringSize == 0u || data - ring >= ringSize)
            return available;
        const auto byteAt = [&](uint32_t offset) -> uint32_t
        {
            return rdram[(ring + (data - ring + offset) % ringSize) & PS2_RAM_MASK];
        };
        int32_t used = 0, size = 0;
        std::memcpy(&used, rdram + 0x001F9188u + 0x38u, sizeof(used));
        std::memcpy(&size, rdram + 0x001F9188u + 0x3Cu, sizeof(size));
        int32_t room = size - used;

        uint32_t pos = 0u;
        while (pos + 4u <= available)
        {
            if (byteAt(pos) != 0u || byteAt(pos + 1u) != 0u || byteAt(pos + 2u) != 1u)
            {
                ++pos; // padding
                continue;
            }
            const uint32_t id = byteAt(pos + 3u);
            uint32_t length = 4u; // the end code and anything unknown
            if (id == 0xBAu)
            {
                if (pos + 14u > available)
                    return pos;
                length = 14u + (byteAt(pos + 13u) & 7u);
            }
            else if (id >= 0xBBu)
            {
                if (pos + 6u > available)
                    return pos;
                length = 6u + (byteAt(pos + 4u) << 8u) + byteAt(pos + 5u);
            }
            if (pos + length > available)
                return pos;
            if (id == 0xBDu && (room -= static_cast<int32_t>(length)) < 0)
                return pos;
            pos += length;
        }
        return available;
    }

    void applyBloodyRoar3Overrides(PS2Runtime &runtime)
    {
        // raylib stops drawing while the window is minimized unless this flag is set.
        SetWindowState(FLAG_WINDOW_ALWAYS_RUN);
#if defined(_WIN32)
        if (startMinimized)
            ShowWindow(GetWindowHandle(), 7); // SW_SHOWMINNOACTIVE
        else if (startOffscreen)
        {
            SetWindowPosition(-8000, 0);
            ShowWindow(GetWindowHandle(), 4); // SW_SHOWNOACTIVATE
        }
#endif

        // FIX: the SDK's InitThread (0x1D6ED8) ends with ChangeThreadPriority(GetThreadId(), 1) at 0x1D6F80.
        // PS2Recomp's InitThread leaves the main thread at 0, so its RotateThreadReadyQueue(1) never lets the
        // priority 1 threads run and the movie player hangs. The only caller, crt0, ignores the result.
        runtime.registerFunction(0x001D6ED8u,
            [](uint8_t *rdram, R5900Context *ctx, PS2Runtime *rt)
            {
                ctx->pc = getRegU32(ctx, 31);
                SET_GPR_U32(ctx, 4, static_cast<uint32_t>(EeScheduler::kMainThreadId));
                SET_GPR_U32(ctx, 5, 1u);
                ps2_syscalls::ChangeThreadPriority(rdram, ctx, rt);
            });

        // FIX: the movie player's three threads wait by calling this yield (RotateThreadReadyQueue(1)) in a loop.
        // PS2Recomp counts a thread switch as only a few EE cycles, so a frame took tens of thousands of switches
        // and the movie crawled at 2 to 15 frames per second. Count 8192 cycles (28 microseconds) instead, which
        // is an estimate. Vblanks are also held to real time, so this cannot make the game run too fast.
        runtime.registerFunction(0x001CA370u,
            [](uint8_t *rdram, R5900Context *ctx, PS2Runtime *rt)
            {
                ctx->pc = getRegU32(ctx, 31);
                (void)rt->eeCheckpointDue(8192u);
                SET_GPR_U32(ctx, 4, 1u);
                ps2_syscalls::RotateThreadReadyQueue(rdram, ctx, rt);
            });

        // FIX: the analyzer missed two functions of the SDK's movie library. Their original code reads state that
        // PS2Recomp's replacement decoder does not keep, so a movie never ended. They are listed in config.toml too;
        // these lines can go after the next translation.
        runtime.registerFunction(0x001DD3B8u,
            [](uint8_t *rdram, R5900Context *ctx, PS2Runtime *rt)
            {
                ctx->pc = getRegU32(ctx, 31);
                ps2_stubs::sceMpegIsEnd(rdram, ctx, rt);
            });
        runtime.registerFunction(0x001DD3C8u,
            [](uint8_t *rdram, R5900Context *ctx, PS2Runtime *rt)
            {
                ctx->pc = getRegU32(ctx, 31);
                ps2_stubs::sceMpegIsRefBuffEmpty(rdram, ctx, rt);
            });

        // Controllers come from SDL3 with the bindings of the menu, instead of from raylib.
        br3::startMenu(runtime);
        runtime.registerFunction(0x001DB4D8u, readPad);

        // FIX: 0x1C9720 starts the thread that registers the RPC server 0x1001, which the sound module (SSM.IRX) calls
        // back. It has priority 5 and on the console runs while the main thread sleeps in its next RPC call.
        // PS2Recomp answers RPC calls at once, so the main thread never sleeps and the server never appeared. Give
        // it the main thread's priority 1 and let it run once as soon as it is started (the StartThread call at
        // 0x1C97E4). It only registers and ends: PS2Recomp runs the server's function itself.
        runtime.registerFunction(0x001C9720u,
            [](uint8_t *rdram, R5900Context *ctx, PS2Runtime *rt)
            {
                SET_GPR_U32(ctx, 5, 1u);
                FUN_001c9720_0x1c9720(rdram, ctx, rt);
            });
        runtime.registerFunction(0x001D2000u,
            [](uint8_t *rdram, R5900Context *ctx, PS2Runtime *rt)
            {
                const uint32_t caller = getRegU32(ctx, 31);
                ctx->pc = caller;
                ps2_syscalls::StartThread(rdram, ctx, rt);
                if (caller == 0x001C97ECu) // it ignores StartThread's result
                {
                    SET_GPR_U32(ctx, 4, 1u);
                    ps2_syscalls::RotateThreadReadyQueue(rdram, ctx, rt);
                }
            });

        // Checked in the game's code: all it tests of GIF_STAT is IMT, PSE and the busy bits.
        ps2_vu_thread::setPath3MaskUnused(true);

        // FIX: the game's movie sound callback (0x1CA7F0) returns 0 when its buffer has no room, meaning "try again
        // later". PS2Recomp ignores that and drops the packet; as packets hold an odd number of bytes, all sound
        // after it was off by a byte: loud noise. Only pass on whole packets whose sound still fits.
        runtime.registerFunction(0x001DC428u, // sceMpegDemuxPssRing(mpeg, data, available, ring, ringSize)
            [](uint8_t *rdram, R5900Context *ctx, PS2Runtime *rt)
            {
                ctx->pc = getRegU32(ctx, 31);
                const uint32_t available = getRegU32(ctx, 6);
                const uint32_t whole = wholePackets(rdram, getRegU32(ctx, 5), available, getRegU32(ctx, 7), getRegU32(ctx, 8));
                if (whole == 0u && available != 0u)
                {
                    setReturnS32(ctx, 0);
                    return;
                }
                SET_GPR_U32(ctx, 6, whole);
                ps2_stubs::sceMpegDemuxPssRing(rdram, ctx, rt);
            });

        // After all functions above are in place, so that mods can hook them too.
        br3_mods::start(runtime);

        if (std::getenv("BR3_TRACE_THREADS"))
            std::thread(traceThreads, std::ref(runtime)).detach();
        if (const char *path = std::getenv("BR3_SCREENSHOT"))
            std::thread(keepScreenshot, std::ref(runtime), std::string(path)).detach();
    }
}

PS2_REGISTER_GAME_OVERRIDE("bloody-roar-3-us", "SLUS_202.12", 0x00100008u, 0u, applyBloodyRoar3Overrides);
