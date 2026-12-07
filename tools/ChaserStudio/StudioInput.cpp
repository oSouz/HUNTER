#include "StudioApp.h"

#include <windowsx.h>
#include <shellapi.h>

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace
{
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
}//End anonymous namespace

LRESULT CALLBACK StudioApp::WndProc( HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam )
{
	if( message == WM_NCCREATE )
	{
		auto* create = reinterpret_cast< CREATESTRUCTW* >( lparam );
		SetWindowLongPtrW( hwnd, GWLP_USERDATA, reinterpret_cast< LONG_PTR >( create->lpCreateParams ) );
		return TRUE;
	}

	auto* app = reinterpret_cast< StudioApp* >( GetWindowLongPtrW( hwnd, GWLP_USERDATA ) );
	if( app )
	{
		// WM_NCCALCSIZE and WM_GETMINMAXINFO can arrive before WM_CREATE, so
		// keep the handle available from the very first message.
		app->m_hwnd = hwnd;
		return app->Handle( message, wparam, lparam );
	}
	return DefWindowProcW( hwnd, message, wparam, lparam );
}

bool StudioApp::SliceAt( float x, float y, std::string* id ) const
{
	if( !m_hasArena || m_build.data.slices.empty() || !m_previewArea.contains( x, y ) )
		return false;

	const RectF composition = PreviewComposition();
	if( composition.w() <= 0.0f || composition.h() <= 0.0f || !composition.contains( x, y ) )
		return false;

	const float u = ( x - composition.l ) / composition.w();
	const float v = ( y - composition.t ) / composition.h();

	for( int i = static_cast< int >( m_build.data.slices.size() ) - 1; i >= 0; --i )
	{
		const auto& slice = m_build.data.slices[ static_cast< size_t >( i ) ];
		const auto& shape = slice.shape();
		if( shape.size() >= 3 && pointInPolygon( u, v, shape ) )
		{
			if( id )
				*id = slice.uniqueId;
			return true;
		}
	}
	return false;
}

void StudioApp::UpdateHover( float x, float y )
{
	Hot hot = Hot::None;
	int chip = -1;
	int tab = -1;
	std::string sliceId;

	if( m_generateButton.contains( x, y ) )
		hot = Hot::Generate;
	else if( m_detectButton.contains( x, y ) )
		hot = Hot::Detect;
	else if( m_browseButton.contains( x, y ) )
		hot = Hot::Browse;
	else if( m_manualButton.contains( x, y ) )
		hot = Hot::Manual;
	else if( !m_options.allModes && m_options.mode == "custom" && m_clearButton.contains( x, y ) )
		hot = Hot::Clear;
	else if( m_changeOutputButton.contains( x, y ) )
		hot = Hot::ChangeOutput;
	else if( m_openFolderButton.contains( x, y ) )
		hot = Hot::OpenFolder;
	else if( m_flipRow.contains( x, y ) )
		hot = Hot::Flip;
	else if( m_gridBox.contains( x, y ) )
		hot = Hot::Grid;
	else
	{
		for( size_t i = 0; i < m_chips.size(); ++i )
		{
			if( m_chips[ i ].rect.contains( x, y ) )
			{
				hot = Hot::Chip;
				chip = static_cast< int >( i );
				break;
			}
		}
		if( hot == Hot::None )
		{
			for( size_t i = 0; i < m_tabRects.size(); ++i )
			{
				if( m_tabRects[ i ].contains( x, y ) )
				{
					hot = Hot::Tab;
					tab = static_cast< int >( i );
					break;
				}
			}
		}
		if( hot == Hot::None )
		{
			const RectF sliderHit = { m_slider.l, m_slider.t - 10.0f, m_slider.r, m_slider.b + 10.0f };
			if( sliderHit.contains( x, y ) )
				hot = Hot::Slider;
		}
		if( hot == Hot::None && SliceAt( x, y, &sliceId ) )
			hot = Hot::Preview;
	}

	m_hot = hot;
	m_hotChip = chip;
	m_hotTab = tab;
	m_hotSlice = sliceId;
}

LRESULT StudioApp::Handle( UINT message, WPARAM wparam, LPARAM lparam )
{
	switch( message )
	{
	case WM_ERASEBKGND:
		return 1;

	case WM_PAINT:
		Paint();
		return 0;

	case WM_SIZE:
	{
		m_dpi = GetDpiForWindow( m_hwnd );
		if( m_dpi == 0 )
			m_dpi = 96;
		m_scale = static_cast< float >( m_dpi ) / 96.0f;

		const UINT width = LOWORD( lparam );
		const UINT height = HIWORD( lparam );
		if( m_target && width > 0 && height > 0 )
			m_target->Resize( D2D1::SizeU( width, height ) );

		UpdateLayout();
		InvalidateRect( m_hwnd, nullptr, FALSE );
		return 0;
	}

	case WM_DPICHANGED:
	{
		m_dpi = HIWORD( wparam );
		if( m_dpi == 0 )
			m_dpi = 96;
		m_scale = static_cast< float >( m_dpi ) / 96.0f;

		auto* suggested = reinterpret_cast< RECT* >( lparam );
		SetWindowPos( m_hwnd, nullptr, suggested->left, suggested->top,
					  suggested->right - suggested->left, suggested->bottom - suggested->top,
					  SWP_NOZORDER | SWP_NOACTIVATE );
		DiscardDeviceResources();
		UpdateLayout();
		InvalidateRect( m_hwnd, nullptr, FALSE );
		return 0;
	}

	case WM_GETMINMAXINFO:
	{
		auto* info = reinterpret_cast< MINMAXINFO* >( lparam );
		UINT dpi = m_hwnd ? GetDpiForWindow( m_hwnd ) : 96;
		if( dpi == 0 )
			dpi = 96;
		const float scale = static_cast< float >( dpi ) / 96.0f;
		info->ptMinTrackSize.x = static_cast< LONG >( 1150.0f * scale );
		info->ptMinTrackSize.y = static_cast< LONG >( 860.0f * scale );
		return 0;
	}

	case WM_MOUSEMOVE:
	{
		const float x = static_cast< float >( GET_X_LPARAM( lparam ) ) / m_scale;
		const float y = static_cast< float >( GET_Y_LPARAM( lparam ) ) / m_scale;

		const Hot oldHot = m_hot;
		const int oldChip = m_hotChip;
		const int oldTab = m_hotTab;
		UpdateHover( x, y );

		if( m_dragSlider )
			SetStepFromX( x );
		else if( oldHot != m_hot || oldChip != m_hotChip || oldTab != m_hotTab )
			InvalidateRect( m_hwnd, nullptr, FALSE );

		TRACKMOUSEEVENT track = { sizeof( track ), TME_LEAVE, m_hwnd, 0 };
		TrackMouseEvent( &track );
		return 0;
	}

	case WM_MOUSELEAVE:
		m_hot = Hot::None;
		m_hotChip = -1;
		m_hotTab = -1;
		m_hotSlice.clear();
		InvalidateRect( m_hwnd, nullptr, FALSE );
		return 0;

	case WM_LBUTTONDOWN:
	{
		SetFocus( m_hwnd );
		const float x = static_cast< float >( GET_X_LPARAM( lparam ) ) / m_scale;
		const float y = static_cast< float >( GET_Y_LPARAM( lparam ) ) / m_scale;
		UpdateHover( x, y );

		// In the preview, clicking a slice builds the Custom sequence directly.
		std::string previewSlice;
		if( SliceAt( x, y, &previewSlice ) )
		{
			ToggleCustomSlice( previewSlice );
			return 0;
		}

		switch( m_hot )
		{
		case Hot::Generate:
			Generate();
			break;

		case Hot::Detect:
			AutoDetect();
			break;

		case Hot::Browse:
			BrowseInput();
			break;

		case Hot::Manual:
			BrowseManual();
			break;

		case Hot::Clear:
			ClearCustomSlices();
			break;

		case Hot::ChangeOutput:
			BrowseOutput();
			break;

		case Hot::OpenFolder:
			OpenOutputFolder();
			break;

		case Hot::Grid:
			m_gridFocused = true;
			InvalidateRect( m_hwnd, nullptr, FALSE );
			break;

		case Hot::Flip:
			m_options.flipY = !m_options.flipY;
			ApplyOptions();
			break;

		case Hot::Chip:
			if( m_hotChip >= 0 && m_hotChip < static_cast< int >( m_chips.size() ) )
			{
				const Chip& chip = m_chips[ static_cast< size_t >( m_hotChip ) ];
				if( chip.id == "all" )
				{
					m_options.allModes = true;
				}
				else
				{
					m_options.allModes = false;
					m_options.mode = chip.id;
				}
				m_previewSeq = 0;
				ApplyOptions();
				if( chip.id == "custom" && m_options.customSteps.empty() )
					Log( L"Clique nos slices da prévia, na ordem do chase.", 3 );
			}
			break;

		case Hot::Tab:
			if( m_hotTab >= 0 && m_hotTab < static_cast< int >( m_build.data.sequences.size() ) )
			{
				m_previewSeq = m_hotTab;
				m_step = 0.0f;
				InvalidateRect( m_hwnd, nullptr, FALSE );
			}
			break;

		case Hot::Slider:
			m_dragSlider = true;
			SetCapture( m_hwnd );
			SetStepFromX( x );
			break;

		default:
			m_gridFocused = false;
			InvalidateRect( m_hwnd, nullptr, FALSE );
			break;
		}
		return 0;
	}

	case WM_LBUTTONUP:
		if( m_dragSlider )
		{
			m_dragSlider = false;
			ReleaseCapture();
		}
		return 0;

	case WM_MOUSEWHEEL:
	{
		POINT point = { GET_X_LPARAM( lparam ), GET_Y_LPARAM( lparam ) };
		ScreenToClient( m_hwnd, &point );
		const float x = static_cast< float >( point.x ) / m_scale;
		const float y = static_cast< float >( point.y ) / m_scale;

		if( m_logArea.contains( x, y ) )
		{
			const int lineHeight = 18;
			const int delta = GET_WHEEL_DELTA_WPARAM( wparam ) / WHEEL_DELTA;
			const int total = static_cast< int >( m_log.size() ) * lineHeight;
			const int maximum = std::max( 0, total - static_cast< int >( m_logArea.h() ) );
			m_logScroll = std::clamp( m_logScroll + delta * 3 * lineHeight, 0, maximum );
			InvalidateRect( m_hwnd, nullptr, FALSE );
			return 0;
		}
		break;
	}

	case WM_CHAR:
		if( m_gridFocused )
		{
			const wchar_t character = static_cast< wchar_t >( wparam );
			if( character == 8 )
			{
				if( !m_gridText.empty() )
				{
					m_gridText.pop_back();
					ApplyGrid();
				}
			}
			else if( character == 13 )
			{
				m_gridFocused = false;
				ApplyGrid();
				InvalidateRect( m_hwnd, nullptr, FALSE );
			}
			else if( character == 27 )
			{
				m_gridFocused = false;
				InvalidateRect( m_hwnd, nullptr, FALSE );
			}
			else if( ( character >= L'0' && character <= L'9' ) || character == L'x' || character == L'X' )
			{
				if( m_gridText.size() < 9 )
				{
					m_gridText.push_back( character == L'X' ? L'x' : character );
					ApplyGrid();
				}
			}
			return 0;
		}
		break;

	case WM_KEYDOWN:
		if( wparam == VK_RETURN )
		{
			if( m_gridFocused )
			{
				m_gridFocused = false;
				ApplyGrid();
			}
			else
			{
				Generate();
			}
			return 0;
		}
		if( wparam == VK_ESCAPE )
		{
			if( m_gridFocused )
			{
				m_gridFocused = false;
				m_gridText = ( m_options.gridRows > 0 && m_options.gridCols > 0 )
					? std::to_wstring( m_options.gridRows ) + L"x" + std::to_wstring( m_options.gridCols )
					: L"";
				InvalidateRect( m_hwnd, nullptr, FALSE );
			}
			return 0;
		}
		if( wparam == 'O' && ( GetKeyState( VK_CONTROL ) & 0x8000 ) )
		{
			BrowseInput();
			return 0;
		}
		break;

	case WM_DROPFILES:
	{
		HDROP drop = reinterpret_cast< HDROP >( wparam );
		wchar_t path[ 32768 ] = {};
		if( DragQueryFileW( drop, 0, path, 32768 ) > 0 )
		{
			const std::filesystem::path dropped( path );
			if( dropped.extension() == L".txt" )
			{
				m_manual = dropped;
				m_options.manual = dropped;
				m_options.mode = "manual";
				m_options.allModes = false;
				ApplyOptions();
				Log( L"Arquivo manual: " + dropped.wstring(), 3 );
			}
			else
			{
				LoadInput( dropped );
			}
		}
		DragFinish( drop );
		return 0;
	}

	case WM_SETCURSOR:
		if( LOWORD( lparam ) == HTCLIENT )
		{
			if( m_hot == Hot::Grid )
				SetCursor( LoadCursorW( nullptr, IDC_IBEAM ) );
			else if( m_hot != Hot::None )
				SetCursor( LoadCursorW( nullptr, IDC_HAND ) );
			else
				SetCursor( LoadCursorW( nullptr, IDC_ARROW ) );
			return TRUE;
		}
		break;

	case WM_CLOSE:
		SaveConfig();
		DestroyWindow( m_hwnd );
		return 0;

	case WM_DESTROY:
		PostQuitMessage( 0 );
		return 0;

	default:
		break;
	}

	return DefWindowProcW( m_hwnd, message, wparam, lparam );
}
