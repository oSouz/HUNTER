#include <FFGLSDK.h>

#include <SlicePlugin.h>

using namespace ffglqs;

static const char _fragmentShaderCode[] = R"(
uniform vec2 maxUV;
uniform sampler2D sliceIdTex;
uniform sampler2D sliceMaskTex;
uniform sampler2D sliceGeomTex;
uniform sampler2D sliceOpacityTex;
uniform float uHasData;

vec4 sampleAt( vec2 uv )
{
	return texture( inputTexture, clamp( uv, 0.0, 1.0 ) * maxUV );
}

void main()
{
	vec4 src = texture( inputTexture, i_uv );
	if( uHasData < 0.5 )
	{
		fragColor = src;
		return;
	}

	vec2 uv    = clamp( i_uv / maxUV, 0.0, 1.0 );
	vec2 mapUV = vec2( uv.x, 1.0 - uv.y );

	float idf  = texture( sliceIdTex, mapUV ).r;
	float mask = texture( sliceMaskTex, mapUV ).r;
	int id     = int( floor( idf + 0.5 ) );

	if( id <= 0 || mask <= 0.001 )
	{
		fragColor = View > 0.5 ? src : vec4( 0.0 );
		return;
	}

	vec4 geom = texelFetch( sliceGeomTex, ivec2( id - 1, 0 ), 0 );
	float op  = texelFetch( sliceOpacityTex, ivec2( id - 1, 0 ), 0 ).r;
	if( op <= 0.001 )
	{
		fragColor = View > 0.5 ? src : vec4( 0.0 );
		return;
	}

	vec2 center = geom.xy + geom.zw * 0.5;
	vec2 centerUV = vec2( center.x, 1.0 - center.y );

	vec4 color;
	if( Sample_Mode < 0.5 )
	{
		color = sampleAt( centerUV );
	}
	else if( Sample_Mode < 1.5 )
	{
		vec2 stepUV = vec2( geom.z, geom.w ) * 0.25;
		color  = sampleAt( centerUV );
		color += sampleAt( centerUV + vec2( stepUV.x, 0.0 ) );
		color += sampleAt( centerUV - vec2( stepUV.x, 0.0 ) );
		color += sampleAt( centerUV + vec2( 0.0, stepUV.y ) );
		color += sampleAt( centerUV - vec2( 0.0, stepUV.y ) );
		color /= 5.0;
	}
	else
	{
		color = mix( sampleAt( centerUV ), sampleAt( uv ), 0.5 );
	}

	if( Color_Mode > 0.5 )
	{
		float luma = dot( color.rgb, vec3( 0.299, 0.587, 0.114 ) );
		color = vec4( vec3( luma ) * color.a, color.a );
	}

	fragColor = color * mask * op;
}
)";

class Sampler : public chaser::SliceEffect
{
public:
	Sampler()
	{
		Configure( _fragmentShaderCode );

		AddParam( ParamOption::Create( "View", { { "Slices", 0.0f }, { "Stage", 1.0f } }, 0 ) );
		AddParam( ParamOption::Create(
			"Sample Mode",
			{ { "Center", 0.0f }, { "Average", 1.0f }, { "Blend", 2.0f } },
			1 ) );
		AddParam( ParamOption::Create(
			"Color Mode",
			{ { "Color", 0.0f }, { "Luminance", 1.0f } },
			0 ) );

		FFGLLog::LogToHost( "Created Slice Sampler effect" );
	}
};

static CFFGLPluginInfo PluginInfo(
	PluginFactory< Sampler >,
	"SMP1",
	"Slice Sampler",
	2,
	1,
	1,
	0,
	FF_EFFECT,
	"Per-slice color and luminance sampler",
	"Projeto Padrao" );
