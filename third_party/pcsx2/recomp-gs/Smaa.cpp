// SPDX-License-Identifier: GPL-3.0+
// Local addition (not part of upstream PCSX2): SMAA, the parts that all renderers share. See 3rdparty/smaa and shaders/common/smaa.fx.
#include "GS/Renderers/Common/GSDevice.h"
#include "common/Console.h"

#include "../3rdparty/smaa/AreaTex.h"
#include "../3rdparty/smaa/SearchTex.h"

#include <vector>

bool GSDevice::s_smaa = false;

std::string GSDevice::GetSMAAShaderSource(int pass, bool vulkan)
{
	std::optional<std::string> source = ReadShaderSource("shaders/common/smaa.fx");
	const std::optional<std::string> library = ReadShaderSource("shaders/common/SMAA.hlsl");
	if (!source || !library)
		return {};
	// The shader compilers have no includes. Everything before the first preset is only comments.
	static constexpr std::string_view include = "#include \"SMAA.hlsl\"";
	const size_t place = source->find(include), begin = library->find("#if defined(SMAA_PRESET_LOW)");
	if (place == std::string::npos || begin == std::string::npos)
		return {};
	source->replace(place, include.size(), *library, begin);
	return "#define SMAA_PASS " + std::to_string(pass) + "\n" + (vulkan ? "#define SMAA_VULKAN 1\n" : "") + *source;
}

// The tables have one or two bytes per point, and every renderer here has a format with four.
static GSTexture* MakeTable(GSTexture* texture, const unsigned char* bytes, int width, int height, int channels)
{
	if (!texture)
		return nullptr;
	std::vector<u32> pixels(static_cast<size_t>(width) * height);
	for (size_t i = 0; i < pixels.size(); i++)
		pixels[i] = channels == 2 ? (bytes[i * 2] | (bytes[i * 2 + 1] << 8)) : bytes[i];
	texture->Update(GSVector4i(0, 0, width, height), pixels.data(), width * 4);
	return texture;
}

void GSDevice::SMAA()
{
	if (m_smaa_failed)
		return;
	const int width = m_current->GetWidth(), height = m_current->GetHeight();
	if (!m_smaa_area)
		m_smaa_area = MakeTable(CreateSurface(GSTexture::Texture, AREATEX_WIDTH, AREATEX_HEIGHT, 1, GSTexture::Format::Color),
			areaTexBytes, AREATEX_WIDTH, AREATEX_HEIGHT, 2);
	if (!m_smaa_search)
		m_smaa_search = MakeTable(CreateSurface(GSTexture::Texture, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, 1, GSTexture::Format::Color),
			searchTexBytes, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, 1);

	GSTexture*& result = (m_current == m_target_tmp) ? m_merge : m_target_tmp;
	if (!m_smaa_area || !m_smaa_search || !ResizeRenderTarget(&m_smaa_edges, width, height, false, false) ||
		!ResizeRenderTarget(&m_smaa_weights, width, height, false, false) || !ResizeRenderTarget(&result, width, height, false, false))
		return;
	if (!DoSMAA(0, m_current, nullptr, nullptr, m_smaa_edges) || !DoSMAA(1, m_smaa_edges, m_smaa_area, m_smaa_search, m_smaa_weights) ||
		!DoSMAA(2, m_current, m_smaa_weights, nullptr, result))
	{
		Console.Error("SMAA could not start, so it stays off.");
		m_smaa_failed = true;
		return;
	}
	m_current = result;
}
