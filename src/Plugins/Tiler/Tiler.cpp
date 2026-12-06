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

float hash21( vec2 p )
{
	return fract( sin( dot( p, vec2( 127.1, 311.7 ) ) ) * 43758.5453 );
}

vec3 hsv2rgb( vec3 c )
{
	vec3 rgb = clamp( abs( mod( c.x * 6.0 + vec3( 0.0, 4.0, 2.0 ), 6.0 ) - 3.0 ) - 1.0, 0.0, 1.0 );
	return c.z * mix( vec3( 1.0 ), rgb, c.y );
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

	float tile = max( TileSize, 0.01 );
	vec2 grid  = mapUV / tile;
	vec2 cell  = floor( grid );
	vec2 cellUV = fract( grid );

	vec2 cellCenter = ( cell + 0.5 ) * tile;
	if( Randomise > 0.001 )
	{
		vec2 rnd = vec2(
			hash21( cell + Seed * 17.0 ),
			hash21( cell + 31.7 + Seed * 17.0 ) ) - 0.5;
		cellCenter += rnd * tile * Randomise * 0.5;
	}

	float centerId = texture( sliceIdTex, clamp( cellCenter, 0.0, 1.0 ) ).r;
	if( centerId < 0.5 )
	{
		fragColor = View > 0.5 ? src : vec4( 0.0 );
		return;
	}

	vec2 local = cellUV;
	if( Mirror_Slice_X > 0.5 )
		local.x = 1.0 - local.x;
	if( Mirror_Slice_Y > 0.5 )
		local.y = 1.0 - local.y;

	vec2 sampleUV = ( cell + local ) * tile;
	if( Mirror_Comp > 0.5 )
		sampleUV.x = 1.0 - sampleUV.x;

	vec2 p = cellUV * 2.0 - 1.0;
	float dist = Shape < 0.5 ? max( abs( p.x ), abs( p.y ) ) : length( p );
	float radius = mix( 0.2, 1.0, Radius );
	float soft = max( Softness, 0.001 );
	float shapeMask = 1.0 - smoothstep( radius - soft, radius + soft, dist );
	if( Edge_Only > 0.5 )
		shapeMask = smoothstep( radius - soft, radius, dist ) * ( 1.0 - smoothstep( radius, radius + soft, dist ) );

	vec4 color;
	if( Color < 0.5 )
	{
		float hue = fract( Hue + ( cell.x + cell.y ) * 0.08 + Phase );
		color = vec4( hsv2rgb( vec3( hue, 0.75, 1.0 ) ), 1.0 );
	}
	else
	{
		color = texture( inputTexture, clamp( sampleUV, 0.0, 1.0 ) * maxUV );
	}

	if( Mode < 0.5 )
	{
		float hue = fract( Hue + ( cell.x + cell.y ) * 0.08 + Phase );
		color.rgb = hsv2rgb( vec3( hue, 0.75, 1.0 ) );
	}
	else if( Mode < 1.5 )
	{
		float luma = dot( color.rgb, vec3( 0.299, 0.587, 0.114 ) );
		color.rgb = vec3( luma );
	}
	else if( Mode > 2.5 )
	{
		float scan = 0.5 + 0.5 * sin( cellUV.y * 80.0 + time * 4.0 );
		color.rgb = vec3( 0.1, 1.0, 0.2 ) * scan;
	}

	if( Fan_Comp > 0.001 )
	{
		float fan = fract( Phase + ( cell.x + cell.y ) * 0.05 + time * 0.1 );
		float fanMask = smoothstep( 0.0, max( Length, 0.001 ), fan );
		color.rgb *= mix( 1.0, fanMask, Fan_Comp );
	}

	if( Grid_Size > 0.001 )
	{
		float gx = smoothstep( 0.0, Grid_Size, min( cellUV.x, 1.0 - cellUV.x ) );
		float gy = smoothstep( 0.0, Grid_Size, min( cellUV.y, 1.0 - cellUV.y ) );
		float line = 1.0 - min( gx, gy );
		color = mix( color, Grid_Color, line * Grid_Color.a );
	}

	fragColor = color * shapeMask * op * mask;
}
)";

class Tiler : public chaser::SliceEffect
{
public:
	Tiler()
	{
		Configure( _fragmentShaderCode );

		AddParam( ParamOption::Create( "View", { { "Slices", 0.0f }, { "Stage", 1.0f } }, 0 ) );
		AddParam( ParamRange::Create( "TileSize", 0.1f, { 0.02f, 0.5f } ) );
		AddParam( ParamOption::Create( "Color", { { "Pattern", 0.0f }, { "Sample", 1.0f } }, 0 ) );
		AddParam( ParamRange::Create( "Phase", 0.0f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Seed", 0.0f, { 0.0f, 1.0f } ) );
		AddParam( ParamOption::Create( "Mirror Slice X", { { "Off", 0.0f }, { "On", 1.0f } }, 0 ) );
		AddParam( ParamOption::Create( "Mirror Slice Y", { { "Off", 0.0f }, { "On", 1.0f } }, 0 ) );
		AddParam( ParamOption::Create(
			"Mode",
			{ { "Rainbow", 0.0f }, { "Minimal", 1.0f }, { "Texture", 2.0f }, { "Matrix", 3.0f } },
			0 ) );
		AddParam( ParamOption::Create( "Mirror Comp", { { "Off", 0.0f }, { "On", 1.0f } }, 0 ) );
		AddParam( ParamRange::Create( "Randomise", 0.0f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Fan Comp", 0.0f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Length", 0.5f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Hue", 0.0f, { 0.0f, 1.0f } ) );
		AddParam( ParamOption::Create( "Shape", { { "Square", 0.0f }, { "Circle", 1.0f } }, 0 ) );
		AddParam( ParamRange::Create( "Radius", 0.8f, { 0.1f, 1.0f } ) );
		AddParam( ParamRange::Create( "Softness", 0.05f, { 0.0f, 0.5f } ) );
		AddParam( ParamOption::Create( "Edge Only", { { "Off", 0.0f }, { "On", 1.0f } }, 0 ) );
		AddParam( ParamRange::Create( "Grid Size", 0.02f, { 0.0f, 0.5f } ) );
		AddParam( Param::Create( "Grid Color", FF_TYPE_HUE, 0.0f ) );
		AddParam( Param::Create( "Grid Color_sat", FF_TYPE_SATURATION, 0.0f ) );
		AddParam( Param::Create( "Grid Color_brt", FF_TYPE_BRIGHTNESS, 1.0f ) );
		AddParam( Param::Create( "Grid Color_a", FF_TYPE_ALPHA, 0.25f ) );

		FFGLLog::LogToHost( "Created Slice Tiler effect" );
	}
};

static CFFGLPluginInfo PluginInfo(
	PluginFactory< Tiler >,
	"TLR1",
	"Slice Tiler",
	2,
	1,
	1,
	0,
	FF_EFFECT,
	"Tile, mirror and colorize the Advanced Output slices",
	"Projeto Padrao" );
