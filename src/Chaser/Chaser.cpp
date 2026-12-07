#include "Chaser.h"

#include "ChaserXml.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace ffglqs;

static CFFGLPluginInfo PluginInfo(
	PluginFactory< Chaser >,                   // Create method
	"CHR1",                                    // Plugin unique ID (max 4 chars)
	"Slice Chaser",                            // Plugin name
	2,                                         // API major version
	1,                                         // API minor version
	1,                                         // Plugin major version
	0,                                         // Plugin minor version
	FF_EFFECT,                                 // Plugin type
	"Slice-based chaser driven by Resolume Advanced Output",
	"Projeto Padrao"                           // About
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
 * name, so Scaling, Outside, Sequence, Step, Echoes, Sustain and Release are
 * already declared. The extra uniforms below are plugin-specific.
 *
 * i_uv is already multiplied by maxUV. We normalize it back to 0..1 before
 * working in stage space.
 */
static const char _fragmentShaderCode[] = R"(
uniform vec2 maxUV;
uniform sampler2D sliceIdTex;
uniform sampler2D sliceMaskTex;
uniform sampler2D sliceGeomTex;
uniform sampler2D sliceOpacityTex;
uniform float uHasData;

vec4 outsideColor()
{
	return Outside < 0.5 ? vec4( 0.0, 0.0, 0.0, 1.0 ) : vec4( 0.0 );
}

void main()
{
	// No chaser.xml loaded: behave as an identity effect instead of going black.
	vec4 src = texture( inputTexture, i_uv );
	if( uHasData < 0.5 )
	{
		fragColor = src;
		return;
	}

	// Content space 0..1, then stage space with a top-left origin.
	vec2 uv    = clamp( i_uv / maxUV, 0.0, 1.0 );
	vec2 mapUV = vec2( uv.x, 1.0 - uv.y );

	float idf  = texture( sliceIdTex, mapUV ).r;
	float mask = texture( sliceMaskTex, mapUV ).r;
	int id     = int( floor( idf + 0.5 ) );

	if( id <= 0 || mask <= 0.001 )
	{
		fragColor = outsideColor();
		return;
	}

	vec4 geom = texelFetch( sliceGeomTex, ivec2( id - 1, 0 ), 0 );
	float op  = texelFetch( sliceOpacityTex, ivec2( id - 1, 0 ), 0 ).r;
	if( op <= 0.001 )
	{
		fragColor = outsideColor();
		return;
	}

	vec2 sampleUV = uv;

	if( Scaling > 0.5 && Scaling < 1.5 )
	{
		// Fill: cover the slice, keep the content aspect and crop the overflow.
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
		// Stretch: map the slice rectangle to the whole input.
		vec2 local = clamp( ( mapUV - geom.xy ) / max( geom.zw, vec2( 1e-5 ) ), 0.0, 1.0 );
		sampleUV = vec2( local.x, 1.0 - local.y );
	}
	// Scaling == Mask: leave sampleUV at uv, i.e. only cut a hole in place.

	vec4 color = texture( inputTexture, clamp( sampleUV, 0.0, 1.0 ) * maxUV );
	color *= op * mask;
	fragColor = color;
}
)";

namespace
{
void createTexture( GLuint& texture, GLint internalFormat, GLenum format, GLenum type, GLint filter )
{
	glGenTextures( 1, &texture );
	glBindTexture( GL_TEXTURE_2D, texture );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
	glTexImage2D( GL_TEXTURE_2D, 0, internalFormat, 1, 1, 0, format, type, nullptr );
}

bool pointInPolygon( float x, float y, const std::vector< chaser::Point >& polygon )
{
	bool inside = false;
	for( size_t i = 0, j = polygon.size() - 1; i < polygon.size(); j = i++ )
	{
		const auto& a = polygon[ i ];
		const auto& b = polygon[ j ];
		if( ( ( a.y > y ) != ( b.y > y ) ) &&
			( x < ( b.x - a.x ) * ( y - a.y ) / ( b.y - a.y ) + a.x ) )
		{
			inside = !inside;
		}
	}
	return inside;
}

void bounds( const std::vector< chaser::Point >& points, float& minX, float& minY, float& maxX, float& maxY )
{
	minX = maxX = points[ 0 ].x;
	minY = maxY = points[ 0 ].y;
	for( const auto& point : points )
	{
		minX = std::min( minX, point.x );
		maxX = std::max( maxX, point.x );
		minY = std::min( minY, point.y );
		maxY = std::max( maxY, point.y );
	}
}
}//End anonymous namespace

Chaser::Chaser() :
	ffglqs::Effect( false )
{
	SetFragmentShader( _fragmentShaderCode );

	AddParam( ParamRange::CreateInteger( "Sequence", 0, { 0.0f, 15.0f } ) );
	AddParam( ParamRange::Create( "Step", 0.0f, { 0.0f, 1.0f } ) );
	AddParam( ParamOption::Create(
		"Scaling",
		{
			{ "Mask",    0.0f },
			{ "Fill",    1.0f },
			{ "Stretch", 2.0f }
		},
		0 ) );
	AddParam( ParamRange::CreateInteger( "Echoes", 1, { 1.0f, 8.0f } ) );
	AddParam( ParamRange::Create( "Sustain", 0.2f, { 0.0f, 1.0f } ) );
	AddParam( ParamRange::Create( "Release", 0.8f, { 0.0f, 1.0f } ) );
	AddParam( ParamOption::Create(
		"Outside",
		{
			{ "Black",       0.0f },
			{ "Transparent", 1.0f }
		},
		0 ) );
	AddParam( ParamRange::CreateInteger( "Slice", 0, { 0.0f, 64.0f } ) );
	AddParam( ParamTrigger::Create( "Reload" ) );

	FFGLLog::LogToHost( "Created Slice Chaser effect" );
}

Chaser::~Chaser()
{
}

FFResult Chaser::Init()
{
	GLint previousTexture = 0;
	GLint previousAlignment = 4;
	glGetIntegerv( GL_TEXTURE_BINDING_2D, &previousTexture );
	glGetIntegerv( GL_UNPACK_ALIGNMENT, &previousAlignment );
	glPixelStorei( GL_UNPACK_ALIGNMENT, 1 );

	createTexture( m_idTex, GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST );
	createTexture( m_maskTex, GL_R8, GL_RED, GL_UNSIGNED_BYTE, GL_LINEAR );
	createTexture( m_geomTex, GL_RGBA32F, GL_RGBA, GL_FLOAT, GL_NEAREST );
	createTexture( m_opacityTex, GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST );

	glBindTexture( GL_TEXTURE_2D, previousTexture );
	glPixelStorei( GL_UNPACK_ALIGNMENT, previousAlignment );

	LoadXml( true );
	return FF_SUCCESS;
}

void Chaser::Clean()
{
	GLuint textures[ 4 ] = { m_idTex, m_maskTex, m_geomTex, m_opacityTex };
	glDeleteTextures( 4, textures );
	m_idTex = m_maskTex = m_geomTex = m_opacityTex = 0;
}

std::filesystem::path Chaser::CurrentXmlPath() const
{
	wchar_t buffer[ 32768 ] = {};
	DWORD length = GetEnvironmentVariableW( L"SLICECHASER_XML", buffer, 32768 );
	if( length > 0 && length < 32768 )
		return std::filesystem::path( buffer );

	length = GetEnvironmentVariableW( L"USERPROFILE", buffer, 32768 );
	if( length > 0 && length < 32768 )
		return std::filesystem::path( buffer ) / L"Documents" / L"SliceChaser" / L"chaser.xml";

	return L"chaser.xml";
}

void Chaser::LoadXml( bool force )
{
	const std::filesystem::path path = CurrentXmlPath();

	std::error_code ec;
	const bool exists = std::filesystem::exists( path, ec );
	const auto writeTime = exists ? std::filesystem::last_write_time( path, ec ) : std::filesystem::file_time_type{};

	if( !force && exists && path == m_loadedPath && writeTime == m_loadedWriteTime )
		return;

	m_loadedPath = path;
	m_loadedWriteTime = writeTime;

	if( !exists )
	{
		std::lock_guard< std::mutex > lock( m_dataMutex );
		m_loaded = false;
		m_lastError = "missing " + path.string();
		m_data = chaser::Data();
		m_sliceIndex.clear();
		m_opacity.clear();
		m_sliceCount = 0;
		return;
	}

	chaser::Data data;
	std::string error;
	if( !chaser::loadChaserXml( path, data, error ) )
	{
		// Keep the last good state while the file is being rewritten, but
		// retry on the next check instead of waiting for a new mtime.
		m_lastError = error;
		m_loadedPath.clear();
		return;
	}

	{
		std::lock_guard< std::mutex > lock( m_dataMutex );
		m_data = std::move( data );
		m_sliceIndex.clear();
		for( size_t i = 0; i < m_data.slices.size(); ++i )
			m_sliceIndex[ m_data.slices[ i ].uniqueId ] = static_cast< int >( i ) + 1;

		m_opacity.assign( m_data.slices.size(), 0.0f );
		m_sliceCount = static_cast< int >( m_data.slices.size() );
	}

	BuildTextures();
	m_loaded = true;
}

char* Chaser::GetParameterDisplay( unsigned int index )
{
	// The Sequence slider is more useful with the sequence name from the XML
	// than with its raw number.
	if( index == 0 )
	{
		std::lock_guard< std::mutex > lock( m_dataMutex );
		if( m_loaded && !m_data.sequences.empty() )
		{
			const auto param = GetParam( "Sequence" );
			int sequenceIndex = param ? static_cast< int >( std::lround( param->GetValue() ) ) : 0;
			sequenceIndex = std::clamp( sequenceIndex, 0, static_cast< int >( m_data.sequences.size() ) - 1 );

			static char buffer[ 128 ] = {};
			std::snprintf( buffer, sizeof( buffer ), "%s", m_data.sequences[ sequenceIndex ].name.c_str() );
			return buffer;
		}
	}

	if( index < params.size() && params[ index ]->GetName() == "Slice" )
	{
		std::lock_guard< std::mutex > lock( m_dataMutex );
		const auto param = GetParam( "Slice" );
		const int target = param ? static_cast< int >( std::lround( param->GetValue() ) ) : 0;
		if( target <= 0 )
			return const_cast< char* >( "All" );
		if( m_loaded && target <= static_cast< int >( m_data.slices.size() ) )
		{
			static char buffer[ 128 ] = {};
			const auto& slice = m_data.slices[ static_cast< size_t >( target - 1 ) ];
			std::snprintf( buffer, sizeof( buffer ), "%s",
						   slice.name.empty() ? slice.uniqueId.c_str() : slice.name.c_str() );
			return buffer;
		}
	}

	return ffglqs::Plugin::GetParameterDisplay( index );
}

void Chaser::BuildTextures()
{
	if( m_sliceCount <= 0 )
		return;

	const int sourceWidth = m_data.width > 0 ? m_data.width : 1920;
	const int sourceHeight = m_data.height > 0 ? m_data.height : 1080;
	const float scale = std::min( 1.0f, std::min( 2048.0f / sourceWidth, 2048.0f / sourceHeight ) );
	m_mapWidth = std::max( 1, static_cast< int >( std::lround( sourceWidth * scale ) ) );
	m_mapHeight = std::max( 1, static_cast< int >( std::lround( sourceHeight * scale ) ) );

	std::vector< float > ids( static_cast< size_t >( m_mapWidth ) * m_mapHeight, 0.0f );
	std::vector< unsigned char > mask( static_cast< size_t >( m_mapWidth ) * m_mapHeight, 0 );
	std::vector< float > geometry( static_cast< size_t >( m_sliceCount ) * 4, 0.0f );

	for( int index = 0; index < m_sliceCount; ++index )
	{
		const auto& slice = m_data.slices[ index ];
		const auto& polygon = slice.shape();
		if( polygon.size() < 3 )
			continue;

		// Geometry for Fill/Stretch is the slice's input rectangle, not the mask.
		const auto& rect = slice.inputRect.size() >= 3 ? slice.inputRect : polygon;
		float rectMinX, rectMinY, rectMaxX, rectMaxY;
		bounds( rect, rectMinX, rectMinY, rectMaxX, rectMaxY );

		geometry[ index * 4 + 0 ] = rectMinX;
		geometry[ index * 4 + 1 ] = rectMinY;
		geometry[ index * 4 + 2 ] = std::max( 1e-4f, rectMaxX - rectMinX );
		geometry[ index * 4 + 3 ] = std::max( 1e-4f, rectMaxY - rectMinY );

		float minX, minY, maxX, maxY;
		bounds( polygon, minX, minY, maxX, maxY );

		const int x0 = std::clamp( static_cast< int >( std::floor( minX * m_mapWidth ) ), 0, m_mapWidth - 1 );
		const int y0 = std::clamp( static_cast< int >( std::floor( minY * m_mapHeight ) ), 0, m_mapHeight - 1 );
		const int x1 = std::clamp( static_cast< int >( std::ceil( maxX * m_mapWidth ) ), 0, m_mapWidth );
		const int y1 = std::clamp( static_cast< int >( std::ceil( maxY * m_mapHeight ) ), 0, m_mapHeight );

		for( int y = y0; y < y1; ++y )
		{
			for( int x = x0; x < x1; ++x )
			{
				int coverage = 0;
				for( int sampleY = 0; sampleY < 2; ++sampleY )
				{
					for( int sampleX = 0; sampleX < 2; ++sampleX )
					{
						const float px = ( x + 0.25f + 0.5f * sampleX ) / m_mapWidth;
						const float py = ( y + 0.25f + 0.5f * sampleY ) / m_mapHeight;
						if( pointInPolygon( px, py, polygon ) )
							++coverage;
					}
				}

				if( coverage > 0 )
				{
					const size_t offset = static_cast< size_t >( y ) * m_mapWidth + x;
					ids[ offset ] = static_cast< float >( index + 1 );
					mask[ offset ] = static_cast< unsigned char >( coverage * 63.75f );
				}
			}
		}
	}

	GLint previousTexture = 0;
	GLint previousAlignment = 4;
	glGetIntegerv( GL_TEXTURE_BINDING_2D, &previousTexture );
	glGetIntegerv( GL_UNPACK_ALIGNMENT, &previousAlignment );
	glPixelStorei( GL_UNPACK_ALIGNMENT, 1 );

	glBindTexture( GL_TEXTURE_2D, m_idTex );
	glTexImage2D( GL_TEXTURE_2D, 0, GL_R32F, m_mapWidth, m_mapHeight, 0, GL_RED, GL_FLOAT, ids.data() );

	glBindTexture( GL_TEXTURE_2D, m_maskTex );
	glTexImage2D( GL_TEXTURE_2D, 0, GL_R8, m_mapWidth, m_mapHeight, 0, GL_RED, GL_UNSIGNED_BYTE, mask.data() );

	glBindTexture( GL_TEXTURE_2D, m_geomTex );
	glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA32F, m_sliceCount, 1, 0, GL_RGBA, GL_FLOAT, geometry.data() );

	glBindTexture( GL_TEXTURE_2D, m_opacityTex );
	glTexImage2D( GL_TEXTURE_2D, 0, GL_R32F, m_sliceCount, 1, 0, GL_RED, GL_FLOAT, m_opacity.data() );

	glBindTexture( GL_TEXTURE_2D, previousTexture );
	glPixelStorei( GL_UNPACK_ALIGNMENT, previousAlignment );
}

void Chaser::ComputeOpacity()
{
	std::fill( m_opacity.begin(), m_opacity.end(), 0.0f );
	if( !m_loaded || m_data.sequences.empty() || m_opacity.empty() )
		return;

	auto value = [ this ]( const char* name, float fallback ) {
		const auto param = GetParam( name );
		return param ? param->GetValue() : fallback;
	};

	int sequenceIndex = static_cast< int >( std::lround( value( "Sequence", 0.0f ) ) );
	sequenceIndex = std::clamp( sequenceIndex, 0, static_cast< int >( m_data.sequences.size() ) - 1 );
	const auto& sequence = m_data.sequences[ sequenceIndex ];
	const int stepCount = static_cast< int >( sequence.steps.size() );
	if( stepCount == 0 )
		return;

	const float step = std::clamp( value( "Step", 0.0f ), 0.0f, 0.999999f );
	const int echoes = std::clamp( static_cast< int >( std::lround( value( "Echoes", 1.0f ) ) ), 1, 8 );
	const float sustain = std::clamp( value( "Sustain", 0.2f ), 0.0f, 1.0f );
	float release = std::clamp( value( "Release", 0.8f ), 0.0f, 1.0f );
	if( sustain + release > 1.0f )
		release = 1.0f - sustain;

	const float position = step * stepCount;
	const int current = static_cast< int >( std::floor( position ) );
	const float fraction = position - current;

	for( int echo = 0; echo < echoes; ++echo )
	{
		const float t = ( echo + fraction ) / echoes;

		float opacity = 0.0f;
		if( t <= sustain )
			opacity = 1.0f;
		else if( release > 0.0f && t < sustain + release )
			opacity = 1.0f - ( t - sustain ) / release;

		if( opacity <= 0.0f )
			continue;

		int stepIndex = ( current - echo ) % stepCount;
		if( stepIndex < 0 )
			stepIndex += stepCount;

		for( const auto& id : sequence.steps[ stepIndex ].sliceIds )
		{
			const auto found = m_sliceIndex.find( id );
			if( found == m_sliceIndex.end() )
				continue;

			const int index = found->second - 1;
			if( index >= 0 && index < static_cast< int >( m_opacity.size() ) )
				m_opacity[ index ] = std::max( m_opacity[ index ], opacity );
		}
	}

	const int target = static_cast< int >( std::lround( value( "Slice", 0.0f ) ) );
	if( target > 0 )
	{
		for( int i = 0; i < static_cast< int >( m_opacity.size() ); ++i )
			if( i != target - 1 )
				m_opacity[ static_cast< size_t >( i ) ] = 0.0f;
	}
}

void Chaser::UploadOpacity()
{
	if( m_opacity.empty() || m_opacityTex == 0 )
		return;

	GLint previousActive = 0;
	glGetIntegerv( GL_ACTIVE_TEXTURE, &previousActive );
	glActiveTexture( GL_TEXTURE4 );

	GLint previousTexture = 0;
	glGetIntegerv( GL_TEXTURE_BINDING_2D, &previousTexture );
	glBindTexture( GL_TEXTURE_2D, m_opacityTex );
	glTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, m_sliceCount, 1, GL_RED, GL_FLOAT, m_opacity.data() );
	glBindTexture( GL_TEXTURE_2D, previousTexture );

	glActiveTexture( previousActive );
}

void Chaser::Update()
{
	bool reload = m_forceReload;
	const auto trigger = GetParam( "Reload" );
	if( trigger && trigger->GetValue() > 0.5f )
		reload = true;

	if( reload )
	{
		m_forceReload = false;
		LoadXml( true );
	}
	else if( timeNow - m_lastCheck > 1.0f )
	{
		m_lastCheck = timeNow;
		LoadXml( false );
	}

	if( !m_loaded )
	{
		shader.Set( "uHasData", 0.0f );
		return;
	}

	ComputeOpacity();
	UploadOpacity();
	shader.Set( "uHasData", 1.0f );
}

FFResult Chaser::Render( ProcessOpenGLStruct* inputTextures )
{
	if( !inputTextures || inputTextures->numInputTextures < 1 || inputTextures->inputTextures[ 0 ] == nullptr )
		return FF_FAIL;

	struct Binding
	{
		GLenum unit;
		GLuint texture;
		GLint previous;
	};

	Binding bindings[ 5 ] = {
		{ GL_TEXTURE0, inputTextures->inputTextures[ 0 ]->Handle, 0 },
		{ GL_TEXTURE1, m_idTex, 0 },
		{ GL_TEXTURE2, m_maskTex, 0 },
		{ GL_TEXTURE3, m_geomTex, 0 },
		{ GL_TEXTURE4, m_opacityTex, 0 },
	};

	GLint previousActive = 0;
	glGetIntegerv( GL_ACTIVE_TEXTURE, &previousActive );

	for( auto& binding : bindings )
	{
		glActiveTexture( binding.unit );
		glGetIntegerv( GL_TEXTURE_BINDING_2D, &binding.previous );
		glBindTexture( GL_TEXTURE_2D, binding.texture );
	}

	shader.Set( "inputTexture", 0 );
	shader.Set( "sliceIdTex", 1 );
	shader.Set( "sliceMaskTex", 2 );
	shader.Set( "sliceGeomTex", 3 );
	shader.Set( "sliceOpacityTex", 4 );
	shader.Set( "uHasData", m_loaded ? 1.0f : 0.0f );

	const FFGLTexCoords maxCoords = GetMaxGLTexCoords( *inputTextures->inputTextures[ 0 ] );
	shader.Set( "maxUV", maxCoords.s, maxCoords.t );

	quad.Draw();

	for( auto& binding : bindings )
	{
		glActiveTexture( binding.unit );
		glBindTexture( GL_TEXTURE_2D, binding.previous );
	}
	glActiveTexture( previousActive );

	return FF_SUCCESS;
}
