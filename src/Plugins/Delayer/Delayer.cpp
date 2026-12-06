#include <FFGLSDK.h>

#include <SlicePlugin.h>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace ffglqs;

static const char _fragmentShaderCode[] = R"(
uniform vec2 maxUV;
uniform sampler2D delayTexture;
uniform sampler2D sliceIdTex;
uniform sampler2D sliceMaskTex;
uniform sampler2D sliceGeomTex;
uniform sampler2D sliceOpacityTex;
uniform float uHasData;
uniform float uCopy;

void main()
{
	if( uCopy > 0.5 )
	{
		fragColor = texture( inputTexture, i_uv );
		return;
	}

	vec4 delayed = texture( delayTexture, i_uv );
	if( uHasData < 0.5 )
	{
		fragColor = delayed;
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

	vec4 color = texture( delayTexture, clamp( sampleUV, 0.0, 1.0 ) );
	fragColor  = color * mask * op;
}
)";

class Delayer : public chaser::SliceEffect
{
public:
	Delayer()
	{
		Configure( _fragmentShaderCode );

		AddParam( ParamOption::Create(
			"Scaling",
			{ { "Mask", 0.0f }, { "Fill", 1.0f }, { "Stretch", 2.0f } },
			1 ) );
		AddParam( ParamRange::CreateInteger( "Sequence", 0, { 0.0f, 15.0f } ) );
		AddParam( ParamRange::Create( "Delay", 0.2f, { 0.0f, 1.0f } ) );
		AddParam( ParamOption::Create( "Reverse", { { "Off", 0.0f }, { "On", 1.0f } }, 0 ) );
		AddParam( ParamOption::Create(
			"Set Delay In",
			{ { "Frames", 0.0f }, { "Seconds", 1.0f }, { "Beats", 2.0f } },
			0 ) );
		AddParam( ParamRange::CreateInteger( "Max Frames", 30, { 1.0f, 60.0f } ) );
		AddParam( ParamRange::Create( "Max Seconds", 2.0f, { 0.0f, 10.0f } ) );
		AddParam( ParamRange::Create( "Max Beats", 4.0f, { 0.0f, 16.0f } ) );
		AddParam( ParamRange::Create( "Quality", 1.0f, { 0.0f, 1.0f } ) );
		AddParam( ParamOption::Create( "Auto Reset", { { "Off", 0.0f }, { "On", 1.0f } }, 0 ) );
		AddParam( ParamRange::Create( "Reset Delay", 2.0f, { 0.0f, 10.0f } ) );

		FFGLLog::LogToHost( "Created Slice Delayer effect" );
	}

protected:
	void UpdateSlices() override
	{
		Runtime().SetAllOpacity( 1.0f );

		const bool autoReset = GetParam( "Auto Reset" ) && GetParam( "Auto Reset" )->GetValue() > 0.5f;
		const float resetDelay = GetParam( "Reset Delay" ) ? GetParam( "Reset Delay" )->GetValue() : 2.0f;
		if( autoReset )
		{
			m_resetTimer += this->deltaTime;
			if( m_resetTimer > resetDelay )
			{
				m_resetTimer = 0.0f;
				m_framesPushed = 0;
				m_head = 0;
			}
		}
		else
		{
			m_resetTimer = 0.0f;
		}
	}

	bool InitExtra() override
	{
		return RecreateHistory();
	}

	void CleanExtra() override
	{
		ReleaseHistory();
	}

	FFResult Render( ProcessOpenGLStruct* inputTextures ) override
	{
		if( !inputTextures || inputTextures->numInputTextures < 1 ||
			inputTextures->inputTextures[ 0 ] == nullptr )
			return FF_FAIL;

		GLint previousFBO = 0;
		GLint previousViewport[ 4 ] = {};
		GLint previousActive = 0;
		glGetIntegerv( GL_FRAMEBUFFER_BINDING, &previousFBO );
		glGetIntegerv( GL_VIEWPORT, previousViewport );
		glGetIntegerv( GL_ACTIVE_TEXTURE, &previousActive );

		if( !EnsureHistory() )
			return FF_FAIL;

		chaser::TextureBinding bindings[ 6 ];
		int bindingCount = 0;

		const auto* input = inputTextures->inputTextures[ 0 ];
		const FFGLTexCoords maxCoords = GetMaxGLTexCoords( *input );

		// 1) Capture the current frame into the ring buffer.
		glBindFramebuffer( GL_FRAMEBUFFER, m_fbos[ m_head ] );
		glViewport( 0, 0, m_width, m_height );

		chaser::bindTexture( bindings[ bindingCount++ ], GL_TEXTURE0, input->Handle );
		shader.Set( "inputTexture", 0 );
		shader.Set( "maxUV", maxCoords.s, maxCoords.t );
		shader.Set( "uCopy", 1.0f );
		quad.Draw();
		chaser::restoreTexture( bindings[ --bindingCount ] );

		const int written = m_head;
		m_head = ( m_head + 1 ) % m_historySize;
		m_framesPushed = std::min( m_framesPushed + 1, m_historySize );

		// 2) Draw the delayed frame through the slice mask.
		glBindFramebuffer( GL_FRAMEBUFFER, inputTextures->HostFBO );
		glViewport( 0, 0, (GLsizei)currentViewport.width, (GLsizei)currentViewport.height );

		int delayFrames = ComputeDelayFrames();
		if( GetParam( "Reverse" ) && GetParam( "Reverse" )->GetValue() > 0.5f )
			delayFrames = ( m_historySize - 1 ) - delayFrames;
		delayFrames = std::clamp( delayFrames, 0, std::max( 0, m_framesPushed - 1 ) );
		const int readIndex = ( written - delayFrames + m_historySize * 2 ) % m_historySize;

		chaser::bindTexture( bindings[ bindingCount++ ], GL_TEXTURE0, input->Handle );
		chaser::bindTexture( bindings[ bindingCount++ ], GL_TEXTURE1, Runtime().idTexture() );
		chaser::bindTexture( bindings[ bindingCount++ ], GL_TEXTURE2, Runtime().maskTexture() );
		chaser::bindTexture( bindings[ bindingCount++ ], GL_TEXTURE3, Runtime().geometryTexture() );
		chaser::bindTexture( bindings[ bindingCount++ ], GL_TEXTURE4, Runtime().opacityTexture() );
		chaser::bindTexture( bindings[ bindingCount++ ], GL_TEXTURE5, m_textures[ readIndex ] );

		shader.Set( "inputTexture", 0 );
		shader.Set( "delayTexture", 5 );
		shader.Set( "sliceIdTex", 1 );
		shader.Set( "sliceMaskTex", 2 );
		shader.Set( "sliceGeomTex", 3 );
		shader.Set( "sliceOpacityTex", 4 );
		shader.Set( "maxUV", maxCoords.s, maxCoords.t );
		shader.Set( "uHasData", Runtime().loaded() ? 1.0f : 0.0f );
		shader.Set( "uCopy", 0.0f );

		quad.Draw();

		for( int i = bindingCount - 1; i >= 0; --i )
			chaser::restoreTexture( bindings[ i ] );
		glActiveTexture( previousActive );

		glBindFramebuffer( GL_FRAMEBUFFER, (GLuint)previousFBO );
		glViewport( previousViewport[ 0 ], previousViewport[ 1 ], previousViewport[ 2 ], previousViewport[ 3 ] );

		return FF_SUCCESS;
	}

private:
	bool EnsureHistory()
	{
		auto value = [ this ]( const char* name, float fallback ) {
			auto param = GetParam( name );
			return param ? param->GetValue() : fallback;
		};

		const int maxFrames = std::clamp( static_cast< int >( std::lround( value( "Max Frames", 30.0f ) ) ), 1, 60 );
		const int desiredSize = maxFrames + 1;
		const float quality = std::clamp( value( "Quality", 1.0f ), 0.0f, 1.0f );
		const float scale = 0.5f + quality * 0.5f;

		int width = std::max( 1, static_cast< int >( std::lround( currentViewport.width * scale ) ) );
		int height = std::max( 1, static_cast< int >( std::lround( currentViewport.height * scale ) ) );
		width = std::min( width, 1280 );
		height = std::min( height, 720 );

		if( desiredSize == m_historySize && width == m_width && height == m_height && !m_fbos.empty() )
			return true;

		m_historySize = desiredSize;
		m_width = width;
		m_height = height;
		m_head = 0;
		m_framesPushed = 0;
		return RecreateHistory();
	}

	bool RecreateHistory()
	{
		ReleaseHistory();

		if( m_historySize <= 0 || m_width <= 0 || m_height <= 0 )
		{
			m_width = std::max( 1, static_cast< int >( currentViewport.width ) );
			m_height = std::max( 1, static_cast< int >( currentViewport.height ) );
			m_historySize = 31;
		}

		m_fbos.assign( m_historySize, 0 );
		m_textures.assign( m_historySize, 0 );

		GLint previousTexture = 0;
		glGetIntegerv( GL_TEXTURE_BINDING_2D, &previousTexture );

		glGenFramebuffers( m_historySize, m_fbos.data() );
		glGenTextures( m_historySize, m_textures.data() );

		for( int i = 0; i < m_historySize; ++i )
		{
			glBindTexture( GL_TEXTURE_2D, m_textures[ i ] );
			glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
			glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
			glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
			glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
			glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, m_width, m_height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr );

			glBindFramebuffer( GL_FRAMEBUFFER, m_fbos[ i ] );
			glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_textures[ i ], 0 );
			if( glCheckFramebufferStatus( GL_FRAMEBUFFER ) != GL_FRAMEBUFFER_COMPLETE )
			{
				ReleaseHistory();
				return false;
			}
		}

		glBindFramebuffer( GL_FRAMEBUFFER, 0 );
		glBindTexture( GL_TEXTURE_2D, previousTexture );
		return true;
	}

	void ReleaseHistory()
	{
		if( !m_fbos.empty() )
			glDeleteFramebuffers( static_cast< GLsizei >( m_fbos.size() ), m_fbos.data() );
		if( !m_textures.empty() )
			glDeleteTextures( static_cast< GLsizei >( m_textures.size() ), m_textures.data() );
		m_fbos.clear();
		m_textures.clear();
		m_framesPushed = 0;
		m_head = 0;
	}

	int ComputeDelayFrames()
	{
		auto value = [ this ]( const char* name, float fallback ) {
			auto param = GetParam( name );
			return param ? param->GetValue() : fallback;
		};

		const float delay = std::clamp( value( "Delay", 0.2f ), 0.0f, 1.0f );
		const int mode = static_cast< int >( std::lround( value( "Set Delay In", 0.0f ) ) );

		if( mode == 1 )
		{
			const float seconds = delay * value( "Max Seconds", 2.0f );
			return static_cast< int >( std::lround( seconds * 60.0f ) );
		}
		if( mode == 2 )
		{
			const float beats = delay * value( "Max Beats", 4.0f );
			const float bpm = this->bpm > 1.0f ? this->bpm : 120.0f;
			const float seconds = beats * 60.0f / bpm;
			return static_cast< int >( std::lround( seconds * 60.0f ) );
		}

		return static_cast< int >( std::lround( delay * value( "Max Frames", 30.0f ) ) );
	}

	std::vector< GLuint > m_fbos;
	std::vector< GLuint > m_textures;
	int m_historySize = 0;
	int m_width = 0;
	int m_height = 0;
	int m_head = 0;
	int m_framesPushed = 0;
	float m_resetTimer = 0.0f;
};

static CFFGLPluginInfo PluginInfo(
	PluginFactory< Delayer >,
	"DLY1",
	"Slice Delayer",
	2,
	1,
	1,
	0,
	FF_EFFECT,
	"Frame delay and feedback with slice masking",
	"Projeto Padrao" );
