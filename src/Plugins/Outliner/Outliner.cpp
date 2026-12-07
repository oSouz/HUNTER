#include <FFGLSDK.h>

#include <SlicePlugin.h>

using namespace ffglqs;

static const char _fragmentShaderCode[] = R"(
uniform sampler2D sliceIdTex;
uniform sampler2D sliceMaskTex;
uniform sampler2D sliceGeomTex;
uniform sampler2D sliceOpacityTex;
uniform float uHasData;

float idAt( vec2 uv )
{
	return texture( sliceIdTex, clamp( uv, 0.0, 1.0 ) ).r;
}

float edgeAt( vec2 mapUV, float idf, float distance )
{
	float edge = 0.0;
	edge = max( edge, step( 0.5, abs( idf - idAt( mapUV + vec2( distance, 0.0 ) ) ) ) );
	edge = max( edge, step( 0.5, abs( idf - idAt( mapUV - vec2( distance, 0.0 ) ) ) ) );
	edge = max( edge, step( 0.5, abs( idf - idAt( mapUV + vec2( 0.0, distance ) ) ) ) );
	edge = max( edge, step( 0.5, abs( idf - idAt( mapUV - vec2( 0.0, distance ) ) ) ) );
	return edge;
}

float envelope( float x )
{
	x = clamp( x, 0.0, 1.0 );
	if( Envelope < 0.5 )
		return x;
	if( Envelope < 1.5 )
		return sin( x * 1.57079632679 );
	if( Envelope < 2.5 )
		return x * x;
	if( Envelope < 3.5 )
		return x * x * ( 3.0 - 2.0 * x );
	return 1.0 - abs( 2.0 * x - 1.0 );
}

void main()
{
	vec2 mapUV = vec2( i_uv.x, 1.0 - i_uv.y );

	if( uHasData < 0.5 )
	{
		fragColor = Background;
		return;
	}

	float idf = idAt( mapUV );
	if( idf < 0.5 )
	{
		fragColor = Background;
		return;
	}

	int id = int( floor( idf + 0.5 ) );
	float op = texelFetch( sliceOpacityTex, ivec2( id - 1, 0 ), 0 ).r;
	if( op <= 0.001 )
	{
		fragColor = Background;
		return;
	}

	float parity = mod( float( id ), 2.0 );
	if( Odd_Even > 0.5 && Odd_Even < 1.5 && parity < 0.5 )
	{
		fragColor = Background;
		return;
	}
	if( Odd_Even > 1.5 && parity > 0.5 )
	{
		fragColor = Background;
		return;
	}

	float width = mix( 0.001, 0.025, Width );
	float edge = 0.0;
	for( int i = 1; i <= 4; ++i )
	{
		float d = width * float( i ) * 0.25;
		float falloff = 1.0 - ( float( i - 1 ) / 4.0 ) * Feather;
		edge = max( edge, edgeAt( mapUV, idf, d ) * falloff );
	}

	if( Mode > 0.5 )
		edge = 1.0;
	edge = mix( edge, 1.0, Fill );

	float seed = fract( sin( float( id ) * 12.9898 ) * 43758.5453 );
	float direction = Flip_Direction > 0.5 ? mapUV.y : mapUV.x;
	float phase = fract( Phase + time * Animate + seed * Randomise + float( id ) * Fan + direction * 0.25 );
	float activity = smoothstep( 0.0, max( Length, 0.001 ), phase );
	activity = envelope( activity );
	activity *= step( float( id ), max( Count, 1.0 ) );

	fragColor = mix( Background, Color, edge * activity * op );
}
)";

class Outliner : public chaser::SliceSource
{
public:
	Outliner()
	{
		Configure( _fragmentShaderCode );

		AddParam( ParamOption::Create( "View", { { "Slices", 0.0f }, { "Stage", 1.0f } }, 0 ) );
		AddParam( ParamOption::Create( "Mode", { { "Pixel", 0.0f }, { "Filled", 1.0f } }, 0 ) );
		AddParam( ParamRange::Create( "Width", 0.15f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Fill", 0.0f, { 0.0f, 1.0f } ) );
		AddParam( Param::Create( "Color", FF_TYPE_HUE, 0.0f ) );
		AddParam( Param::Create( "Color_sat", FF_TYPE_SATURATION, 0.0f ) );
		AddParam( Param::Create( "Color_brt", FF_TYPE_BRIGHTNESS, 1.0f ) );
		AddParam( Param::Create( "Color_alpha", FF_TYPE_ALPHA, 1.0f ) );
		AddParam( ParamRange::Create( "Feather", 0.25f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Animate", 0.35f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Phase", 0.0f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Fan", 0.08f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Randomise", 0.25f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Length", 0.6f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::CreateInteger( "Count", 64, { 1.0f, 64.0f } ) );
		AddParam( ParamOption::Create(
			"Odd/Even",
			{ { "All", 0.0f }, { "Odd", 1.0f }, { "Even", 2.0f } },
			0 ) );
		AddParam( ParamOption::Create(
			"Flip Direction",
			{ { "Horizontal", 0.0f }, { "Vertical", 1.0f } },
			0 ) );
		AddParam( ParamOption::Create(
			"Envelope",
			{ { "Linear", 0.0f }, { "Sine", 1.0f }, { "Exponential", 2.0f }, { "Smooth", 3.0f }, { "Triangle", 4.0f } },
			3 ) );
		AddParam( Param::Create( "Background", FF_TYPE_HUE, 0.0f ) );
		AddParam( Param::Create( "Background_sat", FF_TYPE_SATURATION, 0.0f ) );
		AddParam( Param::Create( "Background_brt", FF_TYPE_BRIGHTNESS, 0.0f ) );
		AddParam( Param::Create( "Background_a", FF_TYPE_ALPHA, 1.0f ) );

		FFGLLog::LogToHost( "Created Slice Outliner source" );
	}
};

static CFFGLPluginInfo PluginInfo(
	PluginFactory< Outliner >,
	"OUT1",
	"Slice Outliner",
	2,
	1,
	1,
	0,
	FF_SOURCE,
	"Draws outlines and fills for the Advanced Output slices",
	"Projeto Padrao" );
