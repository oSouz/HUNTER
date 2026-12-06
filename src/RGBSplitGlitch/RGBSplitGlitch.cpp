#include "RGBSplitGlitch.h"

using namespace ffglqs;

static CFFGLPluginInfo PluginInfo(
	PluginFactory< RGBSplitGlitch >,          // Create method
	"GLT1",                                   // Plugin unique ID (max 4 chars)
	"RGB Split Glitch",                       // Plugin name
	2,                                        // API major version
	1,                                        // API minor version
	1,                                        // Plugin major version
	0,                                        // Plugin minor version
	FF_EFFECT,                                // Plugin type
	"Chromatic RGB split with block glitch, scanlines and grain",
	"Projeto Padrao"                          // About
);

/*
 * The quickstart Effect base already declares:
 *   #version 410 core
 *   out vec4 fragColor;
 *   uniform vec2 resolution;
 *   uniform float time;
 *   uniform float deltaTime;
 *   uniform int frame;
 *   uniform float bpm;
 *   uniform float phase;
 *   in vec2 i_uv;
 *   uniform sampler2D inputTexture;
 *
 * Every parameter added in the constructor becomes a uniform with the same
 * name, so the names below must match the AddParam() calls exactly.
 *
 * i_uv is already multiplied by maxUV (the content area of the input
 * texture). We normalise it back to 0..1, do the effect there and multiply
 * by maxUV again before sampling.
 */
static const char _fragmentShaderCode[] = R"(
// The quickstart base already declares one float uniform per parameter
// (SplitAmount, Angle, Mode, CenterX, CenterY, Glitch, Blocks, Scanlines,
// Noise, Speed, Mix), so they must not be redeclared here.
uniform vec2 maxUV;

float hash21( vec2 p )
{
	vec3 p3 = fract( vec3( p.xyx ) * 0.1031 );
	p3 += dot( p3, p3.yzx + 33.33 );
	return fract( ( p3.x + p3.y ) * p3.z );
}

// Input textures are premultiplied, work on straight colour.
vec3 straight( vec4 c )
{
	return c.a > 0.0 ? c.rgb / c.a : vec3( 0.0 );
}

void main()
{
	// Content space 0..1 (removes the maxUV scaling done by the vertex shader).
	vec2 uv = clamp( i_uv / maxUV, 0.0, 1.0 );

	// ---- Block glitch: displace whole rows, changing over time -------------
	float rows  = max( 1.0, floor( Blocks + 0.5 ) );
	float row   = floor( uv.y * rows );
	float tick  = floor( time * max( Speed, 0.0 ) * 8.0 );
	float rnd   = hash21( vec2( row, tick ) );
	float gate  = step( 1.0 - clamp( Glitch, 0.0, 1.0 ), rnd );
	float shift = ( hash21( vec2( row + 17.0, tick + 5.0 ) ) - 0.5 ) * 2.0 * Glitch * 0.25 * gate;
	uv.x        = clamp( uv.x + shift, 0.0, 1.0 );

	// ---- Split direction ---------------------------------------------------
	vec2 dir;
	if( Mode > 0.5 )
	{
		// Radial: push away from the centre.
		vec2 d   = uv - vec2( CenterX, CenterY );
		float len = length( d );
		dir       = len > 0.0001 ? d / len : vec2( 1.0, 0.0 );
	}
	else
	{
		float a = radians( Angle );
		dir     = vec2( cos( a ), sin( a ) );
	}

	vec2 off = dir * ( SplitAmount / resolution );

	// ---- Chromatic split ---------------------------------------------------
	vec4 sR = texture( inputTexture, clamp( uv + off, 0.0, 1.0 ) * maxUV );
	vec4 sG = texture( inputTexture, uv * maxUV );
	vec4 sB = texture( inputTexture, clamp( uv - off, 0.0, 1.0 ) * maxUV );

	vec3 split    = vec3( straight( sR ).r, straight( sG ).g, straight( sB ).b );
	vec3 original = straight( sG );
	vec3 rgb      = mix( original, split, clamp( Mix, 0.0, 1.0 ) );

	// ---- Scanlines (period ~4 output pixels) -------------------------------
	float scan = 1.0 - clamp( Scanlines, 0.0, 1.0 ) * 0.6 * ( 0.5 + 0.5 * sin( uv.y * resolution.y * 1.5707963 ) );
	rgb *= scan;

	// ---- Grain -------------------------------------------------------------
	float grain = hash21( uv * resolution + vec2( float( frame ) * 37.0, float( frame ) * 17.0 ) ) - 0.5;
	rgb += grain * clamp( Noise, 0.0, 1.0 ) * 0.25;

	// ---- Premultiplied output, clamped to the LDR range --------------------
	float alpha = sG.a;
	rgb         = clamp( rgb, 0.0, 1.0 ) * alpha;
	fragColor   = vec4( rgb, alpha );
}
)";

RGBSplitGlitch::RGBSplitGlitch()
{
	SetFragmentShader( _fragmentShaderCode );

	AddParam( ParamRange::CreateInteger( "SplitAmount", 8, { 0.0f, 100.0f } ) );
	AddParam( ParamRange::Create( "Angle", 0.0f, { 0.0f, 360.0f } ) );
	AddParam( ParamOption::Create(
		"Mode",
		{
			{ "Uniform", 0.0f },
			{ "Radial",  1.0f }
		},
		1 ) );
	AddParam( ParamRange::Create( "CenterX", 0.5f, { 0.0f, 1.0f } ) );
	AddParam( ParamRange::Create( "CenterY", 0.5f, { 0.0f, 1.0f } ) );
	AddParam( ParamRange::Create( "Glitch", 0.15f, { 0.0f, 1.0f } ) );
	AddParam( ParamRange::CreateInteger( "Blocks", 16, { 1.0f, 64.0f } ) );
	AddParam( ParamRange::Create( "Scanlines", 0.2f, { 0.0f, 1.0f } ) );
	AddParam( ParamRange::Create( "Noise", 0.05f, { 0.0f, 1.0f } ) );
	AddParam( ParamRange::Create( "Speed", 1.0f, { 0.0f, 10.0f } ) );
	AddParam( ParamRange::Create( "Mix", 1.0f, { 0.0f, 1.0f } ) );

	FFGLLog::LogToHost( "Created RGBSplitGlitch effect" );
}

RGBSplitGlitch::~RGBSplitGlitch()
{
}
