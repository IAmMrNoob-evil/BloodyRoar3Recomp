#pragma once

// LOCAL: receives a copy of everything the game sends to the GS, in order, before it is decoded.

#include <cstdint>
#include <memory>
#include <string>

struct GSRegisters;

class GSStreamSink
{
public:
    virtual ~GSStreamSink() = default;

    // A run of whole GIF packets; sizeBytes is a multiple of 16.
    virtual void transfer(const uint8_t *data, uint32_t sizeBytes) = 0;
    virtual void vsync(const GSRegisters &regs) = 0;
    // Window thread, once per host frame.
    virtual void poll() = 0;
    // Window thread. Hides the picture so that the game's own window, with its menu, can be seen.
    virtual void setVisible(bool visible) = 0;
    // Window thread. Anything sent afterwards is ignored and never waits.
    virtual void close() = 0;
};

// PCSX2's renderer from recomp_gs.dll: "vulkan", "dx11", "dx12" or "software". Null, after printing why, when it
// cannot start.
std::unique_ptr<GSStreamSink> createPcsx2StreamSink(void *windowHandle, const std::string &renderer, float upscale);
