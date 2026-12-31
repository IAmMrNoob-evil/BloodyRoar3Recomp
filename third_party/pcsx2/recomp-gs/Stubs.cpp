// SPDX-FileCopyrightText: PS2Recomp contributors
// SPDX-License-Identifier: GPL-3.0+
//
// Local addition (not part of upstream PCSX2), from the Bloody Roar 4 port: everything PCSX2's GS expects from the rest of
// PCSX2 (host UI, VM, capture, dumps, texture replacements, controller and memory-card settings). The GS here runs
// inside a recompiled game, so most of these do nothing.

#include "BuildVersion.h"
#include "Config.h"
#include "Counters.h"
#include "DebugTools/Debug.h"
#include "GS/GSCapture.h"
#include "GS/GSDump.h"
#include "GS/GSPng.h"
#include "GS/Renderers/Common/GSDevice.h"
#include "GS/Renderers/DX11/D3D.h"
#include "GS/Renderers/HW/GSTextureReplacements.h"
#include "GSDumpReplayer.h"
#include "Host.h"
#include "Host/AudioStream.h"
#include "ImGui/FullscreenUI.h"
#include "ImGui/ImGuiManager.h"
#include "MTGS.h"
#include "Memory.h"
#include "PerformanceMetrics.h"
#include "R5900.h"
#include "SIO/Memcard/MemoryCardFile.h"
#include "SIO/Pad/Pad.h"
#include "USB/USB.h"
#include "VMManager.h"

#include "common/Console.h"
#include "common/CrashHandler.h"
#include "common/HostSys.h"
#include "common/Image.h"
#include "common/RedtapeWindows.h"
#include "common/Timer.h"
#include "common/WindowInfo.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>

namespace RecompGs
{
	std::optional<WindowInfo> GetWindowInfo(); // Main.cpp
}

// ---- globals other PCSX2 code owns -------------------------------------------------
bool FMVstarted = false;
alignas(__pagealignsize) u8 eeHw[Ps2MemSize::Hardware];
alignas(16) cpuRegistersPack _cpuRegistersPack = {};

namespace BuildVersion
{
	const char* GitTag = "ps2recomp";
	bool GitTaggedCommit = false;
	int GitTagHi = 0;
	int GitTagMid = 0;
	int GitTagLo = 0;
}

// ---- Host -------------------------------------------------------------------------
namespace Host
{
	bool IsFullscreen() { return false; }
	void SetFullscreen(bool) {}
	void RunOnCPUThread(std::function<void()> function, bool)
	{
		if (function)
			function();
	}

	const char* TranslateToCString(const std::string_view, const std::string_view msg)
	{
		// Callers keep the pointer, so hand out stable copies.
		static std::mutex s_lock;
		static std::unordered_map<std::string, std::string> s_strings;
		std::lock_guard lock(s_lock);
		std::string key(msg);
		auto it = s_strings.find(key);
		if (it == s_strings.end())
			it = s_strings.emplace(key, key).first;
		return it->second.c_str();
	}

	std::string_view TranslateToStringView(const std::string_view context, const std::string_view msg)
	{
		return TranslateToCString(context, msg);
	}

	std::string TranslateToString(const std::string_view, const std::string_view msg)
	{
		return std::string(msg);
	}

	void AddKeyedOSDMessage(std::string, std::string message, float)
	{
		Console.WriteLn("[GS] %s", message.c_str());
	}

	void AddIconOSDMessage(std::string, const char*, const std::string_view message, float)
	{
		Console.WriteLn("[GS] %.*s", static_cast<int>(message.size()), message.data());
	}

	void ReportErrorAsync(const std::string_view title, const std::string_view message)
	{
		std::string text = std::string(title) + ": " + std::string(message);
		std::fprintf(stderr, "[GS error] %s\n", text.c_str());
	}

	void ReportFormattedErrorAsync(const std::string_view title, const char* format, ...)
	{
		char buf[2048];
		va_list ap;
		va_start(ap, format);
		std::vsnprintf(buf, sizeof(buf), format, ap);
		va_end(ap);
		ReportErrorAsync(title, buf);
	}

	bool GetBaseBoolSettingValue(const char*, const char*, bool default_value)
	{
		return default_value;
	}

	std::string GetStringSettingValue(const char*, const char*, const char* default_value)
	{
		return default_value ? default_value : "";
	}

	std::optional<WindowInfo> AcquireRenderWindow(bool)
	{
		return RecompGs::GetWindowInfo();
	}

	void ReleaseRenderWindow() {}
	void BeginPresentFrame() {}
}

// ---- VM / emulator ----------------------------------------------------------------
namespace VMManager
{
	std::string GetDiscSerial() { return "SLUS-20212"; }
	std::string GetTitle(bool) { return "Bloody Roar 3"; }
	u32 GetDiscCRC() { return 0; }
	bool HasValidVM() { return true; }

	namespace Internal
	{
		const std::vector<u32>& GetSoftwareRendererProcessorList()
		{
			static const std::vector<u32> none;
			return none;
		}
	}
}

namespace SysMemory
{
	u8* GetCodePtr(size_t offset)
	{
		// Only the software renderer's code generator uses this (SWrec range).
		static u8* s_base = [] {
			u8* base = static_cast<u8*>(VirtualAlloc(nullptr, HostMemoryMap::CodeSize, MEM_RESERVE, PAGE_NOACCESS));
			if (base)
				VirtualAlloc(base + HostMemoryMap::SWrecOffset, HostMemoryMap::SWrecSize, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
			return base;
		}();
		return s_base ? s_base + offset : nullptr;
	}
}

// PCSX2's graphics thread is Main.cpp's here. Only hotkeys, which this has none of, call these.
namespace MTGS
{
	void WaitGS(bool, bool, bool) {}
	void ApplySettings() {}
	void ToggleSoftwareRendering() {}
	void RunOnGSThread(AsyncCallType) {}
}

double GetVerticalFrequency() { return 59.94; }
const char* ReportVideoMode() { return "NTSC"; }
const char* ReportInterlaceMode() { return ""; }

PageFaultHandler::HandlerResult PageFaultHandler::HandlePageFault(void*, void*, bool)
{
	return HandlerResult::ExecuteNextHandler;
}

namespace CrashHandler
{
	void WriteDumpForCaller() {}
}

namespace PerformanceMetrics
{
	void Update(bool, bool, bool) {}
	void OnGPUPresent(float, u64, u64) {}
	void SetGSSWThreadCount(u32) {}
	void SetGSSWThread(u32, Threading::ThreadHandle) {}
	InternalFPSMethod GetInternalFPSMethod() { return InternalFPSMethod::None; }
	void StartSavingMetrics(u32) {}
	bool IsSavingMetrics() { return false; }
	void DumpSavedMetrics() {}
}

// ---- overlay: only the shapes that Main.cpp adds, no windows, text or messages of PCSX2 ----------------
namespace ImGuiManager
{
	static Common::Timer s_last_frame;

	static void UpdateSize()
	{
		ImGui::GetIO().DisplaySize = ImVec2(static_cast<float>(g_gs_device->GetWindowWidth()), static_cast<float>(g_gs_device->GetWindowHeight()));
	}

	void NewFrame()
	{
		ImGui::GetIO().DeltaTime = std::max(static_cast<float>(s_last_frame.GetTimeSecondsAndReset()), 0.0001f);
		ImGui::NewFrame();
	}

	bool Initialize()
	{
		ImGui::CreateContext();
		ImGuiIO& io = ImGui::GetIO();
		io.IniFilename = nullptr;
		io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures;
		io.DisplayFramebufferScale = ImVec2(1, 1);
		UpdateSize();
		NewFrame();
		return true;
	}

	void Shutdown(bool)
	{
		if (g_gs_device)
			g_gs_device->DestroyImGuiTextures();
		if (ImGui::GetCurrentContext())
			ImGui::DestroyContext();
	}

	void SkipFrame()
	{
		ImGui::EndFrame();
		NewFrame();
	}

	void WindowResized()
	{
		if (g_gs_device && ImGui::GetCurrentContext())
			UpdateSize();
	}

	void RenderOSD() {}
	void RequestScaleUpdate() {}
	void ReloadFonts() {}
}

// PCSX2 sets ImGui up for FreeType, a library this does without. No text is drawn, so ImGui's built-in one will do.
namespace ImGuiFreeType
{
	const ImFontLoader* GetFontLoader() { return ImFontAtlasGetFontLoaderForStbTruetype(); }
}

namespace FullscreenUI
{
	float GetBackgroundBlurScale() { return 0.0f; } // above 0 blurs the whole picture, as behind PCSX2's menu
	void Render() {}
}

// ---- capture, dumps, screenshots: not offered ---------------------------------------
namespace GSCapture
{
	bool BeginCapture(float, GSVector2i, float, std::string) { return false; }
	bool DeliverVideoFrame(GSTexture*) { return false; }
	void EndCapture() {}
	bool IsCapturing() { return false; }
	bool IsCapturingVideo() { return false; }
	std::string GetNextCaptureFileName() { return {}; }
	void Flush() {}
	GSVector2i GetSize() { return GSVector2i(0, 0); }
}

namespace GSDumpReplayer
{
	bool IsReplayingDump() { return false; }
	bool IsRunner() { return false; }
	void RenderUI() {}
	void UpdateGSStats() {}
}

void GSDumpBase::ReadFIFO(u32) {}
void GSDumpBase::Transfer(int, const u8*, size_t) {}
bool GSDumpBase::VSync(int, bool, const GSPrivRegSet*) { return true; }
std::unique_ptr<GSDumpBase> GSDumpBase::CreateUncompressedDump(const std::string&, const std::string&, u32, u32, u32,
	const u32*, const freezeData&, const GSPrivRegSet*)
{
	return {};
}
std::unique_ptr<GSDumpBase> GSDumpBase::CreateXzDump(const std::string&, const std::string&, u32, u32, u32,
	const u32*, const freezeData&, const GSPrivRegSet*)
{
	return {};
}
std::unique_ptr<GSDumpBase> GSDumpBase::CreateZstDump(const std::string&, const std::string&, u32, u32, u32,
	const u32*, const freezeData&, const GSPrivRegSet*)
{
	return {};
}

namespace GSPng
{
	bool Save(GSPng::Format, const std::string&, const u8*, int, int, int, int, bool) { return false; }
}

RGBA8Image::RGBA8Image() = default;
RGBA8Image::RGBA8Image(RGBA8Image&& move) = default;
bool RGBA8Image::SaveToFile(const char*, u8) const { return false; }

namespace GSTextureReplacements
{
	void Initialize() {}
	void GameChanged() {}
	void ReloadReplacementMap() {}
	void UpdateConfig(Pcsx2Config::GSOptions&) {}
	void Shutdown() {}
	bool HasAnyReplacementTextures() { return false; }
	bool HasReplacementTextureWithOtherPalette(const GSTextureCache::HashCacheKey&) { return false; }
	GSTexture* LookupReplacementTexture(const GSTextureCache::HashCacheKey&, bool, bool* pending, std::pair<u8, u8>*)
	{
		if (pending)
			*pending = false;
		return nullptr;
	}
	void ProcessAsyncLoadedTextures() {}
	void DumpTexture(const GSTextureCache::HashCacheKey&, const GIFRegTEX0&, const GIFRegTEXA&,
		GSTextureCache::SourceRegion, GSLocalMemory&, u32)
	{
	}
	void ClearDumpedTextureList() {}
}

// ---- settings code in Pcsx2Config.cpp refers to these ------------------------------
uint FileMcd_GetMtapPort(uint slot) { return slot; }
uint FileMcd_GetMtapSlot(uint) { return 0; }
bool FileMcd_IsMultitapSlot(uint) { return false; }
std::string FileMcd_GetDefaultName(uint slot) { return "Mcd00" + std::to_string(slot + 1) + ".ps2"; }

namespace Pad
{
	Pad::ControllerType GetDefaultPadType(u32) { return Pad::ControllerType::DualShock2; }
	const ControllerInfo* GetControllerInfo(Pad::ControllerType) { return nullptr; }
	const ControllerInfo* GetControllerInfoByName(const std::string_view) { return nullptr; }
	std::string GetConfigSection(u32 pad_index) { return "Pad" + std::to_string(pad_index + 1); }
}

namespace USB
{
	s32 DeviceTypeNameToIndex(const std::string_view) { return 0; }
	const char* DeviceTypeIndexToName(s32) { return "None"; }
	std::string GetConfigSection(int port) { return "USB" + std::to_string(port + 1); }
}

std::optional<AudioBackend> AudioStream::ParseBackendName(const char*) { return std::nullopt; }
const char* AudioStream::GetBackendName(AudioBackend) { return "Null"; }
void AudioStreamParameters::LoadSave(SettingsWrapper&, const char*) {}
