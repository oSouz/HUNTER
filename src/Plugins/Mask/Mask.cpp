#include <FFGLSDK.h>

#include <SliceRuntime.h>

#include <cmath>
#include <cstdio>

using namespace ffglqs;

static const char _fragmentShaderCode[] = R"(
uniform vec2 maxUVDest;
uniform vec2 maxUVSrc;
uniform sampler2D sliceIdTex;
uniform sampler2D sliceMaskTex;
uniform float uSliceTarget;
uniform float uHasData;

void main()
{
	vec4 dest = texture( textureDest, i_uv_dest );
	vec4 src  = texture( textureSrc, i_uv_src );

	if( uHasData < 0.5 )
	{
		fragColor = mix( dest, src, Opacity );
		return;
	}

	vec2 uv    = clamp( i_uv_dest / maxUVDest, 0.0, 1.0 );
	vec2 mapUV = vec2( uv.x, 1.0 - uv.y );
	float mask = texture( sliceMaskTex, mapUV ).r;
	float idf  = texture( sliceIdTex, mapUV ).r;

	if( Invert > 0.5 )
		mask = 1.0 - mask;

	if( uSliceTarget > 0.5 && abs( idf - uSliceTarget ) > 0.5 )
		mask = 0.0;

	fragColor = mix( dest, src, mask * Opacity );
}
)";

class Mask : public Plugin
{
public:
	Mask() :
		Plugin( false )
	{
		SetMinInputs( 2 );
		SetMaxInputs( 2 );

		fragmentShaderCodeStart += R"(
			uniform sampler2D textureDest;
			uniform sampler2D textureSrc;
			in vec2 i_uv_dest;
			in vec2 i_uv_src;
		)";

		vertexShaderCode = R"(
			#version 410 core
			uniform vec2 maxUVDest;
			uniform vec2 maxUVSrc;

			layout( location = 0 ) in vec4 vPosition;
			layout( location = 1 ) in vec2 vUV;

			out vec2 i_uv_dest;
			out vec2 i_uv_src;

			void main()
			{
				gl_Position = vPosition;
				i_uv_dest = vUV * maxUVDest;
				i_uv_src = vUV * maxUVSrc;
			}
		)";

		SetFragmentShader( _fragmentShaderCode );
		AddParam( ParamRange::CreateInteger( "Slice", 0, { 0.0f, 64.0f } ) );
		AddParam( ParamRange::Create( "Opacity", 1.0f, { 0.0f, 1.0f } ) );
		AddParam( ParamOption::Create( "Invert", { { "Off", 0.0f }, { "On", 1.0f } }, 0 ) );

		FFGLLog::LogToHost( "Created Slice Mask mixer" );
	}

	FFResult Init() override
	{
		return m_runtime.Init() ? FF_SUCCESS : FF_FAIL;
	}

	void Update() override
	{
		m_runtime.Tick( timeNow, false );
		shader.Set( "uHasData", m_runtime.loaded() ? 1.0f : 0.0f );
	}

	FFResult Render( ProcessOpenGLStruct* inputTextures ) override
	{
		if( !inputTextures || inputTextures->numInputTextures < 2 ||
			inputTextures->inputTextures[ 0 ] == nullptr ||
			inputTextures->inputTextures[ 1 ] == nullptr )
			return FF_FAIL;

		chaser::TextureBinding bindings[ 4 ];

		GLint previousActive = 0;
		glGetIntegerv( GL_ACTIVE_TEXTURE, &previousActive );

		chaser::bindTexture( bindings[ 0 ], GL_TEXTURE0, inputTextures->inputTextures[ 0 ]->Handle );
		chaser::bindTexture( bindings[ 1 ], GL_TEXTURE1, inputTextures->inputTextures[ 1 ]->Handle );
		chaser::bindTexture( bindings[ 2 ], GL_TEXTURE2, m_runtime.idTexture() );
		chaser::bindTexture( bindings[ 3 ], GL_TEXTURE3, m_runtime.maskTexture() );

		shader.Set( "textureDest", 0 );
		shader.Set( "textureSrc", 1 );
		shader.Set( "sliceIdTex", 2 );
		shader.Set( "sliceMaskTex", 3 );

		const int target = GetParam( "Slice" ) ? static_cast< int >( std::lround( GetParam( "Slice" )->GetValue() ) ) : 0;
		shader.Set( "uSliceTarget", static_cast< float >( target ) );

		const FFGLTexCoords destCoords = GetMaxGLTexCoords( *inputTextures->inputTextures[ 0 ] );
		const FFGLTexCoords srcCoords  = GetMaxGLTexCoords( *inputTextures->inputTextures[ 1 ] );
		shader.Set( "maxUVDest", destCoords.s, destCoords.t );
		shader.Set( "maxUVSrc", srcCoords.s, srcCoords.t );
		shader.Set( "uHasData", m_runtime.loaded() ? 1.0f : 0.0f );

		quad.Draw();

		for( int i = 3; i >= 0; --i )
			chaser::restoreTexture( bindings[ i ] );
		glActiveTexture( previousActive );

		return FF_SUCCESS;
	}

	char* GetParameterDisplay( unsigned int index ) override
	{
		if( index < params.size() && params[ index ]->GetName() == "Slice" )
		{
			const int target = static_cast< int >( std::lround( params[ index ]->GetValue() ) );
			if( target <= 0 )
				return const_cast< char* >( "All" );

			const auto& data = m_runtime.data();
			if( m_runtime.loaded() && target <= static_cast< int >( data.slices.size() ) )
			{
				static char buffer[ 128 ] = {};
				const auto& slice = data.slices[ static_cast< size_t >( target - 1 ) ];
				std::snprintf( buffer, sizeof( buffer ), "%s",
							   slice.name.empty() ? slice.uniqueId.c_str() : slice.name.c_str() );
				return buffer;
			}
		}

		return Plugin::GetParameterDisplay( index );
	}

	void Clean() override
	{
		m_runtime.Clean();
	}

private:
	chaser::SliceRuntime m_runtime;
};

static CFFGLPluginInfo PluginInfo(
	PluginFactory< Mask >,
	"MSK1",
	"Slice Mask",
	2,
	1,
	1,
	0,
	FF_MIXER,
	"Slice-shaped mask mixer driven by Resolume Advanced Output",
	"Projeto Padrao" );
