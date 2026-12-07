#include <FFGLSDK.h>

#include <SlicePlugin.h>

using namespace ffglqs;

static const char _fragmentShaderCode[] = R"(
uniform vec2 maxUV;
uniform sampler2D sliceIdTex;
uniform sampler2D sliceMaskTex;
uniform sampler2D sliceGeomTex;
uniform sampler2D sliceOpacityTex;
uniform sampler2D slicePairTex;
uniform float uHasData;
uniform float uFade;
uniform float uBlast;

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
	vec2 pair = texelFetch( slicePairTex, ivec2( id - 1, 0 ), 0 ).rg;
	float op  = mix( pair.g, pair.r, uFade );

	if( op <= 0.001 )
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

	vec4 color = texture( inputTexture, clamp( sampleUV, 0.0, 1.0 ) * maxUV );
	color *= mask * op;
	color = mix( color, vec4( 1.0 ), uBlast * 0.35 );
	fragColor = color;
}
)";

class Bumper : public chaser::SliceEffect
{
public:
	Bumper()
	{
		Configure( _fragmentShaderCode );

		AddParam( ParamOption::Create(
			"Scaling",
			{ { "Mask", 0.0f }, { "Fill", 1.0f }, { "Stretch", 2.0f } },
			1 ) );
		AddParam( ParamRange::CreateInteger( "Sequence", 0, { 0.0f, 15.0f } ) );
		AddParam( ParamRange::Create( "Fade Speed", 0.25f, { 0.0f, 1.0f } ) );
		AddParam( ParamTrigger::Create( "Previous" ) );
		AddParam( ParamTrigger::Create( "Next" ) );
		AddParam( ParamTrigger::Create( "Blast" ) );
		AddParam( ParamRange::Create( "Blast Speed", 0.5f, { 0.0f, 1.0f } ) );
		AddParam( ParamOption::Create(
			"Envelope",
			{ { "Linear", 0.0f }, { "Sine", 1.0f }, { "Exponential", 2.0f }, { "Smooth", 3.0f }, { "Triangle", 4.0f } },
			3 ) );
		AddParam( ParamOption::Create( "Auto Reset", { { "Off", 0.0f }, { "On", 1.0f } }, 0 ) );
		AddParam( ParamRange::Create( "Reset Delay", 2.0f, { 0.0f, 10.0f } ) );

		FFGLLog::LogToHost( "Created Slice Bumper effect" );
	}

protected:
	void UpdateSlices() override
	{
		const int count = Runtime().sliceCount();
		if( count <= 0 )
			return;

		if( static_cast< int >( m_from.size() ) != count )
		{
			m_from.assign( count, 0.0f );
			m_to.assign( count, 0.0f );
			m_pair.assign( static_cast< size_t >( count ) * 2, 0.0f );
		}

		auto value = [ this ]( const char* name, float fallback ) {
			auto param = GetParam( name );
			return param ? param->GetValue() : fallback;
		};

		const int sequenceIndex = static_cast< int >( std::lround( value( "Sequence", 0.0f ) ) );
		const int envelope = static_cast< int >( std::lround( value( "Envelope", 3.0f ) ) );

		if( sequenceIndex != m_lastSequence )
		{
			m_lastSequence = sequenceIndex;
			m_targetStep = 0;
			m_fromStep = 0;
			m_fade = 1.0f;
		}

		const bool next = value( "Next", 0.0f ) > 0.5f;
		const bool previous = value( "Previous", 0.0f ) > 0.5f;
		const bool blast = value( "Blast", 0.0f ) > 0.5f;

		if( ( next && !m_lastNext ) || ( blast && !m_lastBlast ) )
		{
			m_fromStep = m_targetStep;
			++m_targetStep;
			m_fade = 0.0f;
			m_sinceTrigger = 0.0f;
			if( blast && !m_lastBlast )
				m_blast = 1.0f;
		}

		if( previous && !m_lastPrevious )
		{
			m_fromStep = m_targetStep;
			--m_targetStep;
			m_fade = 0.0f;
			m_sinceTrigger = 0.0f;
		}

		m_lastNext = next;
		m_lastPrevious = previous;
		m_lastBlast = blast;

		m_sinceTrigger += this->deltaTime;
		if( value( "Auto Reset", 0.0f ) > 0.5f && m_sinceTrigger > value( "Reset Delay", 2.0f ) &&
			m_targetStep != 0 )
		{
			m_fromStep = m_targetStep;
			m_targetStep = 0;
			m_fade = 0.0f;
			m_sinceTrigger = 0.0f;
		}

		const float fadeSpeed = 0.5f + value( "Fade Speed", 0.25f ) * 6.0f;
		m_fade = std::min( 1.0f, m_fade + this->deltaTime * fadeSpeed );
		m_fadeCurve = chaser::envelopeValue( envelope, m_fade );

		m_blast = std::max( 0.0f, m_blast - this->deltaTime * ( 1.0f + value( "Blast Speed", 0.5f ) * 8.0f ) );

		auto fillStep = [ & ]( int stepIndex, std::vector< float >& out ) {
			std::fill( out.begin(), out.end(), 0.0f );
			const auto& data = Runtime().data();
			if( data.sequences.empty() )
				return;
			const int seq = std::clamp( sequenceIndex, 0, static_cast< int >( data.sequences.size() ) - 1 );
			const auto& sequence = data.sequences[ seq ];
			const int steps = static_cast< int >( sequence.steps.size() );
			if( steps == 0 )
				return;
			stepIndex %= steps;
			if( stepIndex < 0 )
				stepIndex += steps;

			for( const auto& id : sequence.steps[ stepIndex ].sliceIds )
			{
				const int index = data.sliceIndex( id ) - 1;
				if( index >= 0 && index < count )
					out[ index ] = 1.0f;
			}
		};

		fillStep( m_fromStep, m_from );
		fillStep( m_targetStep, m_to );

		for( int i = 0; i < count; ++i )
		{
			m_pair[ static_cast< size_t >( i ) * 2 + 0 ] = m_to[ i ];
			m_pair[ static_cast< size_t >( i ) * 2 + 1 ] = m_from[ i ];
		}

		const int target = sliceTarget();
		if( target > 0 )
		{
			for( int i = 0; i < count; ++i )
			{
				if( i == target - 1 )
					continue;
				m_pair[ static_cast< size_t >( i ) * 2 + 0 ] = 0.0f;
				m_pair[ static_cast< size_t >( i ) * 2 + 1 ] = 0.0f;
			}
		}

		chaser::ensureTexture( m_pairTex, count, 1, GL_RG32F, GL_RG, GL_FLOAT, GL_NEAREST, m_pair.data() );
	}

	void BindExtra() override
	{
		chaser::bindTexture( m_pairBinding, GL_TEXTURE5, m_pairTex );
	}

	void UnbindExtra() override
	{
		chaser::restoreTexture( m_pairBinding );
	}

	void SetExtraUniforms() override
	{
		shader.Set( "slicePairTex", 5 );
		shader.Set( "uFade", m_fadeCurve );
		shader.Set( "uBlast", m_blast );
	}

	void CleanExtra() override
	{
		if( m_pairTex != 0 )
		{
			glDeleteTextures( 1, &m_pairTex );
			m_pairTex = 0;
		}
	}

private:
	std::vector< float > m_from;
	std::vector< float > m_to;
	std::vector< float > m_pair;
	GLuint m_pairTex = 0;
	chaser::TextureBinding m_pairBinding;

	int m_lastSequence = -1;
	int m_fromStep = 0;
	int m_targetStep = 0;
	float m_fade = 1.0f;
	float m_fadeCurve = 1.0f;
	float m_blast = 0.0f;
	float m_sinceTrigger = 0.0f;
	bool m_lastNext = false;
	bool m_lastPrevious = false;
	bool m_lastBlast = false;
};

static CFFGLPluginInfo PluginInfo(
	PluginFactory< Bumper >,
	"BMP1",
	"Slice Bumper",
	2,
	1,
	1,
	0,
	FF_EFFECT,
	"Step bumping with crossfades, blast and auto reset",
	"Projeto Padrao" );
