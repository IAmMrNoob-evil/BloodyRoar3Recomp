// SPDX-License-Identifier: GPL-3.0+
// Local addition (not part of upstream PCSX2): runs PCSX2's GS renderer for a statically recompiled game.

#include "recomp_gs.h"

#include "common/RedtapeWindows.h"
#include <objbase.h>

#include "common/Console.h"
#include "common/FPControl.h"
#include "common/FileSystem.h"
#include "common/MemorySettingsInterface.h"
#include "common/Path.h"
#include "common/SettingsWrapper.h"
#include "common/Threading.h"

#include "pcsx2/PrecompiledHeader.h"

#include "pcsx2/Config.h"
#include "pcsx2/GS.h"
#include "pcsx2/GS/GS.h"
#include "pcsx2/GS/GSRegs.h"
#include "pcsx2/GS/Renderers/Common/GSDevice.h"
#include "pcsx2/Host.h"
#include "pcsx2/ImGui/ImGuiManager.h"

#include "cpuinfo.h"
#include "imgui.h"
#include "imgui_internal.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace RecompGs
{
	std::optional<WindowInfo> GetWindowInfo();

	enum class Command : u32
	{
		Transfer,
		VSync,
		Resize,
		Look,
	};

	// Commands and their payload are stored in 16-byte units: the renderer reads packets with aligned loads.
	struct alignas(16) Unit
	{
		u32 w[4];
	};

	static constexpr size_t MAX_QUEUED_UNITS = (64 * 1024 * 1024) / sizeof(Unit);
	static constexpr u32 MAX_QUEUED_VSYNCS = 3;
	static constexpr size_t WAKE_BATCH_UNITS = (256 * 1024) / sizeof(Unit);

	static MemorySettingsInterface s_settings;
	static HWND s_parent = nullptr;
	static HWND s_child = nullptr;
	static u32 s_width = 640;
	static u32 s_height = 480;
	static GSRendererType s_renderer = GSRendererType::SW;
	static std::string s_snapshot_path;

	static std::thread s_thread;
	static std::mutex s_mutex;
	static std::condition_variable s_wake; // work arrived, or stopping
	static std::condition_variable s_space; // the GS thread took the queue
	static std::vector<Unit> s_queue;
	static u32 s_queued_vsyncs = 0;
	static bool s_running = false;
	static bool s_opened = false;
	static bool s_open_finished = false;

	alignas(32) static u8 s_regs[0x2000];
	static RecompGsRegs s_last_regs = {};

	// The game's own ImGui drawing.
	struct Texture
	{
		u32 width = 0, height = 0;
		std::vector<u8> pixels;
		bool changed = false;
		ImTextureData* data = nullptr; // GS thread only
	};
	static std::mutex s_shapes_mutex;
	static std::map<u32, Texture> s_textures;
	static float s_shapes_width = 0.0f, s_shapes_height = 0.0f;
	static std::vector<RecompGsVertex> s_vertices;
	static std::vector<u16> s_indices;
	static std::vector<RecompGsDraw> s_draws;

	static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
	{
		switch (msg)
		{
			case WM_NCHITTEST:
				return HTTRANSPARENT; // mouse input belongs to the game's window
			case WM_ERASEBKGND:
				return 1;
			case WM_PAINT:
				ValidateRect(hwnd, nullptr);
				return 0;
			default:
				return DefWindowProcW(hwnd, msg, wParam, lParam);
		}
	}

	static void Push(Command cmd, u32 arg0, u32 arg1, const void* payload, size_t bytes)
	{
		std::unique_lock lock(s_mutex);
		// Make the game wait for the renderer rather than letting frames pile up. The window's thread must not
		// wait: the renderer may be sending its window a message. It only repeats frames, so those can be dropped.
		const bool window_thread = GetCurrentThreadId() == GetWindowThreadProcessId(s_child, nullptr);
		if (window_thread && cmd == Command::VSync && s_queued_vsyncs != 0)
			return;
		s_space.wait(lock, [window_thread] { return window_thread || !s_running || (s_queue.size() < MAX_QUEUED_UNITS && s_queued_vsyncs < MAX_QUEUED_VSYNCS); });
		if (!s_running)
			return;

		const size_t units = (bytes + sizeof(Unit) - 1) / sizeof(Unit);
		const size_t pos = s_queue.size();
		s_queue.resize(pos + 1 + units);
		s_queue[pos] = Unit{{static_cast<u32>(cmd), static_cast<u32>(units), arg0, arg1}};
		if (bytes != 0)
			std::memcpy(&s_queue[pos + 1], payload, bytes);
		if (cmd == Command::VSync)
			s_queued_vsyncs++;
		lock.unlock();
		// Waking the renderer is a system call, and a fight sends thousands of small packets per picture. Let them
		// build up; anything else wakes it at once, and every picture ends with a VSync. As in the BR4 port.
		if (cmd != Command::Transfer || (pos < WAKE_BATCH_UNITS && pos + 1 + units >= WAKE_BATCH_UNITS))
			s_wake.notify_one();
	}

	// Every transfer starts with a GIF tag and stands alone, but one can be cut short. PCSX2 would take the next
	// transfer as the rest of it and lose its place, so shorten the last tag to the data that is really there.
	static u32 TrimTransfer(Unit* data, u32 units)
	{
		u32 pos = 0;
		while (pos < units)
		{
			u64 tag;
			std::memcpy(&tag, &data[pos], sizeof(tag));
			const u32 nloop = static_cast<u32>(tag & 0x7FFF);
			const u32 flg = static_cast<u32>(tag >> 58) & 3;
			const u32 nreg = (static_cast<u32>(tag >> 60) & 15) ? (static_cast<u32>(tag >> 60) & 15) : 16;
			const u32 left = units - pos - 1;
			// PACKED uses a unit per register, REGLIST half a unit, IMAGE one per loop.
			const u32 need = flg == 0 ? nloop * nreg : flg == 1 ? (nloop * nreg + 1) / 2 : nloop;
			if (need > left)
			{
				const u32 fits = flg == 0 ? left / nreg : flg == 1 ? left * 2 / nreg : left;
				const u32 used = flg == 0 ? fits * nreg : flg == 1 ? (fits * nreg + 1) / 2 : fits;
				tag = (tag & ~static_cast<u64>(0x7FFF)) | fits;
				std::memcpy(&data[pos], &tag, sizeof(tag));
				return pos + 1 + used;
			}
			pos += 1 + need;
		}
		return units;
	}

	static u32 Microseconds()
	{
		return static_cast<u32>(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
	}

	// RECOMP_GS_DELAY_LOG=1 prints how long after the game finished a picture it was handed to Windows.
	static void LogDelay(u32 finished)
	{
		static const bool on = std::getenv("RECOMP_GS_DELAY_LOG") != nullptr;
		static u32 count = 0, most = 0;
		static u64 total = 0;
		if (!on)
			return;
		const u32 delay = Microseconds() - finished;
		total += delay;
		most = std::max(most, delay);
		if (++count == 300)
		{
			std::fprintf(stderr, "[gs-delay] 300 pictures: average %.2f ms, longest %.2f ms\n", total / 300000.0, most / 1000.0);
			count = most = 0;
			total = 0;
		}
	}

	static void SetReg(u32 offset, u64 value)
	{
		std::memcpy(s_regs + offset, &value, sizeof(value));
	}

	// Adds the game's shapes to PCSX2's ImGui frame. PCSX2 begins one after each picture and ends it with the next.
	static void DrawShapes()
	{
		static int drawn_frame = -1;
		if (!ImGui::GetCurrentContext() || ImGui::GetFrameCount() == drawn_frame)
			return; // the last picture was skipped, and the frame still holds the shapes
		drawn_frame = ImGui::GetFrameCount();

		std::unique_lock lock(s_shapes_mutex);
		if (s_draws.empty())
			return;
		for (auto& [id, texture] : s_textures)
		{
			if (!texture.changed)
				continue;
			texture.changed = false;
			const bool created = !texture.data;
			if (created)
			{
				texture.data = IM_NEW(ImTextureData)();
				texture.data->Create(ImTextureFormat_RGBA32, static_cast<int>(texture.width), static_cast<int>(texture.height));
				texture.data->RefCount = 1;
				ImGui::RegisterUserTexture(texture.data);
			}
			std::memcpy(texture.data->GetPixels(), texture.pixels.data(), texture.pixels.size());
			if (!created && texture.data->Status == ImTextureStatus_OK)
			{
				texture.data->UpdateRect = {0, 0, static_cast<unsigned short>(texture.width), static_cast<unsigned short>(texture.height)};
				texture.data->SetStatus(ImTextureStatus_WantUpdates);
			}
		}

		ImDrawList* const list = ImGui::GetForegroundDrawList();
		const ImVec2 display = ImGui::GetIO().DisplaySize;
		const float sx = display.x / s_shapes_width, sy = display.y / s_shapes_height;
		for (const RecompGsDraw& draw : s_draws)
		{
			const auto texture = s_textures.find(draw.texture);
			if (texture == s_textures.end() || !texture->second.data || draw.index_count == 0 ||
				static_cast<size_t>(draw.first_index) + draw.index_count > s_indices.size())
				continue;
			const u16* const indices = &s_indices[draw.first_index];
			const auto [low, high] = std::minmax_element(indices, indices + draw.index_count);
			const u32 first = *low, count = *high - first + 1u;
			if (static_cast<size_t>(draw.first_vertex) + *high >= s_vertices.size())
				continue;
			list->PushClipRect(ImVec2(draw.clip[0] * sx, draw.clip[1] * sy), ImVec2(draw.clip[2] * sx, draw.clip[3] * sy), false);
			list->PushTexture(texture->second.data->GetTexRef());
			list->PrimReserve(static_cast<int>(draw.index_count), static_cast<int>(count));
			const u32 base = list->_VtxCurrentIdx;
			for (u32 i = 0; i < draw.index_count; i++)
				list->PrimWriteIdx(static_cast<ImDrawIdx>(base + indices[i] - first));
			for (u32 i = 0; i < count; i++)
			{
				const RecompGsVertex& v = s_vertices[draw.first_vertex + first + i];
				list->PrimWriteVtx(ImVec2(v.x * sx, v.y * sy), ImVec2(v.u, v.v), v.color);
			}
			list->PopTexture();
			list->PopClipRect();
		}
	}

	static void VSync(const RecompGsRegs& r)
	{
		GSPrivRegSet* const regs = reinterpret_cast<GSPrivRegSet*>(s_regs);
		u64 smode1 = r.smode1;
		if (smode1 == 0)
		{
			// The console's SetGsCrt fills this in; the recompiled runtime does not. PCSX2 reads the video
			// standard from CMOD, where 2 is NTSC (see GSState::GetVideoMode).
			GSRegSMODE1 ntsc = {};
			ntsc.CMOD = 2;
			std::memcpy(&smode1, &ntsc, sizeof(smode1));
		}
		u64 syncv = r.syncv;
		if (syncv == 0)
		{
			// The same for SYNCV, with the console's NTSC values. PCSX2 joins the odd and even lines only if its lowest bit is
			// set (GSState::isReallyInterlaced). Without that the picture jumps up and down by a line.
			syncv = (r.smode2 & 1) ? 0x00C7800601A01801ull : 0x00C7800601A01802ull;
		}

#define OFFSET_OF(field) static_cast<u32>(reinterpret_cast<u8*>(&regs->field) - s_regs)
		SetReg(OFFSET_OF(PMODE), r.pmode);
		SetReg(OFFSET_OF(SMODE1), smode1);
		SetReg(OFFSET_OF(SMODE2), r.smode2);
		SetReg(OFFSET_OF(SRFSH), r.srfsh);
		SetReg(OFFSET_OF(SYNCH1), r.synch1);
		SetReg(OFFSET_OF(SYNCH2), r.synch2);
		SetReg(OFFSET_OF(SYNCV), syncv);
		SetReg(OFFSET_OF(DISP[0].DISPFB), r.dispfb1);
		SetReg(OFFSET_OF(DISP[0].DISPLAY), r.display1);
		SetReg(OFFSET_OF(DISP[1].DISPFB), r.dispfb2);
		SetReg(OFFSET_OF(DISP[1].DISPLAY), r.display2);
		SetReg(OFFSET_OF(EXTBUF), r.extbuf);
		SetReg(OFFSET_OF(EXTDATA), r.extdata);
		SetReg(OFFSET_OF(EXTWRITE), r.extwrite);
		SetReg(OFFSET_OF(BGCOLOR), r.bgcolor);
		SetReg(OFFSET_OF(CSR), r.csr);
		SetReg(OFFSET_OF(IMR), r.imr);
		SetReg(OFFSET_OF(BUSDIR), r.busdir);
		SetReg(OFFSET_OF(SIGLBLID), r.siglblid);
#undef OFFSET_OF

		RecompGsRegs a = r, b = s_last_regs;
		a.csr = b.csr = 0;
		const bool registers_written = std::memcmp(&a, &b, sizeof(a)) != 0;
		s_last_regs = r;

		DrawShapes();

		// RECOMP_GS_FIELDS=<file>: what the game shows with each picture, to find shaking pictures.
		static std::FILE* const fields = std::getenv("RECOMP_GS_FIELDS") ? std::fopen(std::getenv("RECOMP_GS_FIELDS"), "w") : nullptr;
		if (fields)
			std::fprintf(fields, "%llu field %d smode2 %llX pmode %llX fb %llX %llX display %llX %llX\n", static_cast<unsigned long long>(Microseconds()),
				(r.csr & 0x2000) ? 1 : 0, static_cast<unsigned long long>(r.smode2), static_cast<unsigned long long>(r.pmode),
				static_cast<unsigned long long>(r.dispfb1), static_cast<unsigned long long>(r.dispfb2),
				static_cast<unsigned long long>(r.display1), static_cast<unsigned long long>(r.display2));

		// As in MTGS: CSR bit 13 is the field.
		GSvsync((r.csr & 0x2000) ? 0 : 1, registers_written);
	}

	static void SaveSnapshot()
	{
		u32 header[4] = {};
		std::vector<u32> pixels;
		if (!GSSaveSnapshotToMemory(640, 480, true, false, &header[0], &header[1], &pixels))
			return;
		const std::string temporary = s_snapshot_path + ".tmp";
		if (std::FILE* fp = FileSystem::OpenCFile(temporary.c_str(), "wb"))
		{
			std::fwrite(header, sizeof(header), 1, fp);
			std::fwrite(pixels.data(), sizeof(u32), pixels.size(), fp);
			std::fclose(fp);
			FileSystem::RenamePath(temporary.c_str(), s_snapshot_path.c_str());
		}
	}

	static void ThreadMain()
	{
		Threading::SetNameOfCurrentThread("PCSX2 GS");
		CoInitializeEx(nullptr, COINIT_MULTITHREADED);
		FPControlRegister::SetCurrent(FPControlRegister::GetDefault());

		const bool opened = GSopen(EmuConfig.GS, s_renderer, s_regs, GSVSyncMode::Disabled, false);
		if (opened)
			GSreset(true);
		{
			std::unique_lock lock(s_mutex);
			s_opened = opened;
			s_running = opened;
			s_open_finished = true;
		}
		s_space.notify_all();

		auto next_snapshot = std::chrono::steady_clock::now();
		std::vector<Unit> work;
		while (opened)
		{
			work.clear();
			{
				std::unique_lock lock(s_mutex);
				s_wake.wait(lock, [] { return !s_running || !s_queue.empty(); });
				if (!s_running)
					break;
				work.swap(s_queue);
			}
			s_space.notify_all();

			for (size_t pos = 0; pos < work.size();)
			{
				const Unit& head = work[pos];
				const u32 units = head.w[1];
				const u8* payload = reinterpret_cast<const u8*>(work.data() + pos + 1);
				switch (static_cast<Command>(head.w[0]))
				{
					case Command::Transfer:
						GSgifTransfer(payload, TrimTransfer(work.data() + pos + 1, units));
						break;
					case Command::VSync:
					{
						RecompGsRegs regs;
						std::memcpy(&regs, payload, sizeof(regs));
						VSync(regs);
						LogDelay(head.w[2]);
						{
							std::unique_lock lock(s_mutex);
							s_queued_vsyncs--;
						}
						s_space.notify_all();
						if (!s_snapshot_path.empty() && std::chrono::steady_clock::now() >= next_snapshot)
						{
							SaveSnapshot();
							next_snapshot = std::chrono::steady_clock::now() + std::chrono::seconds(2);
						}
						break;
					}
					case Command::Resize:
						GSResizeDisplayWindow(head.w[2], head.w[3], 1.0f);
						break;
					case Command::Look:
					{
						float shape;
						std::memcpy(&shape, &head.w[3], sizeof(shape));
						EmuConfig.CurrentAspectRatio = AspectRatioType::RAuto4_3_3_2;
						EmuConfig.CurrentCustomAspectRatio = shape;
						EmuConfig.GS.FXAA = (head.w[2] & 1) != 0;
						EmuConfig.GS.TVShader = (head.w[2] & 2) ? 6 : 0; // 6 is SUPERSAMPLE_4xRGSS, see GSRenderer.cpp
						GSDevice::s_smaa = (head.w[2] & 4) != 0;
						GSUpdateConfig(EmuConfig.GS);
						break;
					}
				}
				pos += 1 + units;
			}
		}

		if (opened)
			GSclose();
		{
			// PCSX2's ImGui, which knew these textures, is gone now.
			std::unique_lock lock(s_shapes_mutex);
			for (auto& [id, texture] : s_textures)
				if (texture.data)
					IM_DELETE(texture.data);
			s_textures.clear();
			s_draws.clear();
		}
		CoUninitialize();
	}

	static bool Configure(const RecompGsConfig& config)
	{
		const std::string renderer(config.renderer ? config.renderer : "");
		if (renderer == "vulkan")
			s_renderer = GSRendererType::VK;
		else if (renderer == "dx11")
			s_renderer = GSRendererType::DX11;
		else if (renderer == "dx12")
			s_renderer = GSRendererType::DX12;
		else if (renderer == "software")
			s_renderer = GSRendererType::SW;
		else
			return false;

		if (!cpuinfo_initialize() || !cpuinfo_has_x86_sse4_1())
			return false;

		EmuFolders::Resources = config.resource_dir;
		EmuFolders::DataRoot = config.data_dir;
		EmuFolders::AppRoot = config.data_dir;
		EmuFolders::Settings = Path::Combine(EmuFolders::DataRoot, "inis");
		if (!FileSystem::DirectoryExists(EmuFolders::Resources.c_str()) ||
			!FileSystem::CreateDirectoryPath(EmuFolders::DataRoot.c_str(), true))
			return false;
		Log::SetFileOutputLevel(LOGLEVEL_INFO, Path::Combine(EmuFolders::DataRoot, "renderer.log"));

		// PCSX2's defaults, as VMManager::SetDefaultSettings sets them. Only the graphics settings: the others need parts of
		// PCSX2 that are not here.
		EmuFolders::SetDefaults(s_settings);
		{
			Pcsx2Config::GSOptions defaults;
			SettingsSaveWrapper wrapper(s_settings);
			defaults.LoadSave(wrapper);
		}
		s_settings.SetIntValue("EmuCore/GS", "extrathreads", cpuinfo_get_cores_count() > 3 ? 3 : 2);
		s_settings.SetIntValue("EmuCore/GS", "Renderer", static_cast<int>(s_renderer));
		s_settings.SetFloatValue("EmuCore/GS", "upscale_multiplier", config.upscale > 0.0f ? config.upscale : 1.0f);
		s_settings.SetBoolValue("EmuCore/GS", "VsyncEnable", false);
		// No PCSX2 messages over the game (Bloody Roar 4 sends them to the log instead).
		s_settings.SetIntValue("EmuCore/GS", "OsdMessagesPos", static_cast<int>(OsdOverlayPos::None));
		if (const char* mode = std::getenv("RECOMP_GS_DEINTERLACE"))
			s_settings.SetIntValue("EmuCore/GS", "deinterlace_mode", std::atoi(mode));
		if (const char* threads = std::getenv("RECOMP_GS_SW_THREADS"))
			s_settings.SetIntValue("EmuCore/GS", "extrathreads", std::atoi(threads));
		EmuFolders::LoadConfig(s_settings);
		FileSystem::CreateDirectoryPath(EmuFolders::Cache.c_str(), true);
		{
			SettingsLoadWrapper wrapper(s_settings);
			EmuConfig.GS.LoadSave(wrapper);
		}

		return true;
	}

	static bool CreateChildWindow()
	{
		HMODULE module = nullptr;
		GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			reinterpret_cast<LPCWSTR>(&WndProc), &module);
		WNDCLASSEXW wc = {};
		wc.cbSize = sizeof(wc);
		wc.lpfnWndProc = WndProc;
		wc.hInstance = module;
		wc.lpszClassName = L"RecompGsPicture";
		RegisterClassExW(&wc);

		RECT rc = {};
		GetClientRect(s_parent, &rc);
		if (rc.right > 0 && rc.bottom > 0)
		{
			s_width = static_cast<u32>(rc.right);
			s_height = static_cast<u32>(rc.bottom);
		}
		// Keep the parent's own drawing from covering the picture.
		SetWindowLongPtrW(s_parent, GWL_STYLE, GetWindowLongPtrW(s_parent, GWL_STYLE) | WS_CLIPCHILDREN);
		s_child = CreateWindowExW(WS_EX_NOPARENTNOTIFY, wc.lpszClassName, L"", WS_CHILD | WS_VISIBLE | WS_DISABLED,
			0, 0, static_cast<int>(s_width), static_cast<int>(s_height), s_parent, nullptr, module, nullptr);
		return s_child != nullptr;
	}
} // namespace RecompGs

std::optional<WindowInfo> RecompGs::GetWindowInfo()
{
	WindowInfo wi;
	wi.type = WindowInfo::Type::Win32;
	wi.window_handle = s_child;
	wi.surface_width = s_width;
	wi.surface_height = s_height;
	wi.surface_scale = 1.0f;
	return wi;
}

int recomp_gs_open(const RecompGsConfig* config)
{
	using namespace RecompGs;
	if (!config || config->api_version != RECOMP_GS_API_VERSION || !config->parent_window ||
		!config->resource_dir || !config->data_dir || s_thread.joinable())
		return 0;

	s_parent = static_cast<HWND>(config->parent_window);
	s_snapshot_path = config->snapshot_path ? config->snapshot_path : "";

	// PCSX2 loads these by name only, which would search next to the game instead of next to this library.
	{
		wchar_t path[MAX_PATH] = {};
		HMODULE module = nullptr;
		GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			reinterpret_cast<LPCWSTR>(&WndProc), &module);
		GetModuleFileNameW(module, path, MAX_PATH);
		std::wstring dir(path);
		dir.resize(dir.find_last_of(L'\\') + 1);
		for (const wchar_t* name : {L"shaderc_shared.dll", L"dxcompiler.dll"})
			LoadLibraryExW((dir + name).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
	}

	if (!Configure(*config))
		return 0;
	if (!CreateChildWindow())
		return 0;

	// Nothing may be left over from a renderer that was closed earlier.
	EmuConfig.CurrentCustomAspectRatio = 0.0f;
	GSDevice::s_smaa = false;
	s_queue.clear();
	s_queued_vsyncs = 0;
	s_last_regs = {};
	s_opened = false;
	s_open_finished = false;
	s_thread = std::thread(ThreadMain);

	// The driver may send messages to the window while it is being set up, so keep handling them.
	for (;;)
	{
		{
			std::unique_lock lock(s_mutex);
			if (s_open_finished)
				break;
		}
		MSG msg;
		while (PeekMessageW(&msg, s_child, 0, 0, PM_REMOVE))
			DispatchMessageW(&msg);
		Sleep(1);
	}
	if (!s_opened)
	{
		s_thread.join();
		DestroyWindow(s_child);
		s_child = nullptr;
		return 0;
	}
	return 1;
}

void recomp_gs_poll(void)
{
	using namespace RecompGs;
	if (!s_child)
		return;
	RECT rc = {};
	GetClientRect(s_parent, &rc);
	const u32 width = static_cast<u32>(rc.right), height = static_cast<u32>(rc.bottom);
	if (width == 0 || height == 0 || (width == s_width && height == s_height))
		return; // minimized, or unchanged
	s_width = width;
	s_height = height;
	SetWindowPos(s_child, nullptr, 0, 0, static_cast<int>(width), static_cast<int>(height), SWP_NOZORDER | SWP_NOACTIVATE);
	Push(Command::Resize, width, height, nullptr, 0);
}

void recomp_gs_transfer(const uint8_t* data, uint32_t size)
{
	if (data && size >= 16)
		RecompGs::Push(RecompGs::Command::Transfer, 0, 0, data, size & ~15u);
}

void recomp_gs_vsync(const RecompGsRegs* regs)
{
	if (regs)
		RecompGs::Push(RecompGs::Command::VSync, RecompGs::Microseconds(), 0, regs, sizeof(*regs));
}

void recomp_gs_set_look(int smoothing, int supersample, float shape)
{
	u32 bits;
	std::memcpy(&bits, &shape, sizeof(bits));
	RecompGs::Push(RecompGs::Command::Look, (smoothing == 1 ? 1u : 0u) | (supersample ? 2u : 0u) | (smoothing == 2 ? 4u : 0u), bits, nullptr, 0);
}

void recomp_gs_set_texture(uint32_t id, uint32_t width, uint32_t height, const void* rgba)
{
	using namespace RecompGs;
	if (!rgba || width == 0 || height == 0 || width > 8192 || height > 8192)
		return;
	std::unique_lock lock(s_shapes_mutex);
	Texture& texture = s_textures[id];
	if (texture.data && (texture.width != width || texture.height != height))
		return; // ImGui gives a texture of another size another id
	texture.width = width;
	texture.height = height;
	texture.pixels.assign(static_cast<const u8*>(rgba), static_cast<const u8*>(rgba) + static_cast<size_t>(width) * height * 4);
	texture.changed = true;
}

void recomp_gs_set_shapes(const RecompGsShapes* shapes)
{
	using namespace RecompGs;
	std::unique_lock lock(s_shapes_mutex);
	s_draws.clear();
	if (!shapes || shapes->width <= 0.0f || shapes->height <= 0.0f)
		return;
	s_shapes_width = shapes->width;
	s_shapes_height = shapes->height;
	s_vertices.assign(shapes->vertices, shapes->vertices + shapes->vertex_count);
	s_indices.assign(shapes->indices, shapes->indices + shapes->index_count);
	s_draws.assign(shapes->draws, shapes->draws + shapes->draw_count);
}

void recomp_gs_close(void)
{
	using namespace RecompGs;
	{
		std::unique_lock lock(s_mutex);
		s_running = false;
	}
	s_wake.notify_all();
	s_space.notify_all();
	// Closing the device can send messages to the window, which this thread owns.
	if (s_thread.joinable())
	{
		HANDLE handle = s_thread.native_handle();
		while (MsgWaitForMultipleObjects(1, &handle, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1)
		{
			MSG msg;
			while (PeekMessageW(&msg, s_child, 0, 0, PM_REMOVE))
				DispatchMessageW(&msg);
		}
		s_thread.join();
	}
	if (s_child)
	{
		DestroyWindow(s_child);
		s_child = nullptr;
	}
}
