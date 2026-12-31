#pragma once

// LOCAL: lets the game's menu pick the renderer while the game runs. Window thread only,
// apart from builtinDraws and keepBuiltinDrawing.

#include <cstdint>
#include <string>

namespace gs_renderer
{
    struct Choice
    {
        std::string name = "builtin"; // or vulkan, dx11, dx12, software (PCSX2's)
        float upscale = 1.0f;         // PCSX2's Vulkan and DirectX renderers only
    };

    // Takes effect at the start of the next host frame.
    void request(const Choice &choice);
    bool takeRequest(Choice &choice);

    // What is really drawing; "builtin" with failed set when the requested one could not start.
    struct Status
    {
        Choice active;
        bool failed = false;
    };
    Status &status();

    // How the finished picture is shown. Changes at once, without starting the renderer again. Window thread only.
    struct Look
    {
        int smoothing = 0;        // 1 FXAA, 2 SMAA; PCSX2's renderers only
        bool supersample = false; // 4 samples per point when a bigger picture is made smaller; PCSX2's hardware renderers only
        float shape = 0.0f;       // width / height, for example 16/9; 0 is the usual shape of the PS2
        bool operator==(const Look &) const = default;
    };
    Look &look();

    // Drawn over the picture every host frame, between BeginDrawing and EndDrawing. While it returns true, the
    // runtime debugger is not drawn.
    using Overlay = bool (*)();
    void setOverlay(Overlay overlay);
    bool drawOverlay();

    // The built-in renderer does not draw while a PCSX2 picture is shown, which saves most of a core in 3D scenes.
    // It still follows uploads and copies, and its picture is right again a frame or two after it is asked to draw.
    void setBuiltinShown(bool shown);
    bool builtinDraws();
    // The game reads the picture back, and only the built-in renderer can answer: it draws from now on.
    void keepBuiltinDrawing();

    // The runtime debugger (F1).
    void setDebuggerShown(bool shown);
    bool debuggerShown();
    void openDebugger(); // from the menu, which gets the keys while it is open
    bool takeDebuggerRequest();

    // ImGui drawing for a PCSX2 picture, which covers what the window itself draws. PCSX2 adds it to its own ImGui frame.
    struct PictureVertex // the same as ImDrawVert
    {
        float x, y, u, v;
        uint32_t color;
    };
    struct PictureDraw
    {
        float clip[4]; // left, top, right, bottom
        uint32_t texture;
        uint32_t firstIndex, indexCount, firstVertex;
    };
    struct PictureShapes
    {
        float width, height; // of the area that the coordinates are for
        const PictureVertex *vertices;
        const uint16_t *indices;
        const PictureDraw *draws;
        uint32_t vertexCount, indexCount, drawCount;
    };
    // 0 without a PCSX2 picture. A new number means a new picture, which has no textures yet.
    uint32_t pictureNumber();
    void setPictureTexture(uint32_t id, uint32_t width, uint32_t height, const void *rgba);
    void setPictureShapes(const PictureShapes *shapes); // stays until the next call; null takes it away
}
