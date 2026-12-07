#include "ChaserBuild.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <map>
#include <random>
#include <sstream>

namespace chaser
{
namespace
{
struct SliceInfo
{
	int index = 0;
	float cx = 0.0f;
	float cy = 0.0f;
	float width = 0.0f;
	float height = 0.0f;
};

struct Group
{
	float key = 0.0f;
	std::vector< SliceInfo > slices;
};

float median( std::vector< float > values )
{
	if( values.empty() )
		return 0.02f;

	std::sort( values.begin(), values.end() );
	return values[ values.size() / 2 ];
}

std::vector< SliceInfo > makeSliceInfos( const Data& data )
{
	std::vector< SliceInfo > infos;
	for( size_t i = 0; i < data.slices.size(); ++i )
	{
		const auto& rect = data.slices[ i ].inputRect;
		if( rect.size() < 3 )
			continue;

		float minX = rect[ 0 ].x;
		float maxX = rect[ 0 ].x;
		float minY = rect[ 0 ].y;
		float maxY = rect[ 0 ].y;
		for( const auto& point : rect )
		{
			minX = std::min( minX, point.x );
			maxX = std::max( maxX, point.x );
			minY = std::min( minY, point.y );
			maxY = std::max( maxY, point.y );
		}

		SliceInfo info;
		info.index = static_cast< int >( i );
		info.cx = ( minX + maxX ) * 0.5f;
		info.cy = ( minY + maxY ) * 0.5f;
		info.width = maxX - minX;
		info.height = maxY - minY;
		infos.push_back( info );
	}
	return infos;
}

std::vector< Group > groupByKey( const std::vector< SliceInfo >& infos, bool byRow, float tolerance )
{
	std::vector< SliceInfo > sorted = infos;
	std::sort( sorted.begin(), sorted.end(), [ byRow ]( const SliceInfo& a, const SliceInfo& b ) {
		return byRow ? a.cy < b.cy : a.cx < b.cx;
	} );

	std::vector< Group > groups;
	for( const auto& info : sorted )
	{
		const float key = byRow ? info.cy : info.cx;
		if( groups.empty() || key - groups.back().key >= tolerance )
		{
			Group group;
			group.key = key;
			groups.push_back( group );
		}
		groups.back().slices.push_back( info );
	}
	return groups;
}

std::vector< Group > groupByGrid( const std::vector< SliceInfo >& infos, int rows, int columns, bool byRow )
{
	std::map< int, std::vector< SliceInfo > > cells;
	for( const auto& info : infos )
	{
		const int row = std::clamp( static_cast< int >( info.cy * rows ), 0, rows - 1 );
		const int column = std::clamp( static_cast< int >( info.cx * columns ), 0, columns - 1 );
		const int cell = byRow ? row : column;
		cells[ cell ].push_back( info );
	}

	std::vector< Group > groups;
	for( auto& entry : cells )
	{
		Group group;
		group.key = static_cast< float >( entry.first );
		group.slices = std::move( entry.second );
		groups.push_back( std::move( group ) );
	}
	return groups;
}

void sortGroup( Group& group, bool byX )
{
	std::sort( group.slices.begin(), group.slices.end(), [ byX ]( const SliceInfo& a, const SliceInfo& b ) {
		return byX ? a.cx < b.cx : a.cy < b.cy;
	} );
}

std::string trim( const std::string& value )
{
	const size_t first = value.find_first_not_of( " \t\r\n" );
	if( first == std::string::npos )
		return {};
	const size_t last = value.find_last_not_of( " \t\r\n" );
	return value.substr( first, last - first + 1 );
}

std::string lower( std::string value )
{
	for( auto& c : value )
		c = static_cast< char >( std::tolower( static_cast< unsigned char >( c ) ) );
	return value;
}

int resolveSliceToken( const Data& data, const std::string& token )
{
	for( size_t i = 0; i < data.slices.size(); ++i )
		if( data.slices[ i ].uniqueId == token )
			return static_cast< int >( i );

	const std::string wanted = lower( token );
	for( size_t i = 0; i < data.slices.size(); ++i )
		if( lower( data.slices[ i ].name ) == wanted )
			return static_cast< int >( i );

	return -1;
}

Sequence buildManualSequence( const Data& data, const std::filesystem::path& manualFile,
							  std::vector< std::string >& warnings )
{
	Sequence sequence;
	sequence.name = "Manual";

	if( manualFile.empty() )
	{
		warnings.push_back( "Modo Manual selecionado, mas nenhum arquivo .txt foi escolhido." );
		return sequence;
	}

	std::ifstream file( manualFile );
	if( !file )
	{
		warnings.push_back( "Nao foi possivel abrir " + manualFile.u8string() );
		return sequence;
	}

	std::string line;
	while( std::getline( file, line ) )
	{
		const std::string trimmed = trim( line );
		if( !trimmed.empty() && trimmed[ 0 ] == '#' )
			continue;

		Step step;
		std::stringstream stream( trimmed );
		std::string token;
		while( std::getline( stream, token, ',' ) )
		{
			const std::string cleaned = trim( token );
			if( cleaned.empty() )
				continue;

			const int index = resolveSliceToken( data, cleaned );
			if( index < 0 )
			{
				warnings.push_back( "Slice desconhecido em " + manualFile.u8string() + ": '" + cleaned + "'" );
				continue;
			}
			step.sliceIds.push_back( data.slices[ index ].uniqueId );
		}
		sequence.steps.push_back( std::move( step ) );
	}

	return sequence;
}

}//End anonymous namespace

std::string modeDisplayName( const std::string& mode )
{
	if( mode == "rows" )
		return "Rows";
	if( mode == "cols" )
		return "Cols";
	if( mode == "diag" )
		return "Diag";
	if( mode == "mirror" )
		return "Mirror";
	if( mode == "shuffle" )
		return "Shuffle";
	if( mode == "fill" )
		return "Fill";
	if( mode == "manual" )
		return "Manual";
	if( mode == "custom" )
		return "Custom";
	return mode;
}

Sequence buildSequence( const Data& data, const std::string& mode, const BuildOptions& options,
						std::vector< std::string >& warnings )
{
	Sequence sequence;
	sequence.name = modeDisplayName( mode );

	if( mode == "manual" )
		return buildManualSequence( data, options.manual, warnings );

	if( mode == "custom" )
	{
		for( const auto& chosen : options.customSteps )
		{
			Step step;
			for( const auto& token : chosen )
			{
				const int index = resolveSliceToken( data, token );
				if( index < 0 )
				{
					warnings.push_back( "Slice desconhecido na sequencia Custom: '" + token + "'" );
					continue;
				}
				step.sliceIds.push_back( data.slices[ index ].uniqueId );
			}
			sequence.steps.push_back( std::move( step ) );
		}

		if( options.customSteps.empty() )
			warnings.push_back( "Modo Custom selecionado, mas nenhum slice foi escolhido." );
		return sequence;
	}

	const auto infos = makeSliceInfos( data );
	if( infos.empty() )
		return sequence;

	std::vector< float > widths;
	std::vector< float > heights;
	for( const auto& info : infos )
	{
		widths.push_back( info.width );
		heights.push_back( info.height );
	}
	const float toleranceX = 0.5f * median( widths );
	const float toleranceY = 0.5f * median( heights );

	if( mode == "fill" )
	{
		Group group;
		group.slices = infos;
		sortGroup( group, false );
		Step step;
		for( const auto& info : group.slices )
			step.sliceIds.push_back( data.slices[ info.index ].uniqueId );
		sequence.steps.push_back( std::move( step ) );
		return sequence;
	}

	if( mode == "shuffle" )
	{
		std::vector< SliceInfo > shuffled = infos;
		std::mt19937 random( 12345 );
		std::shuffle( shuffled.begin(), shuffled.end(), random );
		for( const auto& info : shuffled )
		{
			Step step;
			step.sliceIds.push_back( data.slices[ info.index ].uniqueId );
			sequence.steps.push_back( std::move( step ) );
		}
		return sequence;
	}

	std::vector< Group > groups;
	if( mode == "rows" || mode == "mirror" )
	{
		groups = ( options.gridRows > 0 && options.gridCols > 0 )
			? groupByGrid( infos, options.gridRows, options.gridCols, true )
			: groupByKey( infos, true, toleranceY );
		for( size_t i = 0; i < groups.size(); ++i )
			sortGroup( groups[ i ], true );
	}
	else if( mode == "cols" )
	{
		groups = ( options.gridRows > 0 && options.gridCols > 0 )
			? groupByGrid( infos, options.gridRows, options.gridCols, false )
			: groupByKey( infos, false, toleranceX );
		for( auto& group : groups )
			sortGroup( group, false );
	}
	else if( mode == "diag" )
	{
		std::vector< SliceInfo > sorted = infos;
		std::sort( sorted.begin(), sorted.end(), []( const SliceInfo& a, const SliceInfo& b ) {
			return a.cx + a.cy < b.cx + b.cy;
		} );

		const float tolerance = 0.5f * ( median( widths ) + median( heights ) );
		for( const auto& info : sorted )
		{
			const float key = info.cx + info.cy;
			if( groups.empty() || key - groups.back().key >= tolerance )
			{
				Group group;
				group.key = key;
				groups.push_back( group );
			}
			groups.back().slices.push_back( info );
		}
		for( auto& group : groups )
			sortGroup( group, true );
	}
	else
	{
		warnings.push_back( "Modo desconhecido '" + mode + "', usando Rows." );
		groups = groupByKey( infos, true, toleranceY );
		for( auto& group : groups )
			sortGroup( group, true );
	}

	for( size_t i = 0; i < groups.size(); ++i )
	{
		if( mode == "mirror" && ( i % 2 ) == 1 )
			std::reverse( groups[ i ].slices.begin(), groups[ i ].slices.end() );

		Step step;
		for( const auto& info : groups[ i ].slices )
			step.sliceIds.push_back( data.slices[ info.index ].uniqueId );
		sequence.steps.push_back( std::move( step ) );
	}

	return sequence;
}

BuildResult buildChaser( const Data& source, const BuildOptions& options )
{
	BuildResult result;
	result.data = source;

	if( options.width > 0 )
		result.data.width = options.width;
	if( options.height > 0 )
		result.data.height = options.height;

	if( options.flipY )
	{
		for( auto& slice : result.data.slices )
		{
			for( auto& point : slice.inputRect )
				point.y = 1.0f - point.y;
			for( auto& point : slice.mask )
				point.y = 1.0f - point.y;
		}
	}
	result.data.flipY = false;

	if( result.data.slices.empty() )
		result.warnings.push_back( "Nenhum slice encontrado no Advanced Output." );

	if( options.allModes )
	{
		for( const char* mode : { "rows", "cols", "diag", "mirror", "shuffle", "fill" } )
			result.data.sequences.push_back( buildSequence( result.data, mode, options, result.warnings ) );
	}
	else
	{
		result.data.sequences.push_back( buildSequence( result.data, options.mode, options, result.warnings ) );
	}

	result.ok = true;
	return result;
}

}//End namespace chaser
