#include "SliceRuntime.h"

#include "ChaserXml.h"

#include <algorithm>
#include <cmath>

namespace chaser
{
namespace
{
bool pointInPolygon( float x, float y, const std::vector< Point >& polygon )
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

void bounds( const std::vector< Point >& points, float& minX, float& minY, float& maxX, float& maxY )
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

float envelopeValue( int shape, float x )
{
	x = std::clamp( x, 0.0f, 1.0f );
	switch( shape )
	{
	case 1:
		return std::sin( x * 1.57079632679f );
	case 2:
		return x * x;
	case 3:
		return x * x * ( 3.0f - 2.0f * x );
	case 4:
		return 1.0f - std::abs( 2.0f * x - 1.0f );
	default:
		return x;
	}
}

void bindTexture( TextureBinding& binding, GLenum unit, GLuint texture )
{
	binding.unit = unit;
	binding.texture = texture;
	glActiveTexture( unit );
	glGetIntegerv( GL_TEXTURE_BINDING_2D, &binding.previous );
	glBindTexture( GL_TEXTURE_2D, texture );
}

void restoreTexture( const TextureBinding& binding )
{
	glActiveTexture( binding.unit );
	glBindTexture( GL_TEXTURE_2D, binding.previous );
}

void ensureTexture( GLuint& texture, int width, int height, GLint internalFormat,
					GLenum format, GLenum type, GLint filter, const void* data )
{
	if( width < 1 )
		width = 1;
	if( height < 1 )
		height = 1;

	if( texture == 0 )
		glGenTextures( 1, &texture );

	GLint previousTexture = 0;
	GLint previousAlignment = 4;
	glGetIntegerv( GL_TEXTURE_BINDING_2D, &previousTexture );
	glGetIntegerv( GL_UNPACK_ALIGNMENT, &previousAlignment );
	glPixelStorei( GL_UNPACK_ALIGNMENT, 1 );

	glBindTexture( GL_TEXTURE_2D, texture );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
	glTexImage2D( GL_TEXTURE_2D, 0, internalFormat, width, height, 0, format, type, data );

	glBindTexture( GL_TEXTURE_2D, previousTexture );
	glPixelStorei( GL_UNPACK_ALIGNMENT, previousAlignment );
}

std::filesystem::path currentXmlPath()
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

SliceRuntime::~SliceRuntime()
{
	// GL resources are released by Clean() while the plugin's context is alive.
}

bool SliceRuntime::Init()
{
	ensureTexture( m_idTex, 1, 1, GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST, nullptr );
	ensureTexture( m_maskTex, 1, 1, GL_R8, GL_RED, GL_UNSIGNED_BYTE, GL_NEAREST, nullptr );
	ensureTexture( m_geomTex, 1, 1, GL_RGBA32F, GL_RGBA, GL_FLOAT, GL_NEAREST, nullptr );
	ensureTexture( m_opacityTex, 1, 1, GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST, nullptr );

	LoadXml( true );
	return true;
}

void SliceRuntime::Clean()
{
	GLuint textures[ 4 ] = { m_idTex, m_maskTex, m_geomTex, m_opacityTex };
	glDeleteTextures( 4, textures );
	m_idTex = m_maskTex = m_geomTex = m_opacityTex = 0;
	m_loaded = false;
	m_sliceCount = 0;
	m_opacity.clear();
	m_sliceIndex.clear();
	m_data = Data();
}

void SliceRuntime::Tick( float now, bool forceReload )
{
	if( forceReload )
	{
		m_lastCheck = now;
		LoadXml( true );
		return;
	}

	if( now - m_lastCheck > 1.0f )
	{
		m_lastCheck = now;
		LoadXml( false );
	}
}

void SliceRuntime::LoadXml( bool force )
{
	const std::filesystem::path path = currentXmlPath();

	std::error_code ec;
	const bool exists = std::filesystem::exists( path, ec );
	const auto writeTime = exists ? std::filesystem::last_write_time( path, ec )
								  : std::filesystem::file_time_type{};

	if( !force && exists && path == m_loadedPath && writeTime == m_loadedWriteTime )
		return;

	m_loadedPath = path;
	m_loadedWriteTime = writeTime;

	if( !exists )
	{
		m_loaded = false;
		m_data = Data();
		m_sliceIndex.clear();
		m_opacity.clear();
		m_sliceCount = 0;
		return;
	}

	Data data;
	std::string error;
	if( !loadChaserXml( path, data, error ) )
	{
		// Keep the last good state while the generator rewrites the file.
		m_loadedPath.clear();
		return;
	}

	m_data = std::move( data );
	m_sliceIndex.clear();
	for( size_t i = 0; i < m_data.slices.size(); ++i )
		m_sliceIndex[ m_data.slices[ i ].uniqueId ] = static_cast< int >( i ) + 1;

	m_sliceCount = static_cast< int >( m_data.slices.size() );
	m_opacity.assign( m_sliceCount, 0.0f );

	BuildTextures();
	m_loaded = true;
}

void SliceRuntime::BuildTextures()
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

	ensureTexture( m_idTex, m_mapWidth, m_mapHeight, GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST, ids.data() );
	ensureTexture( m_maskTex, m_mapWidth, m_mapHeight, GL_R8, GL_RED, GL_UNSIGNED_BYTE, GL_LINEAR, mask.data() );
	ensureTexture( m_geomTex, m_sliceCount, 1, GL_RGBA32F, GL_RGBA, GL_FLOAT, GL_NEAREST, geometry.data() );
	ensureTexture( m_opacityTex, m_sliceCount, 1, GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST, m_opacity.data() );
}

void SliceRuntime::ClearOpacity()
{
	std::fill( m_opacity.begin(), m_opacity.end(), 0.0f );
}

void SliceRuntime::SetAllOpacity( float value )
{
	std::fill( m_opacity.begin(), m_opacity.end(), value );
}

void SliceRuntime::SetSliceOpacity( int index, float value )
{
	if( index >= 0 && index < static_cast< int >( m_opacity.size() ) )
		m_opacity[ index ] = value;
}

void SliceRuntime::AddStepOpacity( int sequenceIndex, int stepIndex, float value )
{
	if( m_data.sequences.empty() )
		return;

	sequenceIndex = std::clamp( sequenceIndex, 0, static_cast< int >( m_data.sequences.size() ) - 1 );
	const auto& sequence = m_data.sequences[ sequenceIndex ];
	const int stepCount = static_cast< int >( sequence.steps.size() );
	if( stepCount == 0 )
		return;

	stepIndex %= stepCount;
	if( stepIndex < 0 )
		stepIndex += stepCount;

	for( const auto& id : sequence.steps[ stepIndex ].sliceIds )
	{
		const auto found = m_sliceIndex.find( id );
		if( found == m_sliceIndex.end() )
			continue;

		const int index = found->second - 1;
		if( index >= 0 && index < static_cast< int >( m_opacity.size() ) )
			m_opacity[ index ] = std::max( m_opacity[ index ], value );
	}
}

void SliceRuntime::ComputeSequence( int sequenceIndex, float step, float echoes, int envelope )
{
	ClearOpacity();
	if( !m_loaded || m_data.sequences.empty() || m_opacity.empty() )
		return;

	sequenceIndex = std::clamp( sequenceIndex, 0, static_cast< int >( m_data.sequences.size() ) - 1 );
	const auto& sequence = m_data.sequences[ sequenceIndex ];
	const int stepCount = static_cast< int >( sequence.steps.size() );
	if( stepCount == 0 )
		return;

	step = std::clamp( step, 0.0f, 0.999999f );
	const float position = step * stepCount;
	const int current = static_cast< int >( std::floor( position ) );
	const float fraction = position - current;

	const int echoCount = 1 + static_cast< int >( std::lround( std::clamp( echoes, 0.0f, 1.0f ) * 7.0f ) );

	for( int echo = 0; echo < echoCount; ++echo )
	{
		float opacity = 1.0f;
		if( echo > 0 )
			opacity = std::max( 0.0f, 1.0f - static_cast< float >( echo ) / static_cast< float >( echoCount ) );
		if( echo == echoCount - 1 && echoCount > 1 )
			opacity *= ( 1.0f - fraction );

		opacity = envelopeValue( envelope, opacity );
		if( opacity > 0.0f )
			AddStepOpacity( sequenceIndex, current - echo, opacity );
	}
}

void SliceRuntime::UploadOpacity()
{
	if( m_opacityTex == 0 || m_sliceCount <= 0 )
		return;
	if( static_cast< int >( m_opacity.size() ) < m_sliceCount )
		m_opacity.resize( m_sliceCount, 0.0f );

	ensureTexture( m_opacityTex, m_sliceCount, 1, GL_R32F, GL_RED, GL_FLOAT, GL_NEAREST, m_opacity.data() );
}

}//End namespace chaser
