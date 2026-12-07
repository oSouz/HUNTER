#include <FFGLSDK.h>

#include <SlicePlugin.h>

#include <numeric>
#include <random>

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
	vec2 pair = texelFetch( slicePairTex, ivec2( id - 1, 0 ), 0 ).rg;
	float op  = mix( pair.g, pair.r, uFade );

	if( op <= 0.001 )
	{
		fragColor = View > 0.5 ? src : vec4( 0.0 );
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
	fragColor  = color * mask * op;
}
)";

class RandomEffect : public chaser::SliceEffect
{
public:
	RandomEffect() :
		m_rng( std::random_device{}() )
	{
		Configure( _fragmentShaderCode );

		AddParam( ParamOption::Create(
			"Scaling",
			{ { "Mask", 0.0f }, { "Fill", 1.0f }, { "Stretch", 2.0f } },
			1 ) );
		AddParam( ParamOption::Create( "View", { { "Slices", 0.0f }, { "Stage", 1.0f } }, 0 ) );
		AddParam( ParamOption::Create( "Mode", { { "Auto", 0.0f }, { "Manual", 1.0f } }, 0 ) );
		AddParam( ParamRange::Create( "Speed", 0.5f, { 0.0f, 1.0f } ) );
		AddParam( ParamTrigger::Create( "Next" ) );
		AddParam( ParamRange::Create( "Fade Speed", 0.5f, { 0.0f, 1.0f } ) );
		AddParam( ParamRange::CreateInteger( "Max Slices", 4, { 1.0f, 64.0f } ) );
		AddParam( ParamRange::Create( "Echoes", 0.35f, { 0.0f, 1.0f } ) );
		AddParam( ParamOption::Create(
			"Envelope",
			{ { "Linear", 0.0f }, { "Sine", 1.0f }, { "Exponential", 2.0f }, { "Smooth", 3.0f }, { "Triangle", 4.0f } },
			3 ) );

		FFGLLog::LogToHost( "Created Slice Random effect" );
	}

protected:
	void UpdateSlices() override
	{
		const int count = Runtime().sliceCount();
		if( count <= 0 )
			return;

		if( static_cast< int >( m_current.size() ) != count )
		{
			m_current.assign( count, 0.0f );
			m_previous.assign( count, 0.0f );
			m_pair.assign( static_cast< size_t >( count ) * 2, 0.0f );
			Pick( count );
			m_fade = 1.0f;
		}

		auto value = [ this ]( const char* name, float fallback ) {
			auto param = GetParam( name );
			return param ? param->GetValue() : fallback;
		};

		const bool manual = value( "Mode", 0.0f ) > 0.5f;
		const bool next = value( "Next", 0.0f ) > 0.5f;

		bool pick = next && !m_lastNext;
		m_lastNext = next;

		if( !manual )
		{
			m_timer += this->deltaTime;
			const float interval = 0.25f + ( 1.0f - value( "Speed", 0.5f ) ) * 2.0f;
			if( m_timer >= interval )
			{
				m_timer = 0.0f;
				pick = true;
			}
		}

		if( pick )
		{
			const float decay = 0.25f + ( 1.0f - std::clamp( value( "Echoes", 0.35f ), 0.0f, 1.0f ) ) * 0.7f;
			for( int i = 0; i < count; ++i )
				m_previous[ i ] = std::max( m_previous[ i ] * decay, m_current[ i ] );

			Pick( count );
			m_fade = 0.0f;
		}

		const float fadeSpeed = 0.5f + value( "Fade Speed", 0.5f ) * 6.0f;
		m_fade = std::min( 1.0f, m_fade + this->deltaTime * fadeSpeed );
		m_fadeCurve = chaser::envelopeValue(
			static_cast< int >( std::lround( value( "Envelope", 3.0f ) ) ),
			m_fade );

		for( int i = 0; i < count; ++i )
		{
			m_pair[ static_cast< size_t >( i ) * 2 + 0 ] = m_current[ i ];
			m_pair[ static_cast< size_t >( i ) * 2 + 1 ] = m_previous[ i ];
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
	void Pick( int count )
	{
		std::fill( m_current.begin(), m_current.end(), 0.0f );

		auto param = GetParam( "Max Slices" );
		int maxSlices = param ? static_cast< int >( std::lround( param->GetValue() ) ) : 4;
		maxSlices = std::clamp( maxSlices, 1, count );

		std::vector< int > indices( count );
		std::iota( indices.begin(), indices.end(), 0 );
		std::shuffle( indices.begin(), indices.end(), m_rng );

		for( int i = 0; i < maxSlices; ++i )
			m_current[ indices[ i ] ] = 1.0f;
	}

	std::vector< float > m_current;
	std::vector< float > m_previous;
	std::vector< float > m_pair;
	GLuint m_pairTex = 0;
	chaser::TextureBinding m_pairBinding;
	std::mt19937 m_rng;

	float m_fade = 1.0f;
	float m_fadeCurve = 1.0f;
	float m_timer = 0.0f;
	bool m_lastNext = false;
};

static CFFGLPluginInfo PluginInfo(
	PluginFactory< RandomEffect >,
	"RND1",
	"Slice Random",
	2,
	1,
	1,
	0,
	FF_EFFECT,
	"Random slice chase with crossfades and echoes",
	"Projeto Padrao" );
