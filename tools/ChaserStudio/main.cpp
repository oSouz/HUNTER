// Slice Chaser Studio - native Windows front end for the chaser generator.
//
// The CLI (ChaserGen.exe) remains available for scripts. This app exposes the
// same ChaserCommon pipeline with a Direct2D interface.

#include "StudioApp.h"

#include <shellapi.h>

#include <string>

int WINAPI wWinMain( HINSTANCE instance, HINSTANCE, PWSTR, int showCommand )
{
	// Opt into per-monitor DPI before any window exists. The manifest also
	// declares it, so a failure here is harmless.
	if( HMODULE user32 = GetModuleHandleW( L"user32.dll" ) )
	{
		using SetDpiContext = BOOL( WINAPI* )( HANDLE );
		if( auto setContext = reinterpret_cast< SetDpiContext >(
				GetProcAddress( user32, "SetProcessDpiAwarenessContext" ) ) )
		{
			setContext( reinterpret_cast< HANDLE >( -4 ) ); // PER_MONITOR_AWARE_V2
		}
	}

	std::wstring initialInput;
	int argc = 0;
	LPWSTR* argv = CommandLineToArgvW( GetCommandLineW(), &argc );
	if( argv )
	{
		for( int i = 1; i < argc; ++i )
		{
			const std::wstring argument = argv[ i ];
			if( ( argument == L"--input" || argument == L"-i" ) && i + 1 < argc )
			{
				initialInput = argv[ ++i ];
			}
			else if( argument.rfind( L"--", 0 ) != 0 && initialInput.empty() )
			{
				initialInput = argument;
			}
		}
		LocalFree( argv );
	}

	StudioApp app;
	if( !app.Create( instance, showCommand, initialInput ) )
		return 1;
	return app.Run();
}
