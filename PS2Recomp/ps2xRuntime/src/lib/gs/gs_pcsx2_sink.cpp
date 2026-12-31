// LOCAL: hands the game's GS stream to PCSX2's renderer in recomp_gs.dll.

#include "ps2_runtime.h"
#include "runtime/gs/gs_stream_sink.h"

#include "runtime/gs/gs_renderer_control.h"
#include "runtime/ps2_memory.h"

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <filesystem>
#include <utility>

#if defined(_WIN32) && defined(PS2X_PCSX2_GS_DIR)

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define RECOMP_GS_API extern "C"
#include "recomp_gs.h"

namespace
{
    std::string setting(const char *name, const std::string &fallback)
    {
        const char *value = std::getenv(name);
        return (value && *value) ? value : fallback;
    }

    // The folder pcsx2 of the copy this game is in, also when the whole folder was moved after building. Otherwise the one
    // it was built with.
    std::string pcsx2Folder()
    {
        char exe[MAX_PATH] = {};
        const DWORD length = GetModuleFileNameA(nullptr, exe, MAX_PATH);
        if (length > 0 && length < MAX_PATH)
        {
            std::error_code ignored;
            const std::filesystem::path file(exe);
            for (std::filesystem::path at = file.parent_path(); at.has_relative_path(); at = at.parent_path())
                for (const char *name : {"third_party\\pcsx2", "pcsx2"})
                    if (std::filesystem::exists(at / name / "build\\recomp-gs-bin\\recomp_gs.dll", ignored))
                        return (at / name).string();
        }
        return PS2X_PCSX2_GS_DIR;
    }

    class Pcsx2StreamSink final : public GSStreamSink
    {
    public:
        ~Pcsx2StreamSink() override { close(); }

        bool open(void *window, const std::string &renderer, float upscale)
        {
            m_window = static_cast<HWND>(window);
            char fullPath[MAX_PATH] = {};
            // PCSX2 needs absolute paths with backslashes.
            GetFullPathNameA(setting("PS2X_GS_PCSX2_DIR", pcsx2Folder()).c_str(), MAX_PATH, fullPath, nullptr);
            const std::string dir = fullPath;
            const std::string library = dir + "\\build\\recomp-gs-bin\\recomp_gs.dll";
            const std::string resources = dir + "\\bin\\resources";
            const std::string dataSetting = setting("PS2X_GS_DATA", (PS2Runtime::getIoPaths().elfDirectory / "pcsx2-gs").string());
            GetFullPathNameA(dataSetting.c_str(), MAX_PATH, fullPath, nullptr);

            // Finds the libraries next to recomp_gs.dll instead of next to the game.
            const HMODULE module = LoadLibraryExA(library.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
            if (!module)
            {
                std::cerr << "[gs:pcsx2] cannot load " << library << " (error " << GetLastError() << ")" << std::endl;
                return false;
            }
            m_open = reinterpret_cast<decltype(m_open)>(GetProcAddress(module, "recomp_gs_open"));
            m_poll = reinterpret_cast<decltype(m_poll)>(GetProcAddress(module, "recomp_gs_poll"));
            m_close = reinterpret_cast<decltype(m_close)>(GetProcAddress(module, "recomp_gs_close"));
            m_transfer = reinterpret_cast<decltype(m_transfer)>(GetProcAddress(module, "recomp_gs_transfer"));
            m_vsync = reinterpret_cast<decltype(m_vsync)>(GetProcAddress(module, "recomp_gs_vsync"));
            m_setTexture = reinterpret_cast<decltype(m_setTexture)>(GetProcAddress(module, "recomp_gs_set_texture"));
            m_setShapes = reinterpret_cast<decltype(m_setShapes)>(GetProcAddress(module, "recomp_gs_set_shapes"));
            m_setLook = reinterpret_cast<decltype(m_setLook)>(GetProcAddress(module, "recomp_gs_set_look"));
            if (!m_open || !m_poll || !m_close || !m_transfer || !m_vsync)
            {
                std::cerr << "[gs:pcsx2] " << library << " is not the expected renderer library" << std::endl;
                return false;
            }

            std::string snapshot = setting("PS2X_GS_SNAPSHOT", "");
            char snapshotPath[MAX_PATH] = {};
            if (!snapshot.empty() && GetFullPathNameA(snapshot.c_str(), MAX_PATH, snapshotPath, nullptr))
                snapshot = snapshotPath;
            RecompGsConfig config{};
            config.api_version = RECOMP_GS_API_VERSION;
            config.parent_window = window;
            config.renderer = renderer.c_str();
            config.resource_dir = resources.c_str();
            config.data_dir = fullPath;
            config.upscale = upscale;
            config.snapshot_path = snapshot.empty() ? nullptr : snapshot.c_str();
            m_opened = m_open(&config) != 0;
            if (!m_opened)
                std::cerr << "[gs:pcsx2] the " << renderer << " renderer did not start; see " << fullPath << "\\renderer.log" << std::endl;
            if (m_opened && m_setTexture && m_setShapes)
            {
                s_current = this;
                ++s_number;
            }
            return m_opened;
        }

        void transfer(const uint8_t *data, uint32_t sizeBytes) override { m_transfer(data, sizeBytes); }

        void vsync(const GSRegisters &regs) override
        {
            RecompGsRegs out{};
            out.pmode = regs.pmode;
            out.smode1 = regs.smode1;
            out.smode2 = regs.smode2;
            out.srfsh = regs.srfsh;
            out.synch1 = regs.synch1;
            out.synch2 = regs.synch2;
            out.syncv = regs.syncv;
            out.dispfb1 = regs.dispfb1;
            out.display1 = regs.display1;
            out.dispfb2 = regs.dispfb2;
            out.display2 = regs.display2;
            out.extbuf = regs.extbuf;
            out.extdata = regs.extdata;
            out.extwrite = regs.extwrite;
            out.bgcolor = regs.bgcolor;
            out.csr = regs.csr.load(std::memory_order_acquire);
            out.imr = regs.imr;
            out.busdir = regs.busdir;
            out.siglblid = regs.siglblid;
            m_vsync(&out);
        }

        void poll() override
        {
            m_poll();
            if (const gs_renderer::Look &wanted = gs_renderer::look(); m_setLook && wanted != m_look)
            {
                m_look = wanted;
                m_setLook(wanted.smoothing, wanted.supersample, wanted.shape);
            }
        }

        static inline Pcsx2StreamSink *s_current = nullptr;
        static inline uint32_t s_number = 0;
        decltype(&recomp_gs_set_texture) m_setTexture = nullptr; // these two are not in older libraries
        decltype(&recomp_gs_set_shapes) m_setShapes = nullptr;

        void setVisible(bool visible) override
        {
            if (visible == m_visible)
                return;
            m_visible = visible;
            if (const HWND picture = FindWindowExA(m_window, nullptr, "RecompGsPicture", nullptr))
                ShowWindow(picture, visible ? SW_SHOWNA : SW_HIDE);
        }

        void close() override
        {
            if (s_current == this)
                s_current = nullptr;
            if (m_opened)
                m_close();
            m_opened = false;
        }

    private:
        HWND m_window = nullptr;
        bool m_visible = true;
        gs_renderer::Look m_look; // what the renderer starts with
        decltype(&recomp_gs_set_look) m_setLook = nullptr; // not in older libraries
        bool m_opened = false;
        decltype(&recomp_gs_open) m_open = nullptr;
        decltype(&recomp_gs_poll) m_poll = nullptr;
        decltype(&recomp_gs_close) m_close = nullptr;
        decltype(&recomp_gs_transfer) m_transfer = nullptr;
        decltype(&recomp_gs_vsync) m_vsync = nullptr;
    };
}

std::unique_ptr<GSStreamSink> createPcsx2StreamSink(void *windowHandle, const std::string &renderer, float upscale)
{
    auto sink = std::make_unique<Pcsx2StreamSink>();
    if (!sink->open(windowHandle, renderer, upscale))
    {
        std::cerr << "[gs:pcsx2] using the built-in renderer instead" << std::endl;
        return nullptr;
    }
    std::cerr << "[gs:pcsx2] drawing with PCSX2's " << renderer << " renderer" << std::endl;
    return sink;
}

namespace gs_renderer
{
    static_assert(sizeof(PictureVertex) == sizeof(RecompGsVertex) && sizeof(PictureDraw) == sizeof(RecompGsDraw));

    uint32_t pictureNumber() { return Pcsx2StreamSink::s_current ? Pcsx2StreamSink::s_number : 0u; }

    void setPictureTexture(uint32_t id, uint32_t width, uint32_t height, const void *rgba)
    {
        if (Pcsx2StreamSink::s_current)
            Pcsx2StreamSink::s_current->m_setTexture(id, width, height, rgba);
    }

    void setPictureShapes(const PictureShapes *shapes)
    {
        if (!Pcsx2StreamSink::s_current)
            return;
        if (!shapes)
        {
            Pcsx2StreamSink::s_current->m_setShapes(nullptr);
            return;
        }
        const RecompGsShapes out{shapes->width, shapes->height, reinterpret_cast<const RecompGsVertex *>(shapes->vertices), shapes->indices,
                                 reinterpret_cast<const RecompGsDraw *>(shapes->draws), shapes->vertexCount, shapes->indexCount, shapes->drawCount};
        Pcsx2StreamSink::s_current->m_setShapes(&out);
    }
}

#else

std::unique_ptr<GSStreamSink> createPcsx2StreamSink(void *, const std::string &, float)
{
    return nullptr;
}

namespace gs_renderer
{
    uint32_t pictureNumber() { return 0u; }
    void setPictureTexture(uint32_t, uint32_t, uint32_t, const void *) {}
    void setPictureShapes(const PictureShapes *) {}
}

#endif

namespace gs_renderer
{
    namespace
    {
        // PS2X_GS and PS2X_GS_UPSCALE choose the renderer the game starts with.
        Choice initialChoice()
        {
            Choice choice;
            if (const char *name = std::getenv("PS2X_GS"); name && *name)
                choice.name = name;
            if (const char *upscale = std::getenv("PS2X_GS_UPSCALE"); upscale && *upscale)
                choice.upscale = std::strtof(upscale, nullptr);
            return choice;
        }

        Choice g_requested = initialChoice();
        bool g_pending = true;
        Overlay g_overlay = nullptr;
        bool g_debuggerShown = false;
        bool g_debuggerRequested = false;
        std::atomic<bool> g_builtinShown{true};
        std::atomic<bool> g_keepBuiltinDrawing{false};
    }

    void request(const Choice &choice)
    {
        g_requested = choice;
        g_pending = true;
    }

    bool takeRequest(Choice &choice)
    {
        if (!g_pending)
            return false;
        g_pending = false;
        choice = g_requested;
        return true;
    }

    Look &look()
    {
        static Look current;
        return current;
    }

    Status &status()
    {
        static Status current;
        return current;
    }

    void setOverlay(Overlay overlay) { g_overlay = overlay; }
    bool drawOverlay() { return g_overlay && g_overlay(); }

    void setBuiltinShown(bool shown) { g_builtinShown.store(shown, std::memory_order_relaxed); }
    bool builtinDraws()
    {
        return g_builtinShown.load(std::memory_order_relaxed) || g_keepBuiltinDrawing.load(std::memory_order_relaxed);
    }
    void keepBuiltinDrawing()
    {
        if (!g_keepBuiltinDrawing.exchange(true) && !g_builtinShown.load())
            std::cerr << "[gs] the game reads the picture back; the built-in renderer keeps drawing" << std::endl;
    }

    void setDebuggerShown(bool shown) { g_debuggerShown = shown; }
    bool debuggerShown() { return g_debuggerShown; }
    void openDebugger() { g_debuggerRequested = true; }
    bool takeDebuggerRequest() { return std::exchange(g_debuggerRequested, false); }
}
