#include <FFGLSDK.h>

#include <SlicePlugin.h>

using namespace ffglqs;

static const char _fragmentShaderCode[] = R"(
uniform float uStrikeAge;
uniform float uSeed;
uniform sampler2D sliceIdTex;
uniform sampler2D sliceMaskTex;
uniform sampler2D sliceOpacityTex;
uniform float uHasData;

float hash21( vec2 p )
{
	return fract( sin( dot( p, vec2( 127.1, 311.7 ) ) ) * 43758.5453 );
}

float noise21( vec2 p )
{
	vec2 i = floor( p );
	vec2 f = fract( p );
	f = f * f * ( 3.0 - 2.0 * f );

	float a = hash21( i );
	float b = hash21( i + vec2( 1.0, 0.0 ) );
	float c = hash21( i + vec2( 0.0, 1.0 ) );
	float d = hash21( i + vec2( 1.0, 1.0 ) );

	return mix( mix( a, b, f.x ), mix( c, d, f.x ), f.y );
}

float fbm( vec2 p )
{
	float value = 0.0;
	float amplitude = 0.5;
	for( int i = 0; i < 5; ++i )
	{
		value += amplitude * noise21( p );
		p *= 2.0;
		amplitude *= 0.5;
	}
	return value;
}

float bolt( vec2 uv, float seed, float t )
{
	float detail = max( Detail, 1.0 );
	float wobble = fbm( vec2( uv.y * detail, seed + t * 0.5 ) );
	float center = 0.5 + ( wobble - 0.5 ) * Jaggedness;

	float twitch = ( hash21( vec2( floor( time * Twitch_Rate * 60.0 ), seed ) ) - 0.5 ) * Twitch_Amount * 0.05;
	center += twitch;

	float thickness = mix( 0.002, 0.04, Thickness );
	float d = abs( uv.x - center );
	float core = exp( -d / max( thickness, 0.0005 ) );
	float glow = exp( -d / max( thickness * 6.0, 0.001 ) ) * Glow;

	float forks = 0.0;
	for( int j = 0; j < 5; ++j )
	{
		if( float( j ) >= Fork_Depth )
			break;

		float fj = float( j );
		float branchY = 0.25 + hash21( vec2( seed + fj, 3.0 ) ) * 0.5;
		float side = hash21( vec2( seed + fj, 7.0 ) ) > 0.5 ? 1.0 : -1.0;
		float angle = side * mix( 0.2, 2.0, Fork_Angle );
		float branchX = center + ( uv.y - branchY ) * angle * 0.3 * Fork_Length;
		float bd = abs( uv.x - branchX );
		float branch = exp( -bd / max( thickness * 0.6, 0.0005 ) ) * Forkiness;
		forks += branch * step( branchY, uv.y );
	}

	return core + glow + forks;
}

void main()
{
	vec2 uv = vec2( i_uv.x, 1.0 - i_uv.y );
	if( Flip_Direction > 0.5 )
		uv.x = 1.0 - uv.x;

	float t = time * ( 0.5 + Strike_Speed * 2.0 );
	float intensity = 0.0;

	for( int i = 0; i < 3; ++i )
	{
		float fi = float( i );
		float parity = mod( fi, 2.0 );
		if( Odd_Even > 0.5 && Odd_Even < 1.5 && parity < 0.5 )
			continue;
		if( Odd_Even > 1.5 && parity > 0.5 )
			continue;

		vec2 buv = uv;
		if( Swap_Directions > 0.5 && parity > 0.5 )
			buv.x = 1.0 - buv.x;

		intensity += bolt( buv, uSeed + fi * 7.0, t + fi * 3.0 );
	}

	float age = max( uStrikeAge, 0.0 );
	float fade = exp( -age * ( 0.5 + Fade_Out * 6.0 ) );
	intensity *= fade;

	float mask = 1.0;
	if( uHasData > 0.5 )
	{
		vec2 mapUV = vec2( i_uv.x, 1.0 - i_uv.y );
		float idf  = texture( sliceIdTex, mapUV ).r;
		int id     = int( floor( idf + 0.5 ) );
		if( id <= 0 )
		{
			fragColor = vec4( 0.0 );
			return;
		}
		mask = texture( sliceMaskTex, mapUV ).r;
		mask *= texelFetch( sliceOpacityTex, ivec2( id - 1, 0 ), 0 ).r;
		if( mask <= 0.001 )
		{
			fragColor = vec4( 0.0 );
			return;
		}
	}

	vec3 color = vec3( Red, Green, Blue ) * intensity * mask;
	fragColor = vec4( color, 1.0 );
}
)";

class Lightning : public chaser::SliceSource
{
public:
	Lightning()
	{
		Configure( _fragmentShaderCode );

		AddParam( ParamTrigger::Create( "Strike" ) );
		AddParam( ParamRange::CreateInteger( "Sequence", 0, { 0.0f, 15.0f } ) );
		AddParam( ParamRange::Create( "Forkiness", 0.35f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Fork Length", 0.5f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Fork Angle", 0.5f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::CreateInteger( "Fork Depth", 3, { 1.0f, 5.0f } ) );
		AddParam( ParamRange::Create( "Jaggedness", 0.6f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Detail", 8.0f, { 1.0f, 20.0f } ) );
		AddParam( ParamRange::Create( "Thickness", 0.35f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Glow", 0.6f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Red", 0.7f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Green", 0.8f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Blue", 1.0f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Strike Speed", 0.5f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Twitch Rate", 0.5f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Twitch Amount", 0.3f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Fade Out", 0.5f, { 0.0f, 1.0f } ) );
		AddParam( ParamOption::Create( "Flip Direction", { { "Off", 0.0f }, { "On", 1.0f } }, 0 ) );
		AddParam( ParamOption::Create(
			"Odd/Even",
			{ { "All", 0.0f }, { "Odd", 1.0f }, { "Even", 2.0f } },
			0 ) );
		AddParam( ParamOption::Create( "Swap Directions", { { "Off", 0.0f }, { "On", 1.0f } }, 0 ) );

		FFGLLog::LogToHost( "Created Slice Lightning source" );
	}

protected:
	void UpdateSlices() override
	{
		Runtime().SetAllOpacity( 1.0f );

		const bool strike = GetParam( "Strike" ) && GetParam( "Strike" )->GetValue() > 0.5f;
		if( strike && !m_lastStrike )
			m_strikeTime = this->timeNow;
		m_lastStrike = strike;

		const float speed = GetParam( "Strike Speed" ) ? GetParam( "Strike Speed" )->GetValue() : 0.5f;
		const float interval = 0.5f + ( 1.0f - speed ) * 2.5f;
		if( this->timeNow - m_strikeTime > interval )
			m_strikeTime = this->timeNow;
	}

	void SetExtraUniforms() override
	{
		const int sequence = static_cast< int >( std::lround(
			GetParam( "Sequence" ) ? GetParam( "Sequence" )->GetValue() : 0.0f ) );
		shader.Set( "uSeed", static_cast< float >( sequence ) * 13.0f );
		shader.Set( "uStrikeAge", std::max( 0.0f, this->timeNow - m_strikeTime ) );
	}

private:
	float m_strikeTime = -100.0f;
	bool m_lastStrike = false;
};

static CFFGLPluginInfo PluginInfo(
	PluginFactory< Lightning >,
	"LTN1",
	"Slice Lightning",
	2,
	1,
	1,
	0,
	FF_SOURCE,
	"Procedural lightning bolts with forks, glow and twitch",
	"Projeto Padrao" );
