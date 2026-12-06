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
uniform float uWipeStep;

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
		fragColor = vec4( 0.0 );
		return;
	}

	vec4 geom = texelFetch( sliceGeomTex, ivec2( id - 1, 0 ), 0 );
	float op  = texelFetch( sliceOpacityTex, ivec2( id - 1, 0 ), 0 ).r;
	if( op <= 0.001 )
	{
		fragColor = vec4( 0.0 );
		return;
	}

	float parity = mod( float( id ), 2.0 );
	if( Odd_Even > 0.5 && Odd_Even < 1.5 && parity < 0.5 )
	{
		fragColor = vec4( 0.0 );
		return;
	}
	if( Odd_Even > 1.5 && parity > 0.5 )
	{
		fragColor = vec4( 0.0 );
		return;
	}

	vec2 sampleUV = uv;
	if( Scaling > 0.5 && Scaling < 1.5 )
	{
		vec2 local = clamp( ( mapUV - geom.xy ) / max( geom.zw, vec2( 1e-5 ) ), 0.0, 1.0 );
		float sliceAspect   = ( geom.z * resolution.x ) / max( geom.w * resolution.y, 1e-5 );
		float contentAspect = resolution.x / max( resolution.y, 1.0 );

		vec2 fit = vec2( 1.0 );
		if( contentAspect > sliceAspect )
			fit.x = sliceAspect / contentAspect;
		else
			fit.y = contentAspect / sliceAspect;

		vec2 contentLocal = vec2( 0.5 ) + ( local - vec2( 0.5 ) ) * fit;
		sampleUV = vec2( contentLocal.x, 1.0 - contentLocal.y );
	}
	else if( Scaling > 1.5 )
	{
		vec2 local = clamp( ( mapUV - geom.xy ) / max( geom.zw, vec2( 1e-5 ) ), 0.0, 1.0 );
		sampleUV = vec2( local.x, 1.0 - local.y );
	}

	vec2 local = clamp( ( mapUV - geom.xy ) / max( geom.zw, vec2( 1e-5 ) ), 0.0, 1.0 );
	float direction = Flip_Direction > 0.5 ? local.y : local.x;
	if( Swap_Directions > 0.5 && parity > 0.5 )
		direction = 1.0 - direction;

	float offset = fract( float( id ) * 0.61803398875 ) * Overlap;
	float phase  = fract( uWipeStep * max( Loops, 1.0 ) + offset );
	float edge   = max( Length, 0.001 );
	float wipe   = smoothstep( direction - edge, direction + edge, phase );

	vec4 color = texture( inputTexture, clamp( sampleUV, 0.0, 1.0 ) * maxUV );
	fragColor  = color * mask * op * wipe;
}
)";

class Wiper : public chaser::SliceEffect
{
public:
	Wiper()
	{
		Configure( _fragmentShaderCode );

		AddParam( ParamOption::Create(
			"Scaling",
			{ { "Mask", 0.0f }, { "Fill", 1.0f }, { "Stretch", 2.0f } },
			1 ) );
		AddParam( ParamRange::CreateInteger( "Sequence", 0, { 0.0f, 15.0f } ) );
		AddParam( ParamOption::Create( "Mode", { { "Auto", 0.0f }, { "Manual", 1.0f } }, 0 ) );
		AddParam( ParamTrigger::Create( "Next" ) );
		AddParam( ParamRange::Create( "Speed", 0.5f, { 0.0f, 1.0f } ) );
		AddParam( ParamOption::Create(
			"Envelope",
			{ { "Linear", 0.0f }, { "Sine", 1.0f }, { "Exponential", 2.0f }, { "Smooth", 3.0f }, { "Triangle", 4.0f } },
			0 ) );
		AddParam( ParamRange::Create( "Step", 0.0f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Length", 0.2f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::Create( "Overlap", 0.5f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::CreateInteger( "Loops", 1, { 1.0f, 8.0f } ) );
		AddParam( ParamOption::Create(
			"Flip Direction",
			{ { "Horizontal", 0.0f }, { "Vertical", 1.0f } },
			0 ) );
		AddParam( ParamOption::Create(
			"Odd/Even",
			{ { "All", 0.0f }, { "Odd", 1.0f }, { "Even", 2.0f } },
			0 ) );
		AddParam( ParamOption::Create( "Swap Directions", { { "Off", 0.0f }, { "On", 1.0f } }, 0 ) );

		FFGLLog::LogToHost( "Created Slice Wiper effect" );
	}

protected:
	void UpdateSlices() override
	{
		auto value = [ this ]( const char* name, float fallback ) {
			auto param = GetParam( name );
			return param ? param->GetValue() : fallback;
		};

		const int sequenceIndex = static_cast< int >( std::lround( value( "Sequence", 0.0f ) ) );
		const int envelope = static_cast< int >( std::lround( value( "Envelope", 0.0f ) ) );
		const bool manual = value( "Mode", 0.0f ) > 0.5f;

		const bool next = value( "Next", 0.0f ) > 0.5f;
		if( next && !m_lastNext )
			m_manualStep += 1.0f;
		m_lastNext = next;

		if( !manual )
			m_autoStep += this->deltaTime * ( 0.05f + value( "Speed", 0.5f ) * 0.5f );

		float step = ( manual ? m_manualStep : m_autoStep ) + value( "Step", 0.0f );
		m_wipeStep = step;
		step -= std::floor( step );

		Runtime().ComputeSequence( sequenceIndex, step, 0.0f, envelope );
	}

	void SetExtraUniforms() override
	{
		shader.Set( "uWipeStep", m_wipeStep );
	}

private:
	float m_autoStep = 0.0f;
	float m_manualStep = 0.0f;
	float m_wipeStep = 0.0f;
	bool m_lastNext = false;
};

static CFFGLPluginInfo PluginInfo(
	PluginFactory< Wiper >,
	"WPR1",
	"Slice Wiper",
	2,
	1,
	1,
	0,
	FF_EFFECT,
	"Directional wipe transitions between Advanced Output slices",
	"Projeto Padrao" );
