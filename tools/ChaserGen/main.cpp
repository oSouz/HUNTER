// ChaserGen - turns a Resolume Advanced Output setup into a Slice Chaser
// chaser.xml file.
//
// Usage:
//   ChaserGen.exe --input <AdvancedOutput.xml> --out <chaser.xml> --mode rows
//   ChaserGen.exe --all-modes
//   ChaserGen.exe --selftest tests\chaser-fixtures
//
// The sequence-building logic lives in ChaserCommon/ChaserBuild so the
// Chaser Studio GUI produces identical output.

#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "ArenaXml.h"
#include "ChaserBuild.h"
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

std::string narrow( const std::wstring& value )
{
	if( value.empty() )
		return {};

	const int size = WideCharToMultiByte( CP_UTF8, 0, value.c_str(), static_cast< int >( value.size() ), nullptr, 0, nullptr, nullptr );
	std::string result( static_cast< size_t >( size ), '\0' );
	WideCharToMultiByte( CP_UTF8, 0, value.c_str(), static_cast< int >( value.size() ), result.data(), size, nullptr, nullptr );
	return result;
}

std::string lower( std::string value )
{
	for( auto& c : value )
		c = static_cast< char >( std::tolower( static_cast< unsigned char >( c ) ) );
	return value;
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

void printDebug( const chaser::Data& data )
{
	std::cout << "Slices: " << data.slices.size() << "\n";
	for( const auto& slice : data.slices )
	{
		if( slice.inputRect.empty() )
			continue;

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

	chaser::BuildOptions options;
	std::vector< std::string > warnings;

	const auto rows = chaser::buildSequence( arena, "rows", options, warnings );
	check( rows.steps.size() == 2 && rows.steps[ 0 ].sliceIds.size() == 2, "rows == 2 steps of 2" );

	const auto cols = chaser::buildSequence( arena, "cols", options, warnings );
	check( cols.steps.size() == 2 && cols.steps[ 0 ].sliceIds.size() == 2, "cols == 2 steps of 2" );

	const auto diag = chaser::buildSequence( arena, "diag", options, warnings );
	check( diag.steps.size() == 3, "diag == 3 steps" );

	const auto fill = chaser::buildSequence( arena, "fill", options, warnings );
	check( fill.steps.size() == 1 && fill.steps[ 0 ].sliceIds.size() == 4, "fill == 1 step of 4" );

	chaser::BuildOptions customOptions;
	customOptions.customSteps = {
		{ arena.slices[ 2 ].uniqueId },
		{ arena.slices[ 0 ].uniqueId, arena.slices[ 1 ].uniqueId }
	};
	const auto custom = chaser::buildSequence( arena, "custom", customOptions, warnings );
	check( custom.steps.size() == 2 && custom.steps[ 0 ].sliceIds.size() == 1 &&
			   custom.steps[ 1 ].sliceIds.size() == 2,
		   "custom == 2 chosen steps" );

	const auto mirror = chaser::buildSequence( arena, "mirror", options, warnings );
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
			options.mode = lower( narrow( next() ) );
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
			const std::string grid = narrow( next() );
			if( !parseGrid( grid, options.gridRows, options.gridCols ) )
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

	chaser::Data arena;
	std::string error;
	if( !chaser::loadArenaXml( options.input, arena, error ) )
	{
		std::cerr << "Falha ao ler o Advanced Output: " << error << "\n";
		return 1;
	}

	chaser::BuildOptions build;
	build.mode = options.mode;
	build.allModes = options.allModes;
	build.flipY = options.flipY;
	build.gridRows = options.gridRows;
	build.gridCols = options.gridCols;
	build.width = options.width;
	build.height = options.height;
	build.manual = options.manual;

	chaser::BuildResult result = chaser::buildChaser( arena, build );
	for( const auto& warning : result.warnings )
		std::cerr << "Aviso: " << warning << "\n";

	if( options.debug )
		printDebug( result.data );

	if( !chaser::saveChaserXml( options.output, result.data, error ) )
	{
		std::cerr << "Falha ao gravar o chaser.xml: " << error << "\n";
		return 1;
	}

	std::cout << "OK: " << options.output.string() << "\n";
	std::cout << "  slices: " << result.data.slices.size() << "\n";
	std::cout << "  sequences: " << result.data.sequences.size() << "\n";
	return 0;
}
