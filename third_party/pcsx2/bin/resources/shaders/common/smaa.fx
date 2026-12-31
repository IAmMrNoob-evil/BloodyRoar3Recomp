// Local addition (not part of upstream PCSX2): SMAA 1x for Vulkan, Direct3D 11 and 12. SMAA.hlsl is the unchanged original.
// SMAA_PASS: 0 finds the edges, 1 works out how much to blend, 2 blends. SMAA_VULKAN is set for GLSL.

#define SMAA_PRESET_HIGH
#define SMAA_RT_METRICS smaa_metrics
#define SMAA_CUSTOM_SL

#ifdef SMAA_VULKAN
	layout(location = 0) in vec2 v_tex;
	layout(location = 0) out vec4 o_col0;
	layout(set = 0, binding = 0) uniform sampler2D tex0;
	#if SMAA_PASS > 0
		layout(set = 0, binding = 1) uniform sampler2D tex1;
		layout(set = 0, binding = 2) uniform sampler2D tex2;
	#endif
	vec4 smaa_metrics;

	// Not SMAA_GLSL_4: its reads without a fixed detail level leave dots along edges, because the coordinates jump there.
	#define SMAATexture2D(tex) sampler2D tex
	#define SMAATexturePass2D(tex) tex
	#define SMAASampleLevelZero(tex, coord) textureLod(tex, coord, 0.0)
	#define SMAASampleLevelZeroPoint(tex, coord) textureLod(tex, coord, 0.0)
	#define SMAASampleLevelZeroOffset(tex, coord, offset) textureLodOffset(tex, coord, 0.0, offset)
	#define SMAASample(tex, coord) textureLod(tex, coord, 0.0)
	#define SMAASamplePoint(tex, coord) textureLod(tex, coord, 0.0)
	#define SMAASampleOffset(tex, coord, offset) textureLodOffset(tex, coord, 0.0, offset)
	#define SMAA_FLATTEN
	#define SMAA_BRANCH
	#define lerp(a, b, t) mix(a, b, t)
	#define saturate(a) clamp(a, 0.0, 1.0)
	#define mad(a, b, c) fma(a, b, c)
	#define float2 vec2
	#define float3 vec3
	#define float4 vec4
	#define int2 ivec2
	#define bool2 bvec2
	#define bool4 bvec4
#else
	Texture2D tex0 : register(t0);
	Texture2D tex1 : register(t1);
	Texture2D tex2 : register(t2);
	SamplerState smaa_sampler : register(s0);
	static float4 smaa_metrics;

	#define SMAATexture2D(tex) Texture2D tex
	#define SMAATexturePass2D(tex) tex
	#define SMAASampleLevelZero(tex, coord) tex.SampleLevel(smaa_sampler, coord, 0)
	#define SMAASampleLevelZeroPoint(tex, coord) tex.SampleLevel(smaa_sampler, coord, 0)
	#define SMAASampleLevelZeroOffset(tex, coord, offset) tex.SampleLevel(smaa_sampler, coord, 0, offset)
	#define SMAASample(tex, coord) tex.SampleLevel(smaa_sampler, coord, 0)
	#define SMAASamplePoint(tex, coord) tex.SampleLevel(smaa_sampler, coord, 0)
	#define SMAASampleOffset(tex, coord, offset) tex.SampleLevel(smaa_sampler, coord, 0, offset)
	#define SMAA_FLATTEN [flatten]
	#define SMAA_BRANCH [branch]
#endif

// Pixels without an edge are written as "none", so that the picture before does not have to be cleared.
#define discard return float2(0.0, 0.0)

#include "SMAA.hlsl"

#undef discard

float4 smaa_pass(float2 t)
{
#if SMAA_PASS == 0
	float4 offset[3];
	SMAAEdgeDetectionVS(t, offset);
	return float4(SMAAColorEdgeDetectionPS(t, offset, tex0), 0.0, 1.0);
#elif SMAA_PASS == 1
	float2 pixel;
	float4 offset[3];
	SMAABlendingWeightCalculationVS(t, pixel, offset);
	return SMAABlendingWeightCalculationPS(t, pixel, offset, tex0, tex1, tex2, float4(0.0, 0.0, 0.0, 0.0));
#else
	float4 offset;
	SMAANeighborhoodBlendingVS(t, offset);
	return float4(SMAANeighborhoodBlendingPS(t, offset, tex0, tex1).rgb, 1.0);
#endif
}

#ifdef SMAA_VULKAN
void main()
{
	vec2 size = vec2(textureSize(tex0, 0));
	smaa_metrics = vec4(1.0 / size, size);
	o_col0 = smaa_pass(v_tex);
}
#else
float4 main(float4 p : SV_Position, float2 t : TEXCOORD0) : SV_Target0
{
	float2 size;
	tex0.GetDimensions(size.x, size.y);
	smaa_metrics = float4(1.0 / size, size);
	return smaa_pass(t);
}
#endif
