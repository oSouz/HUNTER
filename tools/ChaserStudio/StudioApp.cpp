#include "StudioApp.h"

#include <d2d1helper.h>
#include <dwmapi.h>
#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <fstream>
#include <sstream>

#include "ArenaXml.h"
#include "ChaserXml.h"

namespace
{
constexpr wchar_t kWindowClass[] = L"sHunterWindow";
constexpr wchar_t kWindowTitle[] = L"sHUNTER";
constexpr int kIconId = 101;

int parseInt( const std::string& value, int fallback )
{
	try
	{
		return std::stoi( value );
	}
	catch( ... )
	{
		return fallback;
	}
}
}//End anonymous namespace

StudioApp::StudioApp()
{
	m_options.mode = "rows";
}

StudioApp::~StudioApp()
{
	SaveConfig();
}

std::wstring StudioApp::Widen( const std::string& utf8 )
{
	if( utf8.empty() )
		return {};

	const int size = MultiByteToWideChar( CP_UTF8, 0, utf8.c_str(), static_cast< int >( utf8.size() ), nullptr, 0 );
	std::wstring result( static_cast< size_t >( size ), L'\0' );
	MultiByteToWideChar( CP_UTF8, 0, utf8.c_str(), static_cast< int >( utf8.size() ), result.data(), size );
	return result;
}

std::wstring StudioApp::FormatFloat( float value, int decimals )
{
	wchar_t buffer[ 32 ] = {};
	std::swprintf( buffer, 32, L"%.*f", decimals, value );
	return buffer;
}

D2D1_COLOR_F StudioApp::Alpha( D2D1_COLOR_F color, float a )
{
	color.a = a;
	return color;
}

D2D1_COLOR_F StudioApp::Mix( D2D1_COLOR_F a, D2D1_COLOR_F b, float t )
{
	t = std::clamp( t, 0.0f, 1.0f );
	return D2D1::ColorF( a.r + ( b.r - a.r ) * t,
						 a.g + ( b.g - a.g ) * t,
						 a.b + ( b.b - a.b ) * t,
						 a.a + ( b.a - a.a ) * t );
}

bool StudioApp::Create( HINSTANCE instance, int showCommand, const std::wstring& initialInput )
{
	m_instance = instance;

	WNDCLASSEXW wc = {};
	wc.cbSize = sizeof( wc );
	wc.style = CS_HREDRAW | CS_VREDRAW;
	wc.lpfnWndProc = WndProc;
	wc.hInstance = instance;
	wc.hCursor = LoadCursorW( nullptr, IDC_ARROW );
	wc.hIcon = LoadIconW( instance, MAKEINTRESOURCEW( kIconId ) );
	if( !wc.hIcon )
		wc.hIcon = LoadIconW( nullptr, IDI_APPLICATION );
	wc.hIconSm = wc.hIcon;
	wc.lpszClassName = kWindowClass;
	RegisterClassExW( &wc );

	RECT rect = { 0, 0, 1280, 840 };
	AdjustWindowRectEx( &rect, WS_OVERLAPPEDWINDOW, FALSE, 0 );
	const int width = rect.right - rect.left;
	const int height = rect.bottom - rect.top;
	const int x = ( GetSystemMetrics( SM_CXSCREEN ) - width ) / 2;
	const int y = ( GetSystemMetrics( SM_CYSCREEN ) - height ) / 2;

	m_hwnd = CreateWindowExW( 0, kWindowClass, kWindowTitle,
							  WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
							  x, y, width, height,
							  nullptr, nullptr, instance, this );
	if( !m_hwnd )
		return false;

	// CreateWindowExW can deliver WM_SETTEXT before the message plumbing is
	// ready, so set the title explicitly once the window exists.
	SetWindowTextW( m_hwnd, kWindowTitle );

	// Modern dark frame: rounded corners and a dark title bar. These calls
	// fail harmlessly on Windows 10 builds that do not support them.
	BOOL dark = TRUE;
	DwmSetWindowAttribute( m_hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof( dark ) );
	int corner = 2; // DWMWCP_ROUND
	DwmSetWindowAttribute( m_hwnd, 33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/, &corner, sizeof( corner ) );

	// Blend the title bar with the app background and keep the title readable.
	const COLORREF caption = RGB( 10, 21, 33 );
	DwmSetWindowAttribute( m_hwnd, 35 /*DWMWA_CAPTION_COLOR*/, &caption, sizeof( caption ) );
	const COLORREF titleText = RGB( 234, 243, 250 );
	DwmSetWindowAttribute( m_hwnd, 36 /*DWMWA_TEXT_COLOR*/, &titleText, sizeof( titleText ) );
	const COLORREF border = RGB( 10, 21, 33 );
	DwmSetWindowAttribute( m_hwnd, 34 /*DWMWA_BORDER_COLOR*/, &border, sizeof( border ) );

	DragAcceptFiles( m_hwnd, TRUE );

	m_dpi = GetDpiForWindow( m_hwnd );
	if( m_dpi == 0 )
		m_dpi = 96;
	m_scale = static_cast< float >( m_dpi ) / 96.0f;

	CreateDeviceResources();
	UpdateLayout();
	LoadConfig();

	if( m_output.empty() )
		m_output = DocumentsPath() / L"SliceChaser" / L"chaser.xml";
	if( !m_gridFocused )
		m_gridText = ( m_options.gridRows > 0 && m_options.gridCols > 0 )
			? std::to_wstring( m_options.gridRows ) + L"x" + std::to_wstring( m_options.gridCols )
			: L"";

	ShowWindow( m_hwnd, showCommand );
	UpdateWindow( m_hwnd );

	if( !initialInput.empty() )
	{
		LoadInput( initialInput );
	}
	else if( !m_input.empty() && std::filesystem::exists( m_input ) )
	{
		LoadInput( m_input, true );
	}
	else
	{
		const std::filesystem::path detected = chaser::resolveArenaSetup( DocumentsPath() );
		if( !detected.empty() )
		{
			LoadInput( detected, true );
		}
		else
		{
			Log( L"Bem-vindo ao sHUNTER", 4 );
			Log( L"Nenhum arquivo do Resolume encontrado automaticamente.", 3 );
			Log( L"Use os botões no centro da tela ou arraste o .xml para cá.", 3 );
			SetStatus( L"Carregue um arquivo", Status::Info );
			m_panel = Panel::Origin;
		}
	}

	SetFocus( m_hwnd );
	return true;
}

int StudioApp::Run()
{
	MSG message = {};
	while( GetMessageW( &message, nullptr, 0, 0 ) > 0 )
	{
		TranslateMessage( &message );
		DispatchMessageW( &message );
	}
	return static_cast< int >( message.wParam );
}

bool StudioApp::CreateDeviceResources()
{
	if( !m_d2d )
	{
		const D2D1_FACTORY_OPTIONS options = {};
		D2D1CreateFactory( D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof( ID2D1Factory ),
						   &options, reinterpret_cast< void** >( m_d2d.GetAddressOf() ) );
	}

	if( !m_dwrite )
	{
		DWriteCreateFactory( DWRITE_FACTORY_TYPE_SHARED, __uuidof( IDWriteFactory ),
							 reinterpret_cast< IUnknown** >( m_dwrite.GetAddressOf() ) );
	}

	if( !m_target && m_d2d && m_hwnd )
	{
		RECT rc = {};
		GetClientRect( m_hwnd, &rc );
		const float dpi = static_cast< float >( m_dpi );

		const D2D1_RENDER_TARGET_PROPERTIES properties = D2D1::RenderTargetProperties(
			D2D1_RENDER_TARGET_TYPE_DEFAULT,
			D2D1::PixelFormat( DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE ),
			dpi, dpi );
		const D2D1_HWND_RENDER_TARGET_PROPERTIES hwndProperties =
			D2D1::HwndRenderTargetProperties( m_hwnd, D2D1::SizeU( rc.right, rc.bottom ) );
		m_d2d->CreateHwndRenderTarget( properties, hwndProperties, &m_target );
	}

	if( !m_brush && m_target )
		m_target->CreateSolidColorBrush( D2D1::ColorF( 0xFFFFFF ), &m_brush );

	CreateTextFormats();
	return m_target && m_brush;
}

void StudioApp::DiscardDeviceResources()
{
	m_target.Reset();
	m_brush.Reset();
}

void StudioApp::CreateTextFormats()
{
	if( m_fmtBrand )
		return;

	auto make = [ this ]( float size, DWRITE_FONT_WEIGHT weight, const wchar_t* family,
						  DWRITE_TEXT_ALIGNMENT align ) {
		Microsoft::WRL::ComPtr< IDWriteTextFormat > format;
		HRESULT hr = m_dwrite->CreateTextFormat( family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
												 DWRITE_FONT_STRETCH_NORMAL, size, L"", &format );
		if( FAILED( hr ) && std::wcscmp( family, L"Segoe UI" ) != 0 )
		{
			hr = m_dwrite->CreateTextFormat( L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
											 DWRITE_FONT_STRETCH_NORMAL, size, L"", &format );
		}
		if( SUCCEEDED( hr ) )
		{
			format->SetWordWrapping( DWRITE_WORD_WRAPPING_NO_WRAP );
			format->SetParagraphAlignment( DWRITE_PARAGRAPH_ALIGNMENT_CENTER );
			format->SetTextAlignment( align );
		}
		return format;
	};

	m_fmtBrand = make( 26.0f, DWRITE_FONT_WEIGHT_BOLD, L"Segoe UI Variable Display", DWRITE_TEXT_ALIGNMENT_LEADING );
	m_fmtSub = make( 13.0f, DWRITE_FONT_WEIGHT_NORMAL, L"Segoe UI", DWRITE_TEXT_ALIGNMENT_LEADING );
	m_fmtNav = make( 13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, L"Segoe UI", DWRITE_TEXT_ALIGNMENT_LEADING );
	m_fmtCard = make( 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, L"Segoe UI", DWRITE_TEXT_ALIGNMENT_LEADING );
	m_fmtBody = make( 13.0f, DWRITE_FONT_WEIGHT_NORMAL, L"Segoe UI", DWRITE_TEXT_ALIGNMENT_LEADING );
	m_fmtSmall = make( 12.0f, DWRITE_FONT_WEIGHT_NORMAL, L"Segoe UI", DWRITE_TEXT_ALIGNMENT_LEADING );
	m_fmtTiny = make( 11.0f, DWRITE_FONT_WEIGHT_NORMAL, L"Segoe UI", DWRITE_TEXT_ALIGNMENT_LEADING );
	if( m_fmtTiny )
	{
		DWRITE_TRIMMING trimming = { DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
		Microsoft::WRL::ComPtr< IDWriteInlineObject > ellipsis;
		m_dwrite->CreateEllipsisTrimmingSign( m_fmtTiny.Get(), &ellipsis );
		m_fmtTiny->SetTrimming( &trimming, ellipsis.Get() );
	}
	m_fmtButton = make( 13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, L"Segoe UI", DWRITE_TEXT_ALIGNMENT_CENTER );
	m_fmtButtonSmall = make( 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, L"Segoe UI", DWRITE_TEXT_ALIGNMENT_CENTER );
	m_fmtChip = make( 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, L"Segoe UI", DWRITE_TEXT_ALIGNMENT_CENTER );
	m_fmtStep = make( 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, L"Segoe UI", DWRITE_TEXT_ALIGNMENT_CENTER );
	m_fmtLogo = make( 19.0f, DWRITE_FONT_WEIGHT_BLACK, L"Segoe UI Variable Display", DWRITE_TEXT_ALIGNMENT_LEADING );
	m_fmtMono = make( 11.0f, DWRITE_FONT_WEIGHT_NORMAL, L"Consolas", DWRITE_TEXT_ALIGNMENT_LEADING );
	if( !m_fmtMono )
		m_fmtMono = make( 11.5f, DWRITE_FONT_WEIGHT_NORMAL, L"Courier New", DWRITE_TEXT_ALIGNMENT_LEADING );

	m_fmtPath = make( 12.0f, DWRITE_FONT_WEIGHT_NORMAL, L"Segoe UI", DWRITE_TEXT_ALIGNMENT_LEADING );
	if( m_fmtPath )
	{
		DWRITE_TRIMMING trimming = { DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
		Microsoft::WRL::ComPtr< IDWriteInlineObject > ellipsis;
		m_dwrite->CreateEllipsisTrimmingSign( m_fmtPath.Get(), &ellipsis );
		m_fmtPath->SetTrimming( &trimming, ellipsis.Get() );
	}
}

void StudioApp::UpdateLayout()
{
	RECT rc = {};
	GetClientRect( m_hwnd, &rc );
	m_width = static_cast< float >( rc.right ) / m_scale;
	m_height = static_cast< float >( rc.bottom ) / m_scale;
	if( m_width < 200.0f || m_height < 200.0f )
		return;

	const float topHeight = 60.0f;
	const float sideWidth = std::clamp( m_width * 0.20f, 232.0f, 268.0f );
	const float transportHeight = 118.0f;

	m_topBar = { 0.0f, 0.0f, m_width, topHeight };
	m_sideBar = { 0.0f, topHeight, sideWidth, m_height - transportHeight };
	m_canvas = { sideWidth, topHeight, m_width, m_height - transportHeight };
	m_transport = { 0.0f, m_height - transportHeight, m_width, m_height };

	const float pad = 16.0f;
	m_navArea = { 10.0f, m_topBar.b + 14.0f, sideWidth - 10.0f, m_topBar.b + 14.0f + 4.0f * 34.0f };
	m_navRects.clear();
	for( int i = 0; i < 4; ++i )
	{
		const float y = m_navArea.t + i * 34.0f;
		m_navRects.push_back( { m_navArea.l, y, m_navArea.r, y + 30.0f } );
	}

	const float footerHeight = 62.0f;
	m_footerArea = { 0.0f, m_sideBar.b - footerHeight, sideWidth, m_sideBar.b };
	m_generateButton = { pad, m_footerArea.t - 58.0f, sideWidth - pad, m_footerArea.t - 12.0f };
	m_panelArea = { pad, m_navArea.b + 16.0f, sideWidth - pad, m_generateButton.t - 14.0f };

	// Origin panel.
	m_pathBox = { m_panelArea.l, m_panelArea.t + 18.0f, m_panelArea.r, m_panelArea.t + 70.0f };
	const float halfWidth = ( m_panelArea.w() - 8.0f ) * 0.5f;
	m_detectButton = { m_panelArea.l, m_pathBox.b + 8.0f, m_panelArea.r, m_pathBox.b + 42.0f };
	m_browseButton = { m_panelArea.l, m_detectButton.b + 6.0f, m_panelArea.r, m_detectButton.b + 40.0f };

	// Sequences panel.
	m_chips.clear();
	{
		const float gap = 4.0f;
		const float chipWidth = ( m_panelArea.w() - gap ) * 0.5f;
		const float chipHeight = 26.0f;
		const char* ids[ 8 ] = { "rows", "cols", "diag", "mirror", "shuffle", "fill", "custom", "all" };
		const wchar_t* labels[ 8 ] = { L"Linhas", L"Colunas", L"Diagonal", L"Zigue-zague",
									   L"Aleatório", L"Completo", L"Meus slices", L"Todas" };
		for( int i = 0; i < 8; ++i )
		{
			const int row = i / 2;
			const int column = i % 2;
			Chip chip;
			chip.id = ids[ i ];
			chip.label = labels[ i ];
			chip.rect = { m_panelArea.l + column * ( chipWidth + gap ),
						  m_panelArea.t + 18.0f + row * ( chipHeight + gap ),
						  m_panelArea.l + column * ( chipWidth + gap ) + chipWidth,
						  m_panelArea.t + 18.0f + row * ( chipHeight + gap ) + chipHeight };
			m_chips.push_back( chip );
		}
	}

	const float afterChips = m_panelArea.t + 18.0f + 4.0f * ( 26.0f + 4.0f );
	m_modeHelp = { m_panelArea.l, afterChips + 3.0f, m_panelArea.r, afterChips + 19.0f };
	m_gridBox = { m_panelArea.l, afterChips + 24.0f, m_panelArea.r, afterChips + 54.0f };
	m_manualButton = { m_panelArea.l, m_gridBox.b + 6.0f, m_panelArea.l + halfWidth, m_gridBox.b + 36.0f };
	m_clearButton = { m_panelArea.l + halfWidth + 8.0f, m_manualButton.t, m_panelArea.r, m_manualButton.b };
	m_flipRow = { m_panelArea.l, m_manualButton.b + 8.0f, m_panelArea.r, m_manualButton.b + 38.0f };
	m_flipSwitch = { m_flipRow.r - 42.0f, m_flipRow.t + 6.0f, m_flipRow.r, m_flipRow.t + 26.0f };

	// Output panel.
	m_outputPathBox = { m_panelArea.l, m_panelArea.t + 18.0f, m_panelArea.r, m_panelArea.t + 82.0f };
	m_changeOutputButton = { m_panelArea.l, m_outputPathBox.b + 8.0f, m_panelArea.r, m_outputPathBox.b + 42.0f };
	m_openFolderButton = { m_panelArea.l, m_changeOutputButton.b + 6.0f, m_panelArea.r, m_changeOutputButton.b + 40.0f };

	// Log panel.
	m_logArea = { m_panelArea.l, m_panelArea.t + 56.0f, m_panelArea.r, m_panelArea.b };

	// Canvas: tabs at the top, composition below.
	m_previewArea = { m_canvas.l + 28.0f, m_canvas.t + 58.0f, m_canvas.r - 28.0f, m_canvas.b - 22.0f };

	// Empty-state buttons, centered in the canvas.
	{
		const float emptyWidth = 226.0f;
		const float emptyHeight = 44.0f;
		const float emptyGap = 12.0f;
		const float total = emptyWidth * 2.0f + emptyGap;
		const float centerX = ( m_canvas.l + m_canvas.r ) * 0.5f;
		const float top = m_canvas.t + m_canvas.h() * 0.56f;
		m_emptyDetect = { centerX - total * 0.5f, top, centerX - total * 0.5f + emptyWidth, top + emptyHeight };
		m_emptyBrowse = { centerX + emptyGap * 0.5f, top, centerX + emptyGap * 0.5f + emptyWidth, top + emptyHeight };
	}

	// Transport.
	const float controlsY = m_transport.t + 16.0f;
	m_prevButton = { 24.0f, controlsY + 2.0f, 66.0f, controlsY + 34.0f };
	m_playButton = { 74.0f, controlsY - 3.0f, 122.0f, controlsY + 45.0f };
	m_nextButton = { 130.0f, controlsY + 2.0f, 172.0f, controlsY + 34.0f };
	m_loopChip = { 186.0f, controlsY + 4.0f, 252.0f, controlsY + 32.0f };
	m_prevSeqButton = { 264.0f, controlsY + 2.0f, 290.0f, controlsY + 34.0f };
	m_nextSeqButton = { 294.0f, controlsY + 2.0f, 320.0f, controlsY + 34.0f };
	m_resetButton = { 328.0f, controlsY + 2.0f, 354.0f, controlsY + 34.0f };
	m_seqNamePill = { 366.0f, controlsY + 4.0f, 586.0f, controlsY + 32.0f };
	m_track = { 24.0f, m_transport.t + 64.0f, m_width - 24.0f, m_transport.t + 68.0f };

	// Top bar pills.
	const std::wstring version = L"v0.3.1";
	const float versionWidth = TextWidth( version, m_fmtTiny.Get() ) + 30.0f;
	m_versionPill = { m_width - 22.0f - versionWidth, 18.0f, m_width - 22.0f, 42.0f };
	const float statusWidth = std::min( 250.0f, TextWidth( m_statusText, m_fmtTiny.Get() ) + 40.0f );
	m_statusPill = { m_versionPill.l - 10.0f - statusWidth, 18.0f, m_versionPill.l - 10.0f, 42.0f };

	RecomputeTabs();
	RecomputeStepButtons();
}

void StudioApp::RecomputeTabs()
{
	m_tabRects.clear();
	if( !m_fmtTiny || m_canvas.w() <= 0.0f )
		return;

	float x = m_canvas.l + 28.0f;
	const float y = m_canvas.t + 20.0f;
	for( const auto& sequence : m_build.data.sequences )
	{
		const std::wstring name = SequenceLabel( sequence.name );
		const float width = TextWidth( name, m_fmtTiny.Get() ) + 22.0f;
		if( x + width > m_canvas.r - 28.0f )
			break;
		m_tabRects.push_back( { x, y, x + width, y + 26.0f } );
		x += width + 6.0f;
	}
}

void StudioApp::RecomputeStepButtons()
{
	m_stepButtons.clear();
	const int count = CurrentStepCount();
	if( count <= 0 || m_track.w() <= 0.0f )
		return;

	const float gap = count > 40 ? 2.0f : ( count > 16 ? 3.0f : 4.0f );
	float width = ( m_track.w() - gap * ( count - 1 ) ) / static_cast< float >( count );
	width = std::max( 6.0f, width );

	float x = m_track.l;
	const float y = m_transport.t + 78.0f;
	for( int i = 0; i < count; ++i )
	{
		m_stepButtons.push_back( { x, y, x + width, y + 30.0f } );
		x += width + gap;
	}
}

std::filesystem::path StudioApp::DocumentsPath() const
{
	wchar_t buffer[ 32768 ] = {};
	const DWORD length = GetEnvironmentVariableW( L"USERPROFILE", buffer, 32768 );
	if( length > 0 )
		return std::filesystem::path( buffer ) / L"Documents";
	return std::filesystem::current_path();
}

std::filesystem::path StudioApp::ConfigPath() const
{
	wchar_t buffer[ 32768 ] = {};
	const DWORD length = GetEnvironmentVariableW( L"APPDATA", buffer, 32768 );
	if( length == 0 )
		return {};
	return std::filesystem::path( buffer ) / L"SliceChaser" / L"studio.ini";
}

void StudioApp::LoadConfig()
{
	const std::filesystem::path path = ConfigPath();
	if( path.empty() )
		return;

	std::ifstream file( path );
	if( !file )
		return;

	std::string line;
	bool firstLine = true;
	while( std::getline( file, line ) )
	{
		if( firstLine )
		{
			firstLine = false;
			if( line.size() >= 3 && static_cast< unsigned char >( line[ 0 ] ) == 0xEF &&
				static_cast< unsigned char >( line[ 1 ] ) == 0xBB &&
				static_cast< unsigned char >( line[ 2 ] ) == 0xBF )
			{
				line.erase( 0, 3 );
			}
		}

		const size_t separator = line.find( '=' );
		if( separator == std::string::npos )
			continue;
		const std::string key = line.substr( 0, separator );
		const std::string value = line.substr( separator + 1 );

		if( key == "input" )
			m_input = std::filesystem::u8path( value );
		else if( key == "output" )
			m_output = std::filesystem::u8path( value );
		else if( key == "manual" )
			m_manual = std::filesystem::u8path( value );
		else if( key == "mode" )
			m_options.mode = value;
		else if( key == "all" )
			m_options.allModes = value == "1";
		else if( key == "flip" )
			m_options.flipY = value == "1";
		else if( key == "gridRows" )
			m_options.gridRows = parseInt( value, 0 );
		else if( key == "gridCols" )
			m_options.gridCols = parseInt( value, 0 );
		else if( key == "panel" )
		{
			const int panel = parseInt( value, 1 );
			m_panel = static_cast< Panel >( std::clamp( panel, 0, 3 ) );
		}
		else if( key == "custom" )
		{
			m_options.customSteps.clear();
			std::stringstream stepsStream( value );
			std::string stepText;
			while( std::getline( stepsStream, stepText, ';' ) )
			{
				std::vector< std::string > step;
				std::stringstream idsStream( stepText );
				std::string id;
				while( std::getline( idsStream, id, '|' ) )
					if( !id.empty() )
						step.push_back( id );
				m_options.customSteps.push_back( std::move( step ) );
			}
		}
	}
	m_options.manual = m_manual;
}

void StudioApp::SaveConfig()
{
	const std::filesystem::path path = ConfigPath();
	if( path.empty() )
		return;

	std::error_code ec;
	std::filesystem::create_directories( path.parent_path(), ec );

	std::ofstream file( path, std::ios::trunc );
	if( !file )
		return;

	file << "input=" << m_input.u8string() << "\n";
	file << "output=" << m_output.u8string() << "\n";
	file << "manual=" << m_manual.u8string() << "\n";
	file << "mode=" << m_options.mode << "\n";
	file << "all=" << ( m_options.allModes ? "1" : "0" ) << "\n";
	file << "flip=" << ( m_options.flipY ? "1" : "0" ) << "\n";
	file << "gridRows=" << m_options.gridRows << "\n";
	file << "gridCols=" << m_options.gridCols << "\n";
	file << "panel=" << static_cast< int >( m_panel ) << "\n";
	file << "custom=";
	for( size_t step = 0; step < m_options.customSteps.size(); ++step )
	{
		if( step > 0 )
			file << ';';
		for( size_t i = 0; i < m_options.customSteps[ step ].size(); ++i )
		{
			if( i > 0 )
				file << '|';
			file << m_options.customSteps[ step ][ i ];
		}
	}
	file << "\n";
}

void StudioApp::Log( const std::wstring& text, int kind )
{
	LogLine line;
	line.text = text;
	line.kind = kind;
	m_log.push_back( std::move( line ) );
	if( m_log.size() > 200 )
		m_log.erase( m_log.begin() );
	m_logScroll = 0;
	if( m_panel == Panel::Log && m_hwnd )
		InvalidateRect( m_hwnd, nullptr, FALSE );
}

void StudioApp::SetStatus( const std::wstring& text, Status status )
{
	m_statusText = text;
	m_status = status;

	if( m_versionPill.w() > 0.0f )
	{
		const float statusWidth = std::min( 250.0f, TextWidth( m_statusText, m_fmtTiny.Get() ) + 40.0f );
		m_statusPill = { m_versionPill.l - 10.0f - statusWidth, 18.0f, m_versionPill.l - 10.0f, 42.0f };
	}
	if( m_hwnd )
		InvalidateRect( m_hwnd, nullptr, FALSE );
}

void StudioApp::AutoDetect()
{
	const std::filesystem::path detected = chaser::resolveArenaSetup( DocumentsPath() );
	if( detected.empty() )
	{
		Log( L"Advanced Output não encontrado em Documents\\Resolume Arena.", 2 );
		Log( L"Use os botões no centro da tela ou arraste o .xml.", 3 );
		SetStatus( L"Não encontrado", Status::Error );
		InvalidateRect( m_hwnd, nullptr, FALSE );
		return;
	}
	LoadInput( detected );
}

void StudioApp::BrowseInput()
{
	wchar_t buffer[ 32768 ] = {};
	OPENFILENAMEW dialog = {};
	dialog.lStructSize = sizeof( dialog );
	dialog.hwndOwner = m_hwnd;
	dialog.lpstrFile = buffer;
	dialog.nMaxFile = 32768;
	dialog.lpstrTitle = L"Escolher arquivo do Resolume";
	dialog.lpstrFilter = L"Advanced Output (*.xml)\0*.xml\0Todos os arquivos (*.*)\0*.*\0\0";
	dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

	std::wstring initial = m_input.parent_path().wstring();
	if( !initial.empty() )
		dialog.lpstrInitialDir = initial.c_str();

	if( GetOpenFileNameW( &dialog ) )
		LoadInput( buffer );
}

void StudioApp::BrowseManual()
{
	wchar_t buffer[ 32768 ] = {};
	OPENFILENAMEW dialog = {};
	dialog.lStructSize = sizeof( dialog );
	dialog.hwndOwner = m_hwnd;
	dialog.lpstrFile = buffer;
	dialog.nMaxFile = 32768;
	dialog.lpstrTitle = L"Escolher lista de passos (.txt)";
	dialog.lpstrFilter = L"Texto (*.txt)\0*.txt\0Todos os arquivos (*.*)\0*.*\0\0";
	dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

	if( GetOpenFileNameW( &dialog ) )
	{
		m_manual = buffer;
		m_options.manual = m_manual;
		m_options.mode = "manual";
		m_options.allModes = false;
		m_previewSeq = 0;
		ApplyOptions();
		Log( L"Arquivo manual: " + m_manual.wstring(), 3 );
	}
}

void StudioApp::BrowseOutput()
{
	wchar_t buffer[ 32768 ] = {};
	if( !m_output.empty() )
	{
		const std::wstring filename = m_output.filename().wstring();
		wcsncpy_s( buffer, filename.c_str(), _TRUNCATE );
	}

	OPENFILENAMEW dialog = {};
	dialog.lStructSize = sizeof( dialog );
	dialog.hwndOwner = m_hwnd;
	dialog.lpstrFile = buffer;
	dialog.nMaxFile = 32768;
	dialog.lpstrTitle = L"Salvar chaser.xml";
	dialog.lpstrFilter = L"Chaser XML (*.xml)\0*.xml\0Todos os arquivos (*.*)\0*.*\0\0";
	dialog.lpstrDefExt = L"xml";
	dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

	std::wstring initial = m_output.parent_path().wstring();
	if( !initial.empty() )
		dialog.lpstrInitialDir = initial.c_str();

	if( GetSaveFileNameW( &dialog ) )
	{
		std::error_code error;
		const std::filesystem::path absolute = std::filesystem::absolute( buffer, error );
		m_output = error ? std::filesystem::path( buffer ) : absolute;
		SaveConfig();
		InvalidateRect( m_hwnd, nullptr, FALSE );
	}
}

void StudioApp::LoadInput( const std::filesystem::path& path, bool quiet )
{
	chaser::Data data;
	std::string error;
	if( !chaser::loadArenaXml( path, data, error ) )
	{
		SetStatus( L"Falha ao ler", Status::Error );
		Log( L"Não foi possível ler: " + Widen( error ), 2 );
		Log( path.wstring(), 3 );
		if( quiet )
			Log( L"Clique em Detectar ou escolha outro arquivo.", 3 );
		std::error_code failedAbsoluteError;
		const std::filesystem::path failedAbsolute = std::filesystem::absolute( path, failedAbsoluteError );
		m_input = failedAbsoluteError ? path : failedAbsolute;
		m_panel = Panel::Origin;
		InvalidateRect( m_hwnd, nullptr, FALSE );
		return;
	}

	m_arena = std::move( data );
	m_hasArena = true;
	std::error_code absoluteError;
	const std::filesystem::path absolute = std::filesystem::absolute( path, absoluteError );
	m_input = absoluteError ? path : absolute;
	m_options.manual = m_manual;
	m_previewSeq = 0;
	m_step = 0.0f;
	Rebuild();
	m_panel = Panel::Sequences;

	Log( L"Arquivo carregado", 1 );
	Log( std::to_wstring( m_arena.slices.size() ) + L" slices  ·  " +
		 std::to_wstring( m_arena.width ) + L" × " + std::to_wstring( m_arena.height ), 3 );
	if( m_build.data.sequences.size() == 1 )
	{
		Log( SequenceLabel( m_build.data.sequences[ 0 ].name ) + L": " +
			 std::to_wstring( m_build.data.sequences[ 0 ].steps.size() ) + L" passos", 3 );
	}
	else
	{
		Log( std::to_wstring( m_build.data.sequences.size() ) + L" sequências geradas", 3 );
	}
	for( const auto& warning : m_build.warnings )
		Log( Widen( warning ), 4 );

	SetStatus( L"Arquivo carregado", Status::Ok );
	SaveConfig();
	InvalidateRect( m_hwnd, nullptr, FALSE );
}

void StudioApp::Rebuild()
{
	if( !m_hasArena )
	{
		m_build = chaser::BuildResult();
		RecomputeTabs();
		RecomputeStepButtons();
		return;
	}

	m_build = chaser::buildChaser( m_arena, m_options );
	if( m_previewSeq >= static_cast< int >( m_build.data.sequences.size() ) )
		m_previewSeq = 0;
	RecomputeTabs();
	RecomputeStepButtons();
}

void StudioApp::ApplyOptions()
{
	m_options.manual = m_manual;
	Rebuild();

	if( !m_gridFocused )
	{
		m_gridText = ( m_options.gridRows > 0 && m_options.gridCols > 0 )
			? std::to_wstring( m_options.gridRows ) + L"x" + std::to_wstring( m_options.gridCols )
			: L"";
	}

	if( m_hasArena && !m_build.data.sequences.empty() )
	{
		const auto& sequence = m_build.data.sequences[ static_cast< size_t >( m_previewSeq ) ];
		SetStatus( SequenceLabel( sequence.name ) + L" · " +
				   std::to_wstring( sequence.steps.size() ) + L" passos", Status::Info );
	}
	SaveConfig();
	InvalidateRect( m_hwnd, nullptr, FALSE );
}

void StudioApp::ToggleCustomSlice( const std::string& id )
{
	auto& steps = m_options.customSteps;
	auto step = std::find_if( steps.begin(), steps.end(), [ &id ]( const std::vector< std::string >& candidate ) {
		return std::find( candidate.begin(), candidate.end(), id ) != candidate.end();
	} );

	std::wstring label = Widen( id );
	for( const auto& slice : m_arena.slices )
	{
		if( slice.uniqueId == id )
		{
			label = Widen( slice.name.empty() ? slice.uniqueId : slice.name );
			break;
		}
	}

	if( step != steps.end() )
	{
		steps.erase( step );
		Log( L"Slice removido: " + label, 3 );
	}
	else
	{
		steps.push_back( { id } );
		Log( L"Slice adicionado: " + label, 1 );
	}

	m_options.mode = "custom";
	m_options.allModes = false;
	m_previewSeq = 0;
	m_step = steps.empty() ? 0.0f : static_cast< float >( steps.size() - 1 ) /
										  static_cast< float >( steps.size() );
	ApplyOptions();
}

void StudioApp::ClearCustomSlices()
{
	if( m_options.customSteps.empty() )
		return;

	m_options.customSteps.clear();
	m_options.mode = "custom";
	m_options.allModes = false;
	m_previewSeq = 0;
	m_step = 0.0f;
	ApplyOptions();
	Log( L"Seleção de slices limpa", 3 );
}

void StudioApp::ApplyGrid()
{
	if( m_gridText.empty() )
	{
		m_gridValid = true;
		m_options.gridRows = 0;
		m_options.gridCols = 0;
		Rebuild();
		InvalidateRect( m_hwnd, nullptr, FALSE );
		return;
	}

	const size_t separator = m_gridText.find( L'x' );
	if( separator == std::wstring::npos )
	{
		m_gridValid = false;
		InvalidateRect( m_hwnd, nullptr, FALSE );
		return;
	}

	try
	{
		const int rows = std::stoi( m_gridText.substr( 0, separator ) );
		const int columns = std::stoi( m_gridText.substr( separator + 1 ) );
		m_gridValid = rows > 0 && columns > 0 && rows <= 64 && columns <= 64;
		if( m_gridValid )
		{
			m_options.gridRows = rows;
			m_options.gridCols = columns;
			Rebuild();
		}
	}
	catch( ... )
	{
		m_gridValid = false;
	}
	InvalidateRect( m_hwnd, nullptr, FALSE );
}

void StudioApp::Generate()
{
	if( !m_hasArena )
	{
		SetStatus( L"Carregue um arquivo", Status::Error );
		Log( L"Carregue um arquivo do Resolume antes de gerar.", 2 );
		InvalidateRect( m_hwnd, nullptr, FALSE );
		return;
	}

	if( m_output.empty() )
		m_output = DocumentsPath() / L"SliceChaser" / L"chaser.xml";

	Rebuild();

	std::error_code ec;
	if( !m_output.parent_path().empty() )
		std::filesystem::create_directories( m_output.parent_path(), ec );

	std::string error;
	if( !chaser::saveChaserXml( m_output, m_build.data, error ) )
	{
		SetStatus( L"Erro ao gravar", Status::Error );
		Log( L"Falha ao gravar o chaser.xml", 2 );
		Log( Widen( error ), 3 );
		InvalidateRect( m_hwnd, nullptr, FALSE );
		return;
	}

	Log( L"chaser.xml gerado", 1 );
	Log( m_output.wstring(), 3 );
	Log( std::to_wstring( m_build.data.slices.size() ) + L" slices  ·  " +
		 std::to_wstring( m_build.data.sequences.size() ) + L" sequências", 3 );
	for( const auto& warning : m_build.warnings )
		Log( Widen( warning ), 4 );

	SetStatus( L"Gerado", Status::Ok );
	m_panel = Panel::Log;
	SaveConfig();
	InvalidateRect( m_hwnd, nullptr, FALSE );
}

void StudioApp::OpenOutputFolder()
{
	std::filesystem::path path = m_output;
	if( path.empty() )
		path = DocumentsPath() / L"SliceChaser" / L"chaser.xml";

	std::wstring arguments;
	if( std::filesystem::exists( path ) )
	{
		arguments = L"/select,\"" + path.wstring() + L"\"";
	}
	else
	{
		std::filesystem::path folder = path.parent_path();
		if( folder.empty() )
			folder = DocumentsPath();
		arguments = L"\"" + folder.wstring() + L"\"";
	}
	ShellExecuteW( m_hwnd, L"open", L"explorer.exe", arguments.c_str(), nullptr, SW_SHOWNORMAL );
}

const chaser::Sequence* StudioApp::CurrentSequence() const
{
	if( m_build.data.sequences.empty() )
		return nullptr;
	const int index = std::clamp( m_previewSeq, 0, static_cast< int >( m_build.data.sequences.size() ) - 1 );
	return &m_build.data.sequences[ static_cast< size_t >( index ) ];
}

int StudioApp::CurrentStepCount() const
{
	const chaser::Sequence* sequence = CurrentSequence();
	return sequence ? static_cast< int >( sequence->steps.size() ) : 0;
}

int StudioApp::CurrentStepIndex() const
{
	const int count = CurrentStepCount();
	if( count <= 0 )
		return 0;
	// Match the two-decimal Step readout, so a slider at "0.50" does not
	// visually sit on the previous step because of a sub-pixel difference.
	const float shown = std::round( m_step * 100.0f ) / 100.0f;
	return std::clamp( static_cast< int >( std::floor( shown * count ) ), 0, count - 1 );
}

std::wstring StudioApp::SequenceLabel( const std::string& name ) const
{
	if( name == "Rows" )
		return L"Linhas";
	if( name == "Cols" )
		return L"Colunas";
	if( name == "Diag" )
		return L"Diagonal";
	if( name == "Mirror" )
		return L"Zigue-zague";
	if( name == "Shuffle" )
		return L"Aleat\u00f3rio";
	if( name == "Fill" )
		return L"Completo";
	if( name == "Custom" )
		return L"Meus slices";
	if( name == "All" )
		return L"Todas";
	return Widen( name );
}

std::wstring StudioApp::ModeHelp() const
{
	if( m_options.allModes )
		return L"Gera as 6 sequências juntas.";
	if( m_options.mode == "rows" )
		return L"Uma linha por passo, da esquerda.";
	if( m_options.mode == "cols" )
		return L"Uma coluna por passo, de cima.";
	if( m_options.mode == "diag" )
		return L"Percorre os slices em diagonal.";
	if( m_options.mode == "mirror" )
		return L"Linhas alternando a direção.";
	if( m_options.mode == "shuffle" )
		return L"Ordem fixa embaralhada.";
	if( m_options.mode == "fill" )
		return L"Todos os slices de uma vez.";
	if( m_options.mode == "custom" )
		return L"Você escolhe clicando no canvas.";
	if( m_options.mode == "manual" )
		return L"Um passo por linha do .txt.";
	return L"Escolha como os slices serão percorridos.";
}

std::wstring StudioApp::HelpText() const
{
	switch( m_hot )
	{
	case Hot::Nav:
		return L"Troca entre arquivo, sequência, saída e mensagens.";
	case Hot::Detect:
		return L"Procura o preset ativo do Resolume.";
	case Hot::Browse:
		return L"Escolhe o arquivo do Advanced Output (.xml).";
	case Hot::Manual:
		return L"Carrega uma lista .txt com um slice por linha.";
	case Hot::Clear:
		return L"Apaga os slices escolhidos no modo Meus slices.";
	case Hot::ChangeOutput:
		return L"Escolhe onde salvar o chaser.xml.";
	case Hot::OpenFolder:
		return L"Abre a pasta do chaser.xml.";
	case Hot::Generate:
		return L"Gera o chaser.xml com a sequência atual.";
	case Hot::Grid:
		return L"Força uma grade: digite 4 ou 3x2.";
	case Hot::Flip:
		return L"Inverte o eixo Y se a origem estiver embaixo.";
	case Hot::Chip:
		if( m_hotChip >= 0 && m_hotChip < static_cast< int >( m_chips.size() ) )
		{
			const std::string& id = m_chips[ static_cast< size_t >( m_hotChip ) ].id;
			if( id == "rows" )
				return L"Linhas: uma linha por passo, da esquerda.";
			if( id == "cols" )
				return L"Colunas: uma coluna por passo, de cima.";
			if( id == "diag" )
				return L"Diagonal: percorre em diagonal.";
			if( id == "mirror" )
				return L"Zigue-zague: linhas alternando a direção.";
			if( id == "shuffle" )
				return L"Aleatório: ordem fixa embaralhada.";
			if( id == "fill" )
				return L"Completo: todos os slices de uma vez.";
			if( id == "custom" )
				return L"Meus slices: clique no canvas para escolher.";
			if( id == "all" )
				return L"Todas: gera as 6 sequências juntas.";
		}
		break;
	case Hot::Tab:
		return L"Mostra esta sequência no canvas.";
	case Hot::Slider:
		return L"Arraste para percorrer os passos.";
	case Hot::Preview:
		return L"Clique para adicionar ou remover este slice.";
	case Hot::Play:
		return L"Toca ou pausa a prévia.";
	case Hot::PrevStep:
		return L"Passo anterior.";
	case Hot::NextStep:
		return L"Próximo passo.";
	case Hot::PrevSeq:
		return L"Sequência anterior.";
	case Hot::NextSeq:
		return L"Próxima sequência.";
	case Hot::ResetStep:
		return L"Volta ao primeiro passo.";
	case Hot::StepButton:
		return L"Vai direto para este passo.";
	default:
		break;
	}

	if( !m_hasArena || m_build.data.slices.empty() )
		return L"Comece carregando o arquivo do Resolume.";
	if( !m_options.allModes && m_options.mode == "custom" )
	{
		if( m_options.customSteps.empty() )
			return L"Clique nos slices para montar sua sequência.";
		return L"Clique de novo num slice para removê-lo da sequência.";
	}
	return L"Dica: clique num slice para montar sua própria sequência.";
}

void StudioApp::SetStepFromX( float x )
{
	const float width = std::max( 1.0f, m_track.w() );
	m_step = std::clamp( ( x - m_track.l ) / width, 0.0f, 0.9999f );
	InvalidateRect( m_hwnd, nullptr, FALSE );
}

void StudioApp::SetPanel( Panel panel )
{
	if( m_panel == panel )
		return;
	m_panel = panel;
	if( m_panel != Panel::Sequences )
		m_gridFocused = false;
	InvalidateRect( m_hwnd, nullptr, FALSE );
}

void StudioApp::TogglePlayback()
{
	if( CurrentStepCount() <= 0 )
		return;

	m_playing = !m_playing;
	if( m_playing )
	{
		m_lastTick = GetTickCount64();
		SetTimer( m_hwnd, 1, 16, nullptr );
	}
	else
	{
		KillTimer( m_hwnd, 1 );
	}
	InvalidateRect( m_hwnd, nullptr, FALSE );
}

void StudioApp::StepBy( int delta )
{
	const int count = CurrentStepCount();
	if( count <= 0 )
		return;

	int index = CurrentStepIndex() + delta;
	index = ( index % count + count ) % count;
	SelectStep( index );
}

void StudioApp::SelectStep( int index )
{
	const int count = CurrentStepCount();
	if( count <= 0 )
		return;

	index = std::clamp( index, 0, count - 1 );
	m_step = ( static_cast< float >( index ) + 0.5f ) / static_cast< float >( count );
	InvalidateRect( m_hwnd, nullptr, FALSE );
}

void StudioApp::Paint()
{
	PAINTSTRUCT paint = {};
	BeginPaint( m_hwnd, &paint );

	if( CreateDeviceResources() )
	{
		m_target->BeginDraw();
		Draw();
		const HRESULT result = m_target->EndDraw();
		if( result == D2DERR_RECREATE_TARGET )
			DiscardDeviceResources();
	}

	EndPaint( m_hwnd, &paint );
}

