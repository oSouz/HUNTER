// ChaserGen - turns a Resolume Advanced Output setup into a Slice Chaser
// chaser.xml file.
//
// Usage:
//   ChaserGen.exe --input <AdvancedOutput.xml> --out <chaser.xml> --mode rows
//   ChaserGen.exe --all-modes
//   ChaserGen.exe --selftest tests\chaser-fixtures

#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "ArenaXml.h"
#include "ChaserData.h"
#include "ChaserXml.h"

namespace
{
struct Options
{
	std::filesystem::path input;
	std::filesystem::path output;
	std::filesystem::path manual;
	std::filesystem::path fixtures = "tests\\chaser-fixtures";
	std::string mode = "rows";
	bool allModes = false;
	bool flipY = false;
	bool debug = false;
	bool selftest = false;
	int gridRows = 0;
	int gridCols = 0;
	int width = 0;
	int height = 0;
};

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

std::string narrow( const std::wstring& value )
{
	if( value.empty() )
		return {};

	const int size = WideCharToMultiByte( CP_UTF8, 0, value.c_str(), static_cast< int >( value.size() ), nullptr, 0, nullptr, nullptr );
	std::string result( static_cast< size_t >( size ), '\0' );
	WideCharToMultiByte( CP_UTF8, 0, value.c_str(), static_cast< int >( value.size() ), result.data(), size, nullptr, nullptr );
	return result;
}

void printUsage()
{
	std::wcout << L"ChaserGen - gera chaser.xml a partir do Advanced Output do Resolume\n\n"
			   << L"Uso:\n"
			   << L"  ChaserGen --input <AdvancedOutput.xml> --out <chaser.xml> [opcoes]\n"
			   << L"  ChaserGen --all-modes [opcoes]\n"
			   << L"  ChaserGen --selftest [pasta-de-fixtures]\n\n"
			   << L"Opcoes:\n"
			   << L"  --input, -i <arquivo>   AdvancedOutput.xml ou preset\n"
			   << L"  --out, -o <arquivo>     saida (padrao: Documents\\SliceChaser\\chaser.xml)\n"
			   << L"  --mode, -m <modo>       rows | cols | diag | mirror | shuffle | fill | manual\n"
			   << L"  --all-modes             gera rows, cols, diag, mirror, shuffle e fill\n"
			   << L"  --manual <arquivo>      um passo por linha; ids ou nomes separados por virgula\n"
			   << L"  --grid <linhas>x<colunas> forca a grade usada por rows/cols\n"
			   << L"  --width <px> --height <px>  sobrescreve o tamanho da composicao\n"
			   << L"  --flipY                 inverte o eixo Y da origem\n"
			   << L"  --debug                 lista slices e passos gerados\n"
			   << L"  --help, -h              mostra esta ajuda\n";
}

bool parseGrid( const std::string& value, int& rows, int& columns )
{
	const size_t separator = value.find( 'x' );
	if( separator == std::string::npos )
		return false;

	try
	{
		rows = std::stoi( value.substr( 0, separator ) );
		columns = std::stoi( value.substr( separator + 1 ) );
	}
	catch( ... )
	{
		return false;
	}

	return rows > 0 && columns > 0;
}

float median( std::vector< float > values )
{
	if( values.empty() )
		return 0.02f;

	std::sort( values.begin(), values.end() );
	return values[ values.size() / 2 ];
}

std::vector< SliceInfo > makeSliceInfos( const chaser::Data& data )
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

std::string sequenceName( const std::string& mode )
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
	return mode;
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

int resolveSliceToken( const chaser::Data& data, const std::string& token )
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

chaser::Sequence buildManualSequence( const chaser::Data& data, const std::filesystem::path& manualFile )
{
	chaser::Sequence sequence;
	sequence.name = "Manual";

	std::ifstream file( manualFile );
	if( !file )
	{
		std::cerr << "Aviso: nao foi possivel abrir " << manualFile.string() << "\n";
		return sequence;
	}

	std::string line;
	while( std::getline( file, line ) )
	{
		const std::string trimmed = trim( line );
		if( !trimmed.empty() && trimmed[ 0 ] == '#' )
			continue;

		chaser::Step step;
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
				std::cerr << "Aviso: slice desconhecido '" << cleaned << "'\n";
				continue;
			}
			step.sliceIds.push_back( data.slices[ index ].uniqueId );
		}
		sequence.steps.push_back( std::move( step ) );
	}

	return sequence;
}

chaser::Sequence buildSequence( const chaser::Data& data, const std::string& mode, const Options& options )
{
	chaser::Sequence sequence;
	sequence.name = sequenceName( mode );

	if( mode == "manual" )
		return buildManualSequence( data, options.manual );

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
		chaser::Step step;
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
			chaser::Step step;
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
		std::cerr << "Aviso: modo desconhecido '" << mode << "', usando rows\n";
		groups = groupByKey( infos, true, toleranceY );
		for( auto& group : groups )
			sortGroup( group, true );
	}

	for( size_t i = 0; i < groups.size(); ++i )
	{
		if( mode == "mirror" && ( i % 2 ) == 1 )
			std::reverse( groups[ i ].slices.begin(), groups[ i ].slices.end() );

		chaser::Step step;
		for( const auto& info : groups[ i ].slices )
			step.sliceIds.push_back( data.slices[ info.index ].uniqueId );
		sequence.steps.push_back( std::move( step ) );
	}

	return sequence;
}

void printDebug( const chaser::Data& data )
{
	std::cout << "Slices: " << data.slices.size() << "\n";
	for( const auto& slice : data.slices )
	{
		float minX = slice.inputRect[ 0 ].x;
		float maxX = slice.inputRect[ 0 ].x;
		float minY = slice.inputRect[ 0 ].y;
		float maxY = slice.inputRect[ 0 ].y;
		for( const auto& point : slice.inputRect )
		{
			minX = std::min( minX, point.x );
			maxX = std::max( maxX, point.x );
			minY = std::min( minY, point.y );
			maxY = std::max( maxY, point.y );
		}
		std::printf( "  [%s] %-20s screen=%-14s rect=(%.3f,%.3f)-(%.3f,%.3f) mask=%zu\n",
					 slice.uniqueId.c_str(), slice.name.c_str(), slice.screen.c_str(),
					 minX, minY, maxX, maxY, slice.mask.size() );
	}

	std::cout << "Sequences: " << data.sequences.size() << "\n";
	for( const auto& sequence : data.sequences )
	{
		std::cout << "  " << sequence.name << ": " << sequence.steps.size() << " steps\n";
		for( size_t i = 0; i < sequence.steps.size(); ++i )
		{
			std::cout << "    " << i << ":";
			for( const auto& id : sequence.steps[ i ].sliceIds )
				std::cout << " " << id;
			std::cout << "\n";
		}
	}
}

int runSelfTest( const std::filesystem::path& fixtures )
{
	int failures = 0;
	auto check = [ &failures ]( bool condition, const char* label ) {
		std::printf( "%-42s %s\n", label, condition ? "PASS" : "FAIL" );
		if( !condition )
			++failures;
	};

	chaser::Data arena;
	std::string error;
	const bool arenaOk = chaser::loadArenaXml( fixtures / "advancedoutput-2x2.xml", arena, error );
	check( arenaOk, "parse advancedoutput-2x2.xml" );
	if( !arenaOk )
	{
		std::printf( "  erro: %s\n", error.c_str() );
		return 1;
	}

	check( arena.slices.size() == 4, "arena slices == 4" );

	Options options;
	options.gridRows = 0;
	options.gridCols = 0;

	const auto rows = buildSequence( arena, "rows", options );
	check( rows.steps.size() == 2 && rows.steps[ 0 ].sliceIds.size() == 2, "rows == 2 steps of 2" );

	const auto cols = buildSequence( arena, "cols", options );
	check( cols.steps.size() == 2 && cols.steps[ 0 ].sliceIds.size() == 2, "cols == 2 steps of 2" );

	const auto diag = buildSequence( arena, "diag", options );
	check( diag.steps.size() == 3, "diag == 3 steps" );

	const auto fill = buildSequence( arena, "fill", options );
	check( fill.steps.size() == 1 && fill.steps[ 0 ].sliceIds.size() == 4, "fill == 1 step of 4" );

	const auto mirror = buildSequence( arena, "mirror", options );
	check( mirror.steps.size() == 2, "mirror == 2 steps" );

	chaser::Data xml;
	const bool xmlOk = chaser::loadChaserXml( fixtures / "chaser-2x2.xml", xml, error );
	check( xmlOk, "parse chaser-2x2.xml" );
	if( xmlOk )
	{
		check( xml.slices.size() == 4, "chaser xml slices == 4" );
		check( xml.sequences.size() == 2, "chaser xml sequences == 2" );
		check( xml.sequences[ 0 ].steps.size() == 2, "chaser xml rows == 2 steps" );
	}

	chaser::Data wide;
	check( chaser::loadChaserXml( fixtures / "chaser-wide.xml", wide, error ), "parse chaser-wide.xml" );
	check( wide.slices.size() == 1, "wide xml slices == 1" );

	return failures == 0 ? 0 : 1;
}
}//End anonymous namespace

int wmain( int argc, wchar_t** argv )
{
	Options options;

	for( int i = 1; i < argc; ++i )
	{
		const std::wstring argument = argv[ i ];
		auto next = [ &i, argc, argv ]() -> std::wstring {
			if( i + 1 >= argc )
			{
				std::wcerr << L"Faltou valor para " << argv[ i ] << L"\n";
				std::exit( 2 );
			}
			return argv[ ++i ];
		};

		if( argument == L"--input" || argument == L"-i" )
			options.input = next();
		else if( argument == L"--out" || argument == L"-o" )
			options.output = next();
		else if( argument == L"--mode" || argument == L"-m" )
			options.mode = narrow( next() );
		else if( argument == L"--manual" )
			options.manual = next();
		else if( argument == L"--all-modes" )
			options.allModes = true;
		else if( argument == L"--flipY" || argument == L"--flip-y" )
			options.flipY = true;
		else if( argument == L"--debug" )
			options.debug = true;
		else if( argument == L"--selftest" )
		{
			options.selftest = true;
			if( i + 1 < argc && argv[ i + 1 ][ 0 ] != L'-' )
				options.fixtures = argv[ ++i ];
		}
		else if( argument == L"--grid" )
		{
			if( !parseGrid( narrow( next() ), options.gridRows, options.gridCols ) )
			{
				std::wcerr << L"Grade invalida. Use --grid 4x8.\n";
				return 2;
			}
		}
		else if( argument == L"--width" )
			options.width = std::stoi( next() );
		else if( argument == L"--height" )
			options.height = std::stoi( next() );
		else if( argument == L"--help" || argument == L"-h" )
		{
			printUsage();
			return 0;
		}
		else
		{
			std::wcerr << L"Opcao desconhecida: " << argument << L"\n";
			printUsage();
			return 2;
		}
	}

	if( options.selftest )
		return runSelfTest( options.fixtures );

	if( !options.manual.empty() )
		options.mode = "manual";

	if( options.mode == "manual" && options.manual.empty() )
	{
		std::cerr << "O modo manual precisa de --manual <arquivo>.\n";
		return 2;
	}

	wchar_t profileBuffer[ 32768 ] = {};
	const DWORD profileLength = GetEnvironmentVariableW( L"USERPROFILE", profileBuffer, 32768 );
	const std::filesystem::path documents = profileLength > 0
		? std::filesystem::path( profileBuffer ) / L"Documents"
		: std::filesystem::current_path();

	if( options.input.empty() )
	{
		options.input = chaser::resolveArenaSetup( documents );
		if( options.input.empty() )
		{
			std::cerr << "Nao encontrei o Advanced Output do Resolume.\n"
					  << "Use --input para apontar o arquivo manualmente.\n";
			return 1;
		}
	}

	if( options.output.empty() )
		options.output = documents / "SliceChaser" / "chaser.xml";

	chaser::Data data;
	std::string error;
	if( !chaser::loadArenaXml( options.input, data, error ) )
	{
		std::cerr << "Falha ao ler o Advanced Output: " << error << "\n";
		return 1;
	}

	if( options.width > 0 )
		data.width = options.width;
	if( options.height > 0 )
		data.height = options.height;

	if( options.flipY )
	{
		for( auto& slice : data.slices )
		{
			for( auto& point : slice.inputRect )
				point.y = 1.0f - point.y;
			for( auto& point : slice.mask )
				point.y = 1.0f - point.y;
		}
	}
	data.flipY = false;

	if( options.allModes )
	{
		for( const char* mode : { "rows", "cols", "diag", "mirror", "shuffle", "fill" } )
			data.sequences.push_back( buildSequence( data, mode, options ) );
	}
	else
	{
		data.sequences.push_back( buildSequence( data, options.mode, options ) );
	}

	if( options.debug )
		printDebug( data );

	if( !chaser::saveChaserXml( options.output, data, error ) )
	{
		std::cerr << "Falha ao gravar o chaser.xml: " << error << "\n";
		return 1;
	}

	std::cout << "OK: " << options.output.string() << "\n";
	std::cout << "  slices: " << data.slices.size() << "\n";
	std::cout << "  sequences: " << data.sequences.size() << "\n";
	return 0;
}
