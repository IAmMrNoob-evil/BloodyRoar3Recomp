// SPDX-License-Identifier: GPL-3.0+
// Local addition (not part of upstream PCSX2): runs PCSX2's GS renderer for a statically recompiled game.
#pragma once

#include <stdint.h>

#define RECOMP_GS_API_VERSION 1u

// Privileged GS registers as the game last wrote them.
typedef struct RecompGsRegs
{
	uint64_t pmode, smode1, smode2, srfsh, synch1, synch2, syncv;
	uint64_t dispfb1, display1, dispfb2, display2;
	uint64_t extbuf, extdata, extwrite, bgcolor;
	uint64_t csr, imr, busdir, siglblid;
} RecompGsRegs;

typedef struct RecompGsConfig
{
	uint32_t api_version;
	void* parent_window; // HWND; the picture is drawn in a child window covering its client area
	const char* renderer; // "vulkan", "dx11", "dx12" or "software"
	const char* resource_dir; // PCSX2's bin/resources
	const char* data_dir; // caches, log; never the user's own PCSX2 folder
	float upscale; // internal resolution multiplier for the hardware renderers
	const char* snapshot_path; // optional: raw picture refreshed every 2 seconds
} RecompGsConfig;

#ifdef RECOMP_GS_BUILD
#define RECOMP_GS_API extern "C" __declspec(dllexport)
#else
#define RECOMP_GS_API extern "C"
#endif

// open, poll and close: call on the thread that owns parent_window.
RECOMP_GS_API int recomp_gs_open(const RecompGsConfig* config);
RECOMP_GS_API void recomp_gs_poll(void);
RECOMP_GS_API void recomp_gs_close(void);
// Any thread; calls must be in the order the game issued them. size is in bytes, a multiple of 16.
RECOMP_GS_API void recomp_gs_transfer(const uint8_t* data, uint32_t size);
RECOMP_GS_API void recomp_gs_vsync(const RecompGsRegs* regs);
// ImGui drawing of the game's own, added to PCSX2's ImGui frame on top of the picture. Any thread.
typedef struct RecompGsVertex // the same as ImDrawVert
{
	float x, y, u, v;
	uint32_t color;
} RecompGsVertex;

typedef struct RecompGsDraw
{
	float clip[4]; // left, top, right, bottom
	uint32_t texture;
	uint32_t first_index, index_count, first_vertex;
} RecompGsDraw;

typedef struct RecompGsShapes
{
	float width, height; // of the area that the coordinates are for
	const RecompGsVertex* vertices;
	const uint16_t* indices;
	const RecompGsDraw* draws;
	uint32_t vertex_count, index_count, draw_count;
} RecompGsShapes;

// How the finished picture is shown: smoothing 0 none, 1 FXAA, 2 SMAA; 4 samples per point when it is made smaller; width / height, 0 for the usual one.
// Any thread, while the game runs. Back to 0 after recomp_gs_open.
RECOMP_GS_API void recomp_gs_set_look(int smoothing, int supersample, float shape);
// Copies a 32-bit RGBA texture; the same id again replaces its pixels. Gone after recomp_gs_close.
RECOMP_GS_API void recomp_gs_set_texture(uint32_t id, uint32_t width, uint32_t height, const void* rgba);
// Copies shapes, which stay on the picture until the next call. Null takes them away.
RECOMP_GS_API void recomp_gs_set_shapes(const RecompGsShapes* shapes);
