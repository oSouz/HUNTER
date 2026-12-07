// Minimal FFGL host harness.
//
//   ffgl_harness --info <plugin.dll>   print metadata only (safe scan)
//   ffgl_harness <plugin.dll>          metadata + real GL render tests
//   ffgl_harness --fixtures <dir> <plugin.dll>
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "FFGL.h"
#include "glsdk_0_5_2/glload/include/gl_load.h"

typedef FFMixed( __stdcall* PlugMainFn )( FFUInt32, FFMixed, FFInstanceID );

static PlugMainFn g_plugMain   = nullptr;
static FFInstanceID g_instance = nullptr;
static const int W             = 256;
static const int H             = 256;

static FFMixed Call( FFUInt32 code, FFMixed in = FFMixed(), FFInstanceID inst = nullptr )
{
	return g_plugMain( code, in, inst );
}
static FFMixed UInt( FFUInt32 v )
{
	FFMixed m;
	m.UIntValue = v;
	return m;
}
static FFMixed Float( float v )
{
	FFMixed m;
	memcpy( &m.UIntValue, &v, sizeof( float ) );
	return m;
}
static FFMixed Ptr( void* p )
{
	FFMixed m;
	m.PointerValue = p;
	return m;
}
static FFUInt32 Result( FFMixed m )
{
	return m.UIntValue;
}
static void SetParam( FFUInt32 index, float value )
{
	SetParameterStruct s = {};
	s.ParameterNumber    = index;
	s.NewParameterValue  = Float( value );
	Call( FF_SET_PARAMETER, Ptr( &s ), g_instance );
}

static int FindParam( const char* name )
{
	const FFUInt32 count = Result( Call( FF_GET_NUM_PARAMETERS ) );
	for( FFUInt32 i = 0; i < count; ++i )
	{
		const char* paramName = (const char*)Call( FF_GET_PARAMETER_NAME, UInt( i ) ).PointerValue;
		if( paramName && std::strcmp( paramName, name ) == 0 )
			return (int)i;
	}
	return -1;
}

static void SetParamByName( const char* name, float value )
{
	const int index = FindParam( name );
	if( index < 0 )
	{
		std::printf( "  missing parameter: %s\n", name );
		return;
	}
	SetParam( (FFUInt32)index, value );
}

static const char* TypeName( FFUInt32 t )
{
	switch( t )
	{
	case FF_TYPE_STANDARD:
		return "standard";
	case FF_TYPE_BOOLEAN:
		return "boolean";
	case FF_TYPE_EVENT:
		return "event";
	case FF_TYPE_TEXT:
		return "text";
	case FF_TYPE_INTEGER:
		return "integer";
	case FF_TYPE_OPTION:
		return "option";
	case FF_TYPE_BUFFER:
		return "buffer";
	case FF_TYPE_RED:
		return "red";
	case FF_TYPE_GREEN:
		return "green";
	case FF_TYPE_BLUE:
		return "blue";
	case FF_TYPE_HUE:
		return "hue";
	case FF_TYPE_SATURATION:
		return "saturation";
	case FF_TYPE_BRIGHTNESS:
		return "brightness";
	case FF_TYPE_ALPHA:
		return "alpha";
	case FF_TYPE_FILE:
		return "file";
	default:
		return "?";
	}
}

static std::vector< unsigned char > ReadBack()
{
	std::vector< unsigned char > px( W * H * 4 );
	glFinish();
	glReadPixels( 0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px.data() );
	return px;
}

static void PrintMetadata( bool verbose )
{
	PluginInfoStruct* info = (PluginInfoStruct*)Call( FF_GET_INFO ).PointerValue;
	printf( "\nID         : %.4s\n", info->PluginUniqueID );
	printf( "Name       : %.16s\n", info->PluginName );
	printf( "Type       : %u (effect=0 source=1 mixer=2)\n", info->PluginType );
	printf( "API        : %u.%u\n", info->APIMajorVersion, info->APIMinorVersion );

	if( !verbose )
		return;

	FFUInt32 numParams = Result( Call( FF_GET_NUM_PARAMETERS ) );
	printf( "Parameters : %u\n\n", numParams );
	for( FFUInt32 i = 0; i < numParams; ++i )
	{
		const char* name = (const char*)Call( FF_GET_PARAMETER_NAME, UInt( i ) ).PointerValue;
		FFUInt32 type    = Result( Call( FF_GET_PARAMETER_TYPE, UInt( i ) ) );
		FFMixed def      = Call( FF_GET_PARAMETER_DEFAULT, UInt( i ) );
		float defF       = *(float*)&def.UIntValue;

		GetRangeStruct range  = {};
		range.parameterNumber = i;
		Call( FF_GET_RANGE, Ptr( &range ) );

		printf( "  [%2u] %-14s %-9s default=%-8.3f range=[%.2f .. %.2f]\n",
				i, name ? name : "(null)", TypeName( type ), defF, range.range.min, range.range.max );

		if( type == FF_TYPE_OPTION )
		{
			const FFUInt32 elements = Result( Call( FF_GET_NUM_PARAMETER_ELEMENTS, UInt( i ) ) );
			printf( "       options    :" );
			for( FFUInt32 j = 0; j < elements; ++j )
			{
				GetParameterElementNameStruct arguments = { i, j };
				const char* element =
					(const char*)Call( FF_GET_PARAMETER_ELEMENT_NAME, Ptr( &arguments ) ).PointerValue;
				printf( " %s", element ? element : "(null)" );
			}
			printf( "\n" );
		}
	}
}

static int RunRgbTests( GLuint tex, FFGLTextureStruct* texPtr, ProcessOpenGLStruct* pgl )
{
	std::vector< unsigned char > input( W * H * 4 );
	auto fillOpaque = [&]() {
		for( int y = 0; y < H; ++y )
		{
			for( int x = 0; x < W; ++x )
			{
				size_t o       = (size_t)( y * W + x ) * 4;
				input[ o + 0 ] = (unsigned char)x;
				input[ o + 1 ] = (unsigned char)y;
				input[ o + 2 ] = (unsigned char)( ( x + y ) & 0xFF );
				input[ o + 3 ] = 255;
			}
		}
	};
	auto upload = [&]() {
		glBindTexture( GL_TEXTURE_2D, tex );
		glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, input.data() );
	};
	auto render = [&]() {
		glViewport( 0, 0, W, H );
		glClearColor( 0, 0, 0, 1 );
		glClear( GL_COLOR_BUFFER_BIT );
		return Result( Call( FF_PROCESS_OPENGL, Ptr( pgl ), g_instance ) );
	};

	fillOpaque();
	upload();

	// ---- test 1: identity --------------------------------------------------
	SetParam( 0, 0.0f );  // SplitAmount
	SetParam( 5, 0.0f );  // Glitch
	SetParam( 7, 0.0f );  // Scanlines
	SetParam( 8, 0.0f );  // Noise
	SetParam( 9, 0.0f );  // Speed
	SetParam( 10, 1.0f ); // Mix

	if( render() != FF_SUCCESS )
	{
		printf( "PROCESS_OPENGL failed\n" );
		return 1;
	}
	auto out = ReadBack();
	int identityErrors = 0;
	int maxDelta       = 0;
	for( size_t i = 0; i < input.size(); ++i )
	{
		int d = std::abs( (int)out[ i ] - (int)input[ i ] );
		if( d > maxDelta )
			maxDelta = d;
		if( d > 1 )
			identityErrors++;
	}
	printf( "Test 1 identity      : maxDelta=%d errors=%d %s\n", maxDelta, identityErrors, identityErrors == 0 ? "PASS" : "FAIL" );

	// ---- test 1b: identity with alpha (premultiplied round-trip) -----------
	for( int y = 0; y < H; ++y )
	{
		for( int x = 0; x < W; ++x )
		{
			size_t o       = (size_t)( y * W + x ) * 4;
			int a          = 64 + ( ( x + y ) & 0x7F );
			input[ o + 0 ] = (unsigned char)( x * a / 255 );
			input[ o + 1 ] = (unsigned char)( y * a / 255 );
			input[ o + 2 ] = (unsigned char)( ( ( x + y ) & 0xFF ) * a / 255 );
			input[ o + 3 ] = (unsigned char)a;
		}
	}
	upload();

	if( render() != FF_SUCCESS )
	{
		printf( "PROCESS_OPENGL failed on alpha test\n" );
		return 1;
	}
	auto outA       = ReadBack();
	int alphaErrors = 0;
	maxDelta        = 0;
	for( int y = 0; y < H; ++y )
	{
		for( int x = 0; x < W; ++x )
		{
			size_t o = (size_t)( y * W + x ) * 4;
			if( outA[ o + 3 ] != input[ o + 3 ] )
				alphaErrors++;
			for( int c = 0; c < 3; ++c )
			{
				int d = std::abs( (int)outA[ o + c ] - (int)input[ o + c ] );
				if( d > maxDelta )
					maxDelta = d;
				if( d > 2 )
					alphaErrors++;
			}
		}
	}
	printf( "Test 1b alpha        : maxDelta=%d errors=%d %s\n", maxDelta, alphaErrors, alphaErrors == 0 ? "PASS" : "FAIL" );

	// ---- test 1c: GL state restored ---------------------------------------
	GLint programBefore = 0, textureBefore = 0, activeBefore = 0, blendBefore = 0;
	glGetIntegerv( GL_CURRENT_PROGRAM, &programBefore );
	glGetIntegerv( GL_TEXTURE_BINDING_2D, &textureBefore );
	glGetIntegerv( GL_ACTIVE_TEXTURE, &activeBefore );
	glGetIntegerv( GL_BLEND, &blendBefore );

	SetParam( 0, 10.0f );
	render();

	GLint programAfter = 0, textureAfter = 0, activeAfter = 0, blendAfter = 0;
	glGetIntegerv( GL_CURRENT_PROGRAM, &programAfter );
	glGetIntegerv( GL_TEXTURE_BINDING_2D, &textureAfter );
	glGetIntegerv( GL_ACTIVE_TEXTURE, &activeAfter );
	glGetIntegerv( GL_BLEND, &blendAfter );

	bool stateOk = programBefore == programAfter && textureBefore == textureAfter && activeBefore == activeAfter && blendBefore == blendAfter;
	printf( "Test 1c GL state     : program=%d/%d texture=%d/%d active=%d/%d blend=%d/%d %s\n",
			programBefore, programAfter, textureBefore, textureAfter,
			activeBefore, activeAfter, blendBefore, blendAfter,
			stateOk ? "PASS" : "FAIL" );

	// ---- test 2: horizontal RGB split -------------------------------------
	fillOpaque();
	upload();

	SetParam( 0, 10.0f );  // SplitAmount = 10 px
	SetParam( 1, 0.0f );   // Angle = 0
	SetParam( 2, 0.0f );   // Mode = uniform
	if( render() != FF_SUCCESS )
	{
		printf( "PROCESS_OPENGL failed on split test\n" );
		return 1;
	}
	out = ReadBack();

	int splitErrors = 0;
	for( int y = 2; y < H - 2; ++y )
	{
		for( int x = 12; x < W - 12; ++x )
		{
			size_t o      = (size_t)( y * W + x ) * 4;
			int rExpected = ( x + 10 < W ) ? x + 10 : W - 1;
			int gExpected = y;
			int bExpected = ( ( x - 10 ) + y ) & 0xFF;
			if( std::abs( (int)out[ o + 0 ] - rExpected ) > 2 ||
				std::abs( (int)out[ o + 1 ] - gExpected ) > 2 ||
				std::abs( (int)out[ o + 2 ] - bExpected ) > 2 )
			{
				if( splitErrors < 5 )
					printf( "  mismatch at (%d,%d): got %d,%d,%d expected %d,%d,%d\n",
							x, y, out[ o ], out[ o + 1 ], out[ o + 2 ], rExpected, gExpected, bExpected );
				splitErrors++;
			}
		}
	}
	printf( "Test 2 RGB split +10 : errors=%d %s\n", splitErrors, splitErrors == 0 ? "PASS" : "FAIL" );

	// ---- test 3: block glitch moves rows ----------------------------------
	SetParam( 0, 0.0f );   // no chromatic split
	SetParam( 5, 1.0f );   // Glitch = 1
	SetParam( 9, 1.0f );   // Speed
	if( render() != FF_SUCCESS )
	{
		printf( "PROCESS_OPENGL failed on glitch test\n" );
		return 1;
	}
	auto out2 = ReadBack();
	long long diff = 0;
	for( size_t i = 0; i < out2.size(); ++i )
		diff += std::abs( (int)out2[ i ] - (int)out[ i ] );
	printf( "Test 3 glitch active : pixelDiff=%lld %s\n", diff, diff > 0 ? "PASS" : "FAIL" );

	bool pass = identityErrors == 0 && alphaErrors == 0 && stateOk && splitErrors == 0 && diff > 0;
	printf( "\nRESULT: %s\n", pass ? "PASS" : "FAIL" );
	return pass ? 0 : 1;
}

static int RunChaserTests( GLuint tex, FFGLTextureStruct* texPtr, ProcessOpenGLStruct* pgl, const std::filesystem::path& fixtures )
{
	(void)texPtr;

	int failures = 0;
	auto check = [ &failures ]( bool condition, const char* label ) {
		std::printf( "%-42s %s\n", label, condition ? "PASS" : "FAIL" );
		if( !condition )
			++failures;
	};

	std::vector< unsigned char > input( W * H * 4 );
	auto fillOpaque = [ & ]() {
		for( int y = 0; y < H; ++y )
		{
			for( int x = 0; x < W; ++x )
			{
				const size_t o = (size_t)( y * W + x ) * 4;
				input[ o + 0 ] = (unsigned char)x;
				input[ o + 1 ] = (unsigned char)y;
				input[ o + 2 ] = (unsigned char)( ( x + y ) & 0xFF );
				input[ o + 3 ] = 255;
			}
		}
	};
	auto upload = [ & ]() {
		glBindTexture( GL_TEXTURE_2D, tex );
		glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, input.data() );
	};
	auto render = [ & ]() {
		glViewport( 0, 0, W, H );
		glClearColor( 0, 0, 0, 1 );
		glClear( GL_COLOR_BUFFER_BIT );
		return Result( Call( FF_PROCESS_OPENGL, Ptr( pgl ), g_instance ) );
	};
	auto setEnv = []( const wchar_t* name, const std::filesystem::path& path ) {
		SetEnvironmentVariableW( name, path.empty() ? nullptr : path.c_str() );
	};
	auto pixel = []( const std::vector< unsigned char >& data, int x, int y, int channel ) {
		return (int)data[ ( (size_t)y * W + x ) * 4 + channel ];
	};
	auto checkEqual = [ & ]( const std::vector< unsigned char >& out, int x, int y, int tolerance, const char* label ) {
		bool ok = true;
		for( int c = 0; c < 4; ++c )
			ok = ok && std::abs( pixel( out, x, y, c ) - pixel( input, x, y, c ) ) <= tolerance;
		check( ok, label );
	};
	auto checkBlack = [ & ]( const std::vector< unsigned char >& out, int x, int y, const char* label ) {
		bool ok = pixel( out, x, y, 0 ) <= 1 && pixel( out, x, y, 1 ) <= 1 && pixel( out, x, y, 2 ) <= 1 && pixel( out, x, y, 3 ) >= 254;
		check( ok, label );
	};
	auto checkScaled = [ & ]( const std::vector< unsigned char >& out, int x, int y, float opacity, const char* label ) {
		bool ok = true;
		for( int c = 0; c < 4; ++c )
		{
			const int expected = (int)std::lround( pixel( input, x, y, c ) * opacity );
			ok = ok && std::abs( pixel( out, x, y, c ) - expected ) <= 2;
		}
		check( ok, label );
	};

	fillOpaque();
	upload();

	// ---- P1: Mask, step 0 -> top row of the 2x2 grid ----------------------
	setEnv( L"SLICECHASER_XML", fixtures / "chaser-2x2.xml" );
	SetParamByName( "Sequence", 0.0f );
	SetParamByName( "Step", 0.0f );
	SetParamByName( "Scaling", 0.0f );
	SetParamByName( "Echoes", 1.0f );
	SetParamByName( "Sustain", 1.0f );
	SetParamByName( "Release", 0.0f );
	SetParamByName( "Outside", 0.0f );

	if( render() != FF_SUCCESS )
	{
		printf( "PROCESS_OPENGL failed\n" );
		return 1;
	}
	auto out = ReadBack();
	checkEqual( out, 10, 200, 1, "P1 mask step 0: top slice visible" );
	checkBlack( out, 10, 50, "P1 mask step 0: bottom outside black" );

	// ---- P3: Step 0.5 selects the second step -----------------------------
	SetParamByName( "Step", 0.5f );
	render();
	out = ReadBack();
	checkBlack( out, 10, 200, "P3 step 0.5: top outside black" );
	checkEqual( out, 10, 50, 1, "P3 step 0.5: bottom slice visible" );

	// ---- P4: Sustain/Release fade -----------------------------------------
	SetParamByName( "Step", 0.75f );
	SetParamByName( "Sustain", 0.2f );
	SetParamByName( "Release", 0.8f );
	render();
	out = ReadBack();
	checkScaled( out, 10, 50, 0.625f, "P4 step 0.75: bottom at 62.5%" );
	checkBlack( out, 10, 200, "P4 step 0.75: top black" );

	// ---- P5: Echoes keeps the previous step visible ------------------------
	SetParamByName( "Step", 0.5f );
	SetParamByName( "Echoes", 2.0f );
	render();
	out = ReadBack();
	checkEqual( out, 10, 50, 1, "P5 echoes 2: current step full" );
	checkScaled( out, 10, 200, 0.625f, "P5 echoes 2: previous step faded" );

	// ---- P9: Slice target isolates one slice ------------------------------
	SetParamByName( "Step", 0.0f );
	SetParamByName( "Echoes", 1.0f );
	SetParamByName( "Slice", 1.0f );
	render();
	out = ReadBack();
	checkEqual( out, 10, 200, 1, "P9 slice 1: top-left visible" );
	checkBlack( out, 200, 200, "P9 slice 1: top-right black" );
	checkBlack( out, 10, 50, "P9 slice 1: bottom black" );
	SetParamByName( "Slice", 0.0f );

	// ---- P2: Fill on a wide slice -----------------------------------------
	setEnv( L"SLICECHASER_XML", fixtures / "chaser-wide.xml" );
	SetParamByName( "Reload", 1.0f );
	SetParamByName( "Sequence", 0.0f );
	SetParamByName( "Step", 0.0f );
	SetParamByName( "Scaling", 1.0f );
	SetParamByName( "Echoes", 1.0f );
	SetParamByName( "Sustain", 1.0f );
	SetParamByName( "Release", 0.0f );
	render();
	out = ReadBack();

	// Wide slice: fill samples the middle band (input y ~= 136 at output y=200).
	{
		bool ok = true;
		for( int c = 0; c < 4; ++c )
			ok = ok && std::abs( pixel( out, 10, 200, c ) - pixel( input, 10, 136, c ) ) <= 3;
		check( ok, "P2 fill wide slice: center band" );
	}
	checkBlack( out, 10, 50, "P2 fill wide slice: bottom black" );

	SetParamByName( "Scaling", 2.0f );
	render();
	out = ReadBack();
	{
		bool ok = true;
		for( int c = 0; c < 4; ++c )
			ok = ok && std::abs( pixel( out, 10, 200, c ) - pixel( input, 10, 144, c ) ) <= 3;
		check( ok, "P2 stretch wide slice: mapped band" );
	}

	// ---- P7: GL state restored --------------------------------------------
	GLint programBefore = 0, textureBefore = 0, activeBefore = 0, blendBefore = 0;
	glGetIntegerv( GL_CURRENT_PROGRAM, &programBefore );
	glGetIntegerv( GL_TEXTURE_BINDING_2D, &textureBefore );
	glGetIntegerv( GL_ACTIVE_TEXTURE, &activeBefore );
	glGetIntegerv( GL_BLEND, &blendBefore );

	SetParamByName( "Step", 0.25f );
	render();

	GLint programAfter = 0, textureAfter = 0, activeAfter = 0, blendAfter = 0;
	glGetIntegerv( GL_CURRENT_PROGRAM, &programAfter );
	glGetIntegerv( GL_TEXTURE_BINDING_2D, &textureAfter );
	glGetIntegerv( GL_ACTIVE_TEXTURE, &activeAfter );
	glGetIntegerv( GL_BLEND, &blendAfter );
	check( programBefore == programAfter && textureBefore == textureAfter && activeBefore == activeAfter && blendBefore == blendAfter,
		   "P7 GL state restored" );

	// ---- P6: missing XML -> identity --------------------------------------
	setEnv( L"SLICECHASER_XML", fixtures / "does-not-exist.xml" );
	SetParamByName( "Reload", 1.0f );
	render();
	out = ReadBack();
	{
		int errors = 0;
		for( size_t i = 0; i < input.size(); ++i )
			if( std::abs( (int)out[ i ] - (int)input[ i ] ) > 1 )
				++errors;
		check( errors == 0, "P6 missing XML: identity" );
	}

	// ---- P8: Reload picks up a changed XML --------------------------------
	const std::filesystem::path temp = std::filesystem::temp_directory_path() / L"slice-chaser-reload.xml";
	std::error_code ec;
	std::filesystem::copy_file( fixtures / "chaser-2x2.xml", temp, std::filesystem::copy_options::overwrite_existing, ec );
	setEnv( L"SLICECHASER_XML", temp );
	SetParamByName( "Reload", 1.0f );
	SetParamByName( "Scaling", 0.0f );
	SetParamByName( "Step", 0.0f );
	SetParamByName( "Echoes", 1.0f );
	SetParamByName( "Sustain", 1.0f );
	SetParamByName( "Release", 0.0f );
	render();
	out = ReadBack();
	checkEqual( out, 10, 200, 1, "P8 reload: original top active" );

	{
		std::ifstream file( temp, std::ios::binary );
		std::string xml( ( std::istreambuf_iterator< char >( file ) ), std::istreambuf_iterator< char >() );
		file.close();

		const std::string first = "<Step><S id=\"1\"/><S id=\"2\"/></Step>";
		const std::string second = "<Step><S id=\"3\"/><S id=\"4\"/></Step>";
		const size_t firstPos = xml.find( first );
		if( firstPos != std::string::npos )
			xml.replace( firstPos, first.size(), "@@STEP_A@@" );
		const size_t secondPos = xml.find( second );
		if( secondPos != std::string::npos )
			xml.replace( secondPos, second.size(), first );
		const size_t placeholderPos = xml.find( "@@STEP_A@@" );
		if( placeholderPos != std::string::npos )
			xml.replace( placeholderPos, 10, second );

		std::ofstream output( temp, std::ios::binary | std::ios::trunc );
		output << xml;
	}

	SetParamByName( "Reload", 1.0f );
	render();
	out = ReadBack();
	checkBlack( out, 10, 200, "P8 reload: reversed top black" );
	checkEqual( out, 10, 50, 1, "P8 reload: reversed bottom active" );

	std::filesystem::remove( temp, ec );

	std::printf( "\nRESULT: %s\n", failures == 0 ? "PASS" : "FAIL" );
	return failures == 0 ? 0 : 1;
}

static int RunGenericTests( GLuint tex, GLuint tex2, FFGLTextureStruct* texPtr,
							FFGLTextureStruct* tex2Ptr, ProcessOpenGLStruct* pgl,
							FFUInt32 pluginType, const char* pluginId,
							const std::filesystem::path& fixtures )
{
	(void)tex;
	(void)tex2;
	(void)texPtr;
	(void)tex2Ptr;

	int failures = 0;
	auto check = [ &failures ]( bool condition, const char* label ) {
		std::printf( "%-42s %s\n", label, condition ? "PASS" : "FAIL" );
		if( !condition )
			++failures;
	};

	SetEnvironmentVariableW( L"SLICECHASER_XML", ( fixtures / L"chaser-2x2.xml" ).c_str() );

	GLint fboBefore = 0, programBefore = 0, textureBefore = 0, activeBefore = 0, blendBefore = 0;
	glGetIntegerv( GL_FRAMEBUFFER_BINDING, &fboBefore );
	glGetIntegerv( GL_CURRENT_PROGRAM, &programBefore );
	glGetIntegerv( GL_TEXTURE_BINDING_2D, &textureBefore );
	glGetIntegerv( GL_ACTIVE_TEXTURE, &activeBefore );
	glGetIntegerv( GL_BLEND, &blendBefore );

	bool rendered = true;
	for( int i = 0; i < 4; ++i )
	{
		glViewport( 0, 0, W, H );
		glClearColor( 0.0f, 0.0f, 0.0f, 1.0f );
		glClear( GL_COLOR_BUFFER_BIT );
		if( Result( Call( FF_PROCESS_OPENGL, Ptr( pgl ), g_instance ) ) != FF_SUCCESS )
			rendered = false;
	}
	check( rendered, "PROCESS_OPENGL succeeds" );

	auto out = ReadBack();
	long long nonBlack = 0;
	for( size_t i = 0; i < out.size(); i += 4 )
	{
		if( out[ i + 0 ] + out[ i + 1 ] + out[ i + 2 ] + out[ i + 3 ] > 8 )
			++nonBlack;
	}
	check( nonBlack > 0, "output is not empty" );

	// Per-slice targeting: Slice=1 must keep only the top-left slice.
	if( std::strncmp( pluginId, "SMP1", 4 ) == 0 || std::strncmp( pluginId, "BMP1", 4 ) == 0 )
	{
		auto render = [ & ]() {
			glViewport( 0, 0, W, H );
			glClearColor( 0.0f, 0.0f, 0.0f, 1.0f );
			glClear( GL_COLOR_BUFFER_BIT );
			return Result( Call( FF_PROCESS_OPENGL, Ptr( pgl ), g_instance ) ) == FF_SUCCESS;
		};
		auto box = []( const std::vector< unsigned char >& px, int cx, int cy ) {
			long long count = 0;
			for( int y = cy - 8; y < cy + 8; ++y )
			{
				for( int x = cx - 8; x < cx + 8; ++x )
				{
					if( x < 0 || y < 0 || x >= W || y >= H )
						continue;
					const size_t o = ( static_cast< size_t >( y ) * W + x ) * 4;
					if( px[ o ] + px[ o + 1 ] + px[ o + 2 ] + px[ o + 3 ] > 8 )
						++count;
				}
			}
			return count;
		};

		SetParamByName( "Slice", 1.0f );
		check( render(), "Slice=1 render succeeds" );
		auto isolated = ReadBack();
		const long long tl = box( isolated, W / 4, 3 * H / 4 );
		const long long tr = box( isolated, 3 * W / 4, 3 * H / 4 );
		const long long bl = box( isolated, W / 4, H / 4 );
		const long long br = box( isolated, 3 * W / 4, H / 4 );
		check( tl > 0 && tr == 0 && bl == 0 && br == 0, "Slice=1 isolates top-left" );

		SetParamByName( "Slice", 0.0f );
		check( render(), "Slice=0 render succeeds" );
		auto all = ReadBack();
		if( std::strncmp( pluginId, "BMP1", 4 ) == 0 )
		{
			// Bumper starts on the first sequence step (top row in the fixture).
			check( box( all, W / 4, 3 * H / 4 ) > 0 && box( all, 3 * W / 4, 3 * H / 4 ) > 0,
				   "Slice=0 shows current step" );
		}
		else
		{
			check( box( all, W / 4, 3 * H / 4 ) > 0 && box( all, 3 * W / 4, 3 * H / 4 ) > 0 &&
					   box( all, W / 4, H / 4 ) > 0 && box( all, 3 * W / 4, H / 4 ) > 0,
				   "Slice=0 shows all slices" );
		}
	}

	GLint fboAfter = 0, programAfter = 0, textureAfter = 0, activeAfter = 0, blendAfter = 0;
	glGetIntegerv( GL_FRAMEBUFFER_BINDING, &fboAfter );
	glGetIntegerv( GL_CURRENT_PROGRAM, &programAfter );
	glGetIntegerv( GL_TEXTURE_BINDING_2D, &textureAfter );
	glGetIntegerv( GL_ACTIVE_TEXTURE, &activeAfter );
	glGetIntegerv( GL_BLEND, &blendAfter );

	check( fboBefore == fboAfter && programBefore == programAfter && textureBefore == textureAfter &&
			   activeBefore == activeAfter && blendBefore == blendAfter,
		   "GL state restored" );

	(void)pluginType;
	std::printf( "\nRESULT: %s\n", failures == 0 ? "PASS" : "FAIL" );
	return failures == 0 ? 0 : 1;
}

int wmain( int argc, wchar_t** argv )
{
	bool infoOnly = false;
	bool listParams = false;
	std::filesystem::path fixtures = L"tests\\chaser-fixtures";

	int argIndex = 1;
	while( argIndex < argc )
	{
		if( wcscmp( argv[ argIndex ], L"--info" ) == 0 )
		{
			infoOnly = true;
			++argIndex;
		}
		else if( wcscmp( argv[ argIndex ], L"--params" ) == 0 )
		{
			infoOnly = true;
			listParams = true;
			++argIndex;
		}
		else if( wcscmp( argv[ argIndex ], L"--fixtures" ) == 0 && argIndex + 1 < argc )
		{
			fixtures = argv[ argIndex + 1 ];
			argIndex += 2;
		}
		else
		{
			break;
		}
	}

	if( argIndex >= argc )
	{
		wprintf( L"usage: harness [--info|--params] [--fixtures <dir>] <plugin.dll>\n" );
		return 2;
	}

	const wchar_t* dllPath = argv[ argIndex ];

	// ---- load plugin (constructor only, no GL yet) -------------------------
	HMODULE lib = LoadLibraryW( dllPath );
	if( !lib )
	{
		wprintf( L"LoadLibrary failed (%lu)\n", GetLastError() );
		return 1;
	}

	g_plugMain = (PlugMainFn)GetProcAddress( lib, "plugMain" );
	if( !g_plugMain )
	{
		printf( "plugMain not found\n" );
		return 1;
	}

	if( Result( Call( FF_INITIALISE_V2 ) ) != FF_SUCCESS )
	{
		printf( "FF_INITIALISE_V2 failed\n" );
		return 1;
	}

	PrintMetadata( !infoOnly || listParams );
	if( infoOnly )
	{
		Call( FF_DEINITIALISE );
		return 0;
	}

	PluginInfoStruct* info = (PluginInfoStruct*)Call( FF_GET_INFO ).PointerValue;
	const bool isChaser = std::strncmp( info->PluginUniqueID, "CHR1", 4 ) == 0;
	const bool isRgb    = std::strncmp( info->PluginUniqueID, "GLT1", 4 ) == 0;

	SetEnvironmentVariableW( L"SLICECHASER_XML", ( fixtures / L"chaser-2x2.xml" ).c_str() );

	// ---- hidden window + OpenGL context ------------------------------------
	WNDCLASSW wc     = {};
	wc.lpfnWndProc   = DefWindowProcW;
	wc.hInstance     = GetModuleHandleW( nullptr );
	wc.lpszClassName = L"FFGLHarness";
	RegisterClassW( &wc );

	HWND hwnd = CreateWindowExW( 0, wc.lpszClassName, L"", WS_POPUP, 0, 0, W, H, nullptr, nullptr, wc.hInstance, nullptr );
	if( !hwnd )
	{
		wprintf( L"CreateWindow failed (%lu)\n", GetLastError() );
		return 1;
	}

	HDC dc                    = GetDC( hwnd );
	PIXELFORMATDESCRIPTOR pfd = {};
	pfd.nSize                 = sizeof( pfd );
	pfd.nVersion              = 1;
	pfd.dwFlags               = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
	pfd.iPixelType            = PFD_TYPE_RGBA;
	pfd.cColorBits            = 32;
	pfd.cAlphaBits            = 8;
	pfd.cDepthBits            = 24;

	int pf = ChoosePixelFormat( dc, &pfd );
	if( !pf || !SetPixelFormat( dc, pf, &pfd ) )
	{
		wprintf( L"No pixel format (%lu)\n", GetLastError() );
		return 1;
	}

	HGLRC rc = wglCreateContext( dc );
	if( !rc || !wglMakeCurrent( dc, rc ) )
	{
		wprintf( L"No GL context (%lu)\n", GetLastError() );
		return 1;
	}

	if( ogl_LoadFunctions() == ogl_LOAD_FAILED )
	{
		printf( "ogl_LoadFunctions failed\n" );
		return 1;
	}

	printf( "\nGL version : %s\n", (const char*)glGetString( GL_VERSION ) );
	printf( "GL renderer: %s\n", (const char*)glGetString( GL_RENDERER ) );

	// ---- instantiate (compiles the shader) ---------------------------------
	printf( "\nInstantiating GL...\n" );
	FFGLViewportStruct vp = { 0, 0, (GLuint)W, (GLuint)H };
	g_instance            = Call( FF_INSTANTIATE_GL, Ptr( &vp ) ).PointerValue;
	if( !g_instance )
	{
		printf( "INSTANTIATE_GL FAILED - shader did not compile\n" );
		return 1;
	}
	printf( "INSTANTIATE_GL OK\n" );

	// ---- input texture with a deterministic pattern ------------------------
	GLuint tex = 0;
	glGenTextures( 1, &tex );
	glBindTexture( GL_TEXTURE_2D, tex );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );

	std::vector< unsigned char > input( W * H * 4 );
	for( int y = 0; y < H; ++y )
	{
		for( int x = 0; x < W; ++x )
		{
			const size_t o = (size_t)( y * W + x ) * 4;
			input[ o + 0 ] = (unsigned char)x;
			input[ o + 1 ] = (unsigned char)y;
			input[ o + 2 ] = (unsigned char)( ( x + y ) & 0xFF );
			input[ o + 3 ] = 255;
		}
	}
	glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, input.data() );

	// Second input for mixers (destination layer).
	GLuint tex2 = 0;
	glGenTextures( 1, &tex2 );
	glBindTexture( GL_TEXTURE_2D, tex2 );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );

	std::vector< unsigned char > input2( W * H * 4 );
	for( int y = 0; y < H; ++y )
	{
		for( int x = 0; x < W; ++x )
		{
			const size_t o = (size_t)( y * W + x ) * 4;
			input2[ o + 0 ] = (unsigned char)( 255 - x );
			input2[ o + 1 ] = (unsigned char)( 255 - y );
			input2[ o + 2 ] = (unsigned char)( 255 - ( ( x + y ) & 0xFF ) );
			input2[ o + 3 ] = 255;
		}
	}
	glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, input2.data() );

	FFGLTextureStruct texStruct = {};
	texStruct.Width             = W;
	texStruct.Height            = H;
	texStruct.HardwareWidth     = W;
	texStruct.HardwareHeight    = H;
	texStruct.Handle            = tex;

	FFGLTextureStruct texStruct2 = {};
	texStruct2.Width             = W;
	texStruct2.Height            = H;
	texStruct2.HardwareWidth     = W;
	texStruct2.HardwareHeight    = H;
	texStruct2.Handle            = tex2;

	FFGLTextureStruct* texPtr  = &texStruct;
	FFGLTextureStruct* texPtr2 = &texStruct2;
	FFGLTextureStruct* inputs[ 2 ] = { texPtr, texPtr2 };

	ProcessOpenGLStruct pgl = {};
	pgl.numInputTextures    = info->PluginType == FF_MIXER ? 2 : ( info->PluginType == FF_SOURCE ? 0 : 1 );
	pgl.inputTextures       = inputs;
	pgl.HostFBO             = 0;

	int result = 0;
	if( isChaser )
		result = RunChaserTests( tex, texPtr, &pgl, fixtures );
	else if( isRgb )
		result = RunRgbTests( tex, texPtr, &pgl );
	else
		result = RunGenericTests( tex, tex2, texPtr, texPtr2, &pgl, info->PluginType,
								  info->PluginUniqueID, fixtures );

	// ---- cleanup -----------------------------------------------------------
	glDeleteTextures( 1, &tex2 );
	glDeleteTextures( 1, &tex );
	Call( FF_DEINSTANTIATE_GL, FFMixed(), g_instance );
	printf( "DEINSTANTIATE_GL OK\n" );
	Call( FF_DEINITIALISE );

	wglMakeCurrent( nullptr, nullptr );
	wglDeleteContext( rc );
	ReleaseDC( hwnd, dc );
	DestroyWindow( hwnd );

	return result;
}
