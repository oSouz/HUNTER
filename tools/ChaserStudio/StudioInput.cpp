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
	int nav = -1;
	int step = -1;
	std::string sliceId;

	const bool emptyState = !m_hasArena || m_build.data.slices.empty();
	if( emptyState && m_emptyDetect.contains( x, y ) )
	{
		hot = Hot::Detect;
	}
	else if( emptyState && m_emptyBrowse.contains( x, y ) )
	{
		hot = Hot::Browse;
	}
	else if( m_generateButton.contains( x, y ) )
	{
		hot = Hot::Generate;
	}
	else
	{
		for( size_t i = 0; i < m_navRects.size(); ++i )
		{
			if( m_navRects[ i ].contains( x, y ) )
			{
				hot = Hot::Nav;
				nav = static_cast< int >( i );
				break;
			}
		}
	}

	if( hot == Hot::None )
	{
		switch( m_panel )
		{
		case Panel::Origin:
			if( m_detectButton.contains( x, y ) )
				hot = Hot::Detect;
			else if( m_browseButton.contains( x, y ) )
				hot = Hot::Browse;
			break;

		case Panel::Sequences:
			for( size_t i = 0; i < m_chips.size(); ++i )
			{
				if( m_chips[ i ].rect.contains( x, y ) )
				{
					hot = Hot::Chip;
					chip = static_cast< int >( i );
					break;
				}
			}
			if( hot == Hot::None && m_gridBox.contains( x, y ) )
				hot = Hot::Grid;
			else if( hot == Hot::None && m_manualButton.contains( x, y ) )
				hot = Hot::Manual;
			else if( hot == Hot::None && m_clearButton.contains( x, y ) )
				hot = Hot::Clear;
			else if( hot == Hot::None && m_flipRow.contains( x, y ) )
				hot = Hot::Flip;
			break;

		case Panel::Output:
			if( m_changeOutputButton.contains( x, y ) )
				hot = Hot::ChangeOutput;
			else if( m_openFolderButton.contains( x, y ) )
				hot = Hot::OpenFolder;
			break;

		case Panel::Log:
			break;
		}
	}

	if( hot == Hot::None )
	{
		if( m_playButton.contains( x, y ) )
			hot = Hot::Play;
		else if( m_prevButton.contains( x, y ) )
			hot = Hot::PrevStep;
		else if( m_nextButton.contains( x, y ) )
			hot = Hot::NextStep;
		else if( m_prevSeqButton.contains( x, y ) )
			hot = Hot::PrevSeq;
		else if( m_nextSeqButton.contains( x, y ) )
			hot = Hot::NextSeq;
		else if( m_resetButton.contains( x, y ) )
			hot = Hot::ResetStep;
		else
		{
			for( size_t i = 0; i < m_stepButtons.size(); ++i )
			{
				if( m_stepButtons[ i ].contains( x, y ) )
				{
					hot = Hot::StepButton;
					step = static_cast< int >( i );
					break;
				}
			}
		}

		const RectF trackHit = { m_track.l, m_track.t - 8.0f, m_track.r, m_track.t + 12.0f };
		if( hot == Hot::None && trackHit.contains( x, y ) )
			hot = Hot::Slider;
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

	if( hot == Hot::None && SliceAt( x, y, &sliceId ) )
		hot = Hot::Preview;

	m_hot = hot;
	m_hotChip = chip;
	m_hotTab = tab;
	m_hotNav = nav;
	m_hotStep = step;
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
		info->ptMinTrackSize.x = static_cast< LONG >( 1120.0f * scale );
		info->ptMinTrackSize.y = static_cast< LONG >( 800.0f * scale );
		return 0;
	}

	case WM_MOUSEMOVE:
	{
		const float x = static_cast< float >( GET_X_LPARAM( lparam ) ) / m_scale;
		const float y = static_cast< float >( GET_Y_LPARAM( lparam ) ) / m_scale;

		const Hot oldHot = m_hot;
		const int oldChip = m_hotChip;
		const int oldTab = m_hotTab;
		const int oldNav = m_hotNav;
		const int oldStep = m_hotStep;
		UpdateHover( x, y );

		if( m_dragTrack )
			SetStepFromX( x );
		else if( m_dragSteps )
		{
			const int count = CurrentStepCount();
			if( count > 0 && m_track.w() > 0.0f )
			{
				const float t = std::clamp( ( x - m_track.l ) / m_track.w(), 0.0f, 0.9999f );
				SelectStep( static_cast< int >( t * count ) );
			}
		}
		else if( oldHot != m_hot || oldChip != m_hotChip || oldTab != m_hotTab ||
				 oldNav != m_hotNav || oldStep != m_hotStep )
		{
			InvalidateRect( m_hwnd, nullptr, FALSE );
		}

		TRACKMOUSEEVENT track = { sizeof( track ), TME_LEAVE, m_hwnd, 0 };
		TrackMouseEvent( &track );
		return 0;
	}

	case WM_MOUSELEAVE:
		m_hot = Hot::None;
		m_hotChip = -1;
		m_hotTab = -1;
		m_hotNav = -1;
		m_hotStep = -1;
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
		case Hot::Nav:
			if( m_hotNav >= 0 && m_hotNav < 4 )
				SetPanel( static_cast< Panel >( m_hotNav ) );
			break;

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
				m_step = 0.0f;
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
				RecomputeStepButtons();
				InvalidateRect( m_hwnd, nullptr, FALSE );
			}
			break;

		case Hot::Play:
			TogglePlayback();
			break;

		case Hot::PrevStep:
			StepBy( -1 );
			break;

		case Hot::NextStep:
			StepBy( 1 );
			break;

		case Hot::PrevSeq:
		case Hot::NextSeq:
		{
			const int count = static_cast< int >( m_build.data.sequences.size() );
			if( count > 0 )
			{
				m_previewSeq = ( m_previewSeq + ( m_hot == Hot::NextSeq ? 1 : -1 ) + count ) % count;
				m_step = 0.0f;
				RecomputeStepButtons();
				InvalidateRect( m_hwnd, nullptr, FALSE );
			}
			break;
		}

		case Hot::ResetStep:
			m_step = 0.0f;
			InvalidateRect( m_hwnd, nullptr, FALSE );
			break;

		case Hot::StepButton:
			if( m_hotStep >= 0 )
			{
				m_dragSteps = true;
				SetCapture( m_hwnd );
				SelectStep( m_hotStep );
			}
			break;

		case Hot::Slider:
			m_dragTrack = true;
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
		if( m_dragTrack || m_dragSteps )
		{
			m_dragTrack = false;
			m_dragSteps = false;
			ReleaseCapture();
		}
		return 0;

	case WM_TIMER:
		if( wparam == 1 )
		{
			if( !m_playing )
			{
				KillTimer( m_hwnd, 1 );
				return 0;
			}

			const ULONGLONG now = GetTickCount64();
			const float dt = std::min( 0.25f, static_cast< float >( now - m_lastTick ) / 1000.0f );
			m_lastTick = now;

			if( CurrentStepCount() <= 0 )
			{
				TogglePlayback();
				return 0;
			}

			m_step += dt / std::max( 0.05f, m_stepDuration );
			if( m_step >= 1.0f )
				m_step = std::fmod( m_step, 1.0f );
			InvalidateRect( m_hwnd, nullptr, FALSE );
		}
		return 0;

	case WM_MOUSEWHEEL:
	{
		POINT point = { GET_X_LPARAM( lparam ), GET_Y_LPARAM( lparam ) };
		ScreenToClient( m_hwnd, &point );
		const float x = static_cast< float >( point.x ) / m_scale;
		const float y = static_cast< float >( point.y ) / m_scale;

		if( m_panel == Panel::Log && m_logArea.contains( x, y ) )
		{
			const int lineHeight = 16;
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
			if( m_playing )
				TogglePlayback();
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
		if( wparam == VK_SPACE && !m_gridFocused )
		{
			TogglePlayback();
			return 0;
		}
		if( wparam == VK_LEFT && !m_gridFocused )
		{
			StepBy( -1 );
			return 0;
		}
		if( wparam == VK_RIGHT && !m_gridFocused )
		{
			StepBy( 1 );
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
				m_step = 0.0f;
				m_panel = Panel::Sequences;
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
		KillTimer( m_hwnd, 1 );
		PostQuitMessage( 0 );
		return 0;

	default:
		break;
	}

	return DefWindowProcW( m_hwnd, message, wparam, lparam );
}
