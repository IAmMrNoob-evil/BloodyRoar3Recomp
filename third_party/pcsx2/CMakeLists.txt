# Local addition (not part of upstream PCSX2). Builds recomp_gs.dll: PCSX2's graphics part (Vulkan, Direct3D 11 and 12 and
# software) for a recompiled game. Only the files this needs are here, from https://github.com/PCSX2/pcsx2,
# commit a860926. What they expect from the rest of PCSX2 is replaced in recomp-gs/Stubs.cpp. Our own changes in its files are
# marked with LOCAL: they add SMAA (3rdparty/smaa, recomp-gs/Smaa.cpp). The list of sources follows
# the one of the Bloody Roar 4 port.
cmake_minimum_required(VERSION 3.21)
project(recomp_gs CXX C)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Release)
endif()
if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
	message(FATAL_ERROR "This needs 64-bit Windows.")
endif()

set(PCSX2_SRC "${CMAKE_CURRENT_LIST_DIR}" CACHE PATH "PCSX2's source: this folder, or a complete copy of the same version")
set(SHADERC_DIR "${CMAKE_CURRENT_LIST_DIR}/../shaderc" CACHE PATH "Folder with shaderc's include and bin")
set(P ${PCSX2_SRC}/pcsx2)
set(C ${PCSX2_SRC}/common)
set(T ${PCSX2_SRC}/3rdparty)
set(R ${P}/GS/Renderers)

set(COMMON_SOURCES
	${C}/AlignedMalloc.cpp ${C}/Assertions.cpp ${C}/Console.cpp ${C}/DynamicLibrary.cpp ${C}/Error.cpp ${C}/FastJmp.cpp
	${C}/FileSystem.cpp ${C}/HostSys.cpp ${C}/MemorySettingsInterface.cpp ${C}/MD5Digest.cpp ${C}/Perf.cpp
	${C}/ProgressCallback.cpp ${C}/ReadbackSpinManager.cpp ${C}/Semaphore.cpp ${C}/SettingsWrapper.cpp ${C}/SmallString.cpp
	${C}/StringUtil.cpp ${C}/TextureDecompress.cpp ${C}/Timer.cpp ${C}/WindowInfo.cpp
	${C}/Windows/WinHostSys.cpp ${C}/Windows/WinMisc.cpp ${C}/Windows/WinThreads.cpp
	${C}/emitter/bmi.cpp ${C}/emitter/fpu.cpp ${C}/emitter/groups.cpp ${C}/emitter/jmp.cpp ${C}/emitter/legacy.cpp
	${C}/emitter/legacy_sse.cpp ${C}/emitter/movs.cpp ${C}/emitter/simd.cpp ${C}/emitter/x86emitter.cpp)

set(GS_SOURCES
	${P}/Pcsx2Config.cpp ${P}/SourceLog.cpp ${P}/GS/GS.cpp ${P}/GS/GSBlock.cpp ${P}/GS/GSClut.cpp ${P}/GS/GSDrawingContext.cpp
	${P}/GS/GSDrawingEnvironment.cpp ${P}/GS/GSLocalMemory.cpp ${P}/GS/GSLocalMemoryMultiISA.cpp ${P}/GS/GSPerfMon.cpp
	${P}/GS/GSRingHeap.cpp ${P}/GS/GSState.cpp ${P}/GS/GSTables.cpp ${P}/GS/GSUtil.cpp ${P}/GS/GSVector.cpp ${P}/GS/GSXXH.cpp
	${P}/GS/MultiISA.cpp
	${R}/Common/GSDevice.cpp ${R}/Common/GSDirtyRect.cpp ${R}/Common/GSFunctionMap.cpp ${R}/Common/GSRenderer.cpp
	${R}/Common/GSTexture.cpp ${R}/Common/GSVertexTrace.cpp ${R}/Common/GSVertexTraceFMM.cpp ${R}/Null/GSRendererNull.cpp
	${R}/HW/GSHwHack.cpp ${R}/HW/GSRendererHW.cpp ${R}/HW/GSRendererHWMultiISA.cpp ${R}/HW/GSTextureCache.cpp
	${R}/SW/GSDrawScanline.cpp ${R}/SW/GSDrawScanlineCodeGenerator.all.cpp ${R}/SW/GSRasterizer.cpp ${R}/SW/GSRendererSW.cpp
	${R}/SW/GSSetupPrimCodeGenerator.all.cpp ${R}/SW/GSTextureCacheSW.cpp
	${R}/Vulkan/GSDeviceVK.cpp ${R}/Vulkan/GSTextureVK.cpp ${R}/Vulkan/vk_mem_alloc.cpp ${R}/Vulkan/VKBuilders.cpp
	${R}/Vulkan/VKLoader.cpp ${R}/Vulkan/VKShaderCache.cpp ${R}/Vulkan/VKStreamBuffer.cpp ${R}/Vulkan/VKSwapChain.cpp
	${R}/DX11/D3D.cpp ${R}/DX11/D3D11ShaderCache.cpp ${R}/DX11/GSDevice11.cpp ${R}/DX11/GSTexture11.cpp
	${R}/DX12/D3D12Builders.cpp ${R}/DX12/D3D12DescriptorHeapManager.cpp ${R}/DX12/D3D12ShaderCache.cpp
	${R}/DX12/D3D12StreamBuffer.cpp ${R}/DX12/GSDevice12.cpp ${R}/DX12/GSTexture12.cpp)

set(OTHER_SOURCES
	${T}/d3d12memalloc/src/D3D12MemAlloc.cpp ${T}/fmt/src/format.cc ${T}/fmt/src/os.cc
	${T}/imgui/src/imgui.cpp ${T}/imgui/src/imgui_draw.cpp ${T}/imgui/src/imgui_tables.cpp ${T}/imgui/src/imgui_widgets.cpp)

set(CPUINFO_LIBRARY_TYPE static CACHE STRING "" FORCE)
set(CPUINFO_RUNTIME_TYPE shared CACHE STRING "" FORCE)
set(CPUINFO_LOG_TO_STDIO ON CACHE BOOL "" FORCE)
foreach(part TOOLS UNIT_TESTS MOCK_TESTS BENCHMARKS PKG_CONFIG)
	set(CPUINFO_BUILD_${part} OFF CACHE BOOL "" FORCE)
endforeach()
add_subdirectory(${T}/cpuinfo ${CMAKE_CURRENT_BINARY_DIR}/cpuinfo EXCLUDE_FROM_ALL)

# The same speed options as PCSX2's own release build: no exceptions, no buffer checks.
string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
set(L ${CMAKE_CURRENT_LIST_DIR}/recomp-gs)
add_library(recomp_gs SHARED ${L}/Main.cpp ${L}/Stubs.cpp ${L}/Smaa.cpp ${COMMON_SOURCES} ${GS_SOURCES} ${OTHER_SOURCES})
# The shim folder comes first: it stands in for two headers of downloads that PCSX2 uses.
target_include_directories(recomp_gs PRIVATE ${L}/shim ${L} ${P} ${PCSX2_SRC}
	${T}/include ${T}/fast_float/include ${T}/fmt/include ${T}/xbyak ${T}/vulkan/include ${T}/imgui/include
	${T}/winwil/include ${T}/d3d12memalloc/include ${SHADERC_DIR}/include)
# Do not define PCSX2_DEVBUILD, not even as 0: PCSX2 only looks whether it exists, and then turns its developer checks on.
target_compile_definitions(recomp_gs PRIVATE RECOMP_GS_BUILD IMGUI_ENABLE_STB_TRUETYPE
	_M_X86=1 __SSE4_1__=1 PCSX2_CORE ENABLE_VULKAN VK_NO_PROTOTYPES ST_NO_EXCEPTION_HANDLING XBYAK_NO_EXCEPTION FMT_UNICODE=0
	_HAS_EXCEPTIONS=0 WIL_SUPPRESS_EXCEPTIONS FMT_USE_EXCEPTIONS=0 FMT_USE_RTTI=0
	WINVER=0x0A00 _WIN32_WINNT=0x0A00 WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)
target_compile_options(recomp_gs PRIVATE /fp:contract /GS- /Zc:externConstexpr /Zc:__cplusplus /Zc:preprocessor /permissive- /utf-8 /W0 /MP /bigobj)
target_link_libraries(recomp_gs PRIVATE cpuinfo OneCore.lib pathcch.lib winmm.lib ole32.lib dwmapi.lib
	d3d11.lib d3d12.lib dxgi.lib dxguid.lib d3dcompiler.lib dxcompiler.lib delayimp.lib)
# Direct3D 12's shader compiler is only loaded when Direct3D 12 is used.
target_link_options(recomp_gs PRIVATE /DELAYLOAD:dxcompiler.dll /OPT:REF /OPT:ICF)
set_target_properties(recomp_gs PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/recomp-gs-bin"
	RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/recomp-gs-bin")

add_custom_command(TARGET recomp_gs POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E copy_if_different "${SHADERC_DIR}/bin/shaderc_shared.dll" $<TARGET_FILE_DIR:recomp_gs>)
# Direct3D 12's shader compiler and signer come with the Windows SDK, which the compiler needs anyway.
file(GLOB DXC_DIRS "C:/Program Files (x86)/Windows Kits/10/bin/10.*/x64")
list(SORT DXC_DIRS COMPARE NATURAL ORDER DESCENDING)
foreach(dir ${DXC_DIRS})
	if(EXISTS "${dir}/dxcompiler.dll" AND EXISTS "${dir}/dxil.dll")
		add_custom_command(TARGET recomp_gs POST_BUILD
			COMMAND ${CMAKE_COMMAND} -E copy_if_different "${dir}/dxcompiler.dll" "${dir}/dxil.dll" $<TARGET_FILE_DIR:recomp_gs>)
		break()
	endif()
endforeach()
