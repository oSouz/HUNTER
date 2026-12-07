#include "StudioApp.h"

#include <d2d1helper.h>

#include <algorithm>
#include <cmath>
#include <cwchar>

namespace
{
namespace Col
{
const D2D1_COLOR_F bg = D2D1::ColorF( 0x0B1622 );
const D2D1_COLOR_F panel = D2D1::ColorF( 0x0E1C2A );
const D2D1_COLOR_F panel2 = D2D1::ColorF( 0x102436 );
const D2D1_COLOR_F inset = D2D1::ColorF( 0x08121D );
const D2D1_COLOR_F field = D2D1::ColorF( 0x13293B );
const D2D1_COLOR_F hover = D2D1::ColorF( 0x18344A );
const D2D1_COLOR_F border = D2D1::ColorF( 0x1A3145 );
const D2D1_COLOR_F borderHi = D2D1::ColorF( 0x2C5069 );
const D2D1_COLOR_F text = D2D1::ColorF( 0xEAF3FA );
const D2D1_COLOR_F dim = D2D1::ColorF( 0x9FB3C6 );
const D2D1_COLOR_F muted = D2D1::ColorF( 0x6A8096 );
const D2D1_COLOR_F accent = D2D1::ColorF( 0x1EA7FF );
const D2D1_COLOR_F accent2 = D2D1::ColorF( 0x7FD4FF );
const D2D1_COLOR_F orange = D2D1::ColorF( 0xFF8A00 );
const D2D1_COLOR_F orange2 = D2D1::ColorF( 0xFFB347 );
const D2D1_COLOR_F blue = D2D1::ColorF( 0x0E4A6E );
const D2D1_COLOR_F blueHi = D2D1::ColorF( 0x166A9A );
const D2D1_COLOR_F green = D2D1::ColorF( 0x3DDC97 );
const D2D1_COLOR_F red = D2D1::ColorF( 0xFF6B7A );
const D2D1_COLOR_F amber = D2D1::ColorF( 0xFFC857 );
}//End namespace Col
}//End anonymous namespace

void StudioApp::FillRect( const RectF& rect, const D2D1_COLOR_F& color )
{
	m_brush->SetColor( color );
	m_target->FillRectangle( rect.d2d(), m_brush.Get() );
}

void StudioApp::FillRound( const RectF& rect, float radius, const D2D1_COLOR_F& color )
{
	m_brush->SetColor( color );
	m_target->FillRoundedRectangle( D2D1::RoundedRect( rect.d2d(), radius, radius ), m_brush.Get() );
}

void StudioApp::StrokeRound( const RectF& rect, float radius, const D2D1_COLOR_F& color, float width )
{
	m_brush->SetColor( color );
	m_target->DrawRoundedRectangle( D2D1::RoundedRect( rect.d2d(), radius, radius ), m_brush.Get(), width );
}

Microsoft::WRL::ComPtr< ID2D1LinearGradientBrush > StudioApp::Gradient( const RectF& rect,
																	   const D2D1_COLOR_F& from,
																	   const D2D1_COLOR_F& to )
{
	Microsoft::WRL::ComPtr< ID2D1LinearGradientBrush > brush;
	if( !m_target )
		return brush;

	D2D1_GRADIENT_STOP stops[ 2 ] = { { 0.0f, from }, { 1.0f, to } };
	Microsoft::WRL::ComPtr< ID2D1GradientStopCollection > collection;
	if( FAILED( m_target->CreateGradientStopCollection( stops, 2, &collection ) ) )
		return brush;

	const D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES properties = D2D1::LinearGradientBrushProperties(
		D2D1::Point2F( rect.l, rect.t ), D2D1::Point2F( rect.r, rect.b ) );
	m_target->CreateLinearGradientBrush( properties, collection.Get(), &brush );
	return brush;
}

Microsoft::WRL::ComPtr< ID2D1PathGeometry > StudioApp::Polygon( const std::vector< D2D1_POINT_2F >& points )
{
	Microsoft::WRL::ComPtr< ID2D1PathGeometry > geometry;
	if( points.size() < 3 || !m_d2d )
		return geometry;

	m_d2d->CreatePathGeometry( &geometry );
	Microsoft::WRL::ComPtr< ID2D1GeometrySink > sink;
	geometry->Open( &sink );
	sink->BeginFigure( points[ 0 ], D2D1_FIGURE_BEGIN_FILLED );
	sink->AddLines( points.data() + 1, static_cast< UINT32 >( points.size() - 1 ) );
	sink->EndFigure( D2D1_FIGURE_END_CLOSED );
	sink->Close();
	return geometry;
}

float StudioApp::TextWidth( const std::wstring& text, IDWriteTextFormat* format )
{
	if( !m_dwrite || !format || text.empty() )
		return 0.0f;

	Microsoft::WRL::ComPtr< IDWriteTextLayout > layout;
	if( FAILED( m_dwrite->CreateTextLayout( text.c_str(), static_cast< UINT32 >( text.size() ),
											format, 10000.0f, 1000.0f, &layout ) ) )
		return 0.0f;

	DWRITE_TEXT_METRICS metrics = {};
	layout->GetMetrics( &metrics );
	return metrics.widthIncludingTrailingWhitespace;
}

void StudioApp::DrawTextIn( const std::wstring& text, const RectF& rect, IDWriteTextFormat* format,
							const D2D1_COLOR_F& color )
{
	if( !m_target || !m_brush || !format || text.empty() )
		return;

	m_brush->SetColor( color );
	m_target->DrawText( text.c_str(), static_cast< UINT32 >( text.size() ), format,
						rect.d2d(), m_brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP );
}

void StudioApp::Draw()
{
	if( !m_target || !m_brush )
		return;

	DrawBackground();
	DrawTopBar();
	DrawSidebar();
	DrawCanvas();
	DrawTransport();
}

void StudioApp::DrawBackground()
{
	m_target->Clear( Col::bg );

	auto glow = [ this ]( float cx, float cy, float rx, float ry, const D2D1_COLOR_F& color, float alpha ) {
		D2D1_GRADIENT_STOP stops[ 2 ] = { { 0.0f, Alpha( color, alpha ) }, { 1.0f, Alpha( color, 0.0f ) } };
		Microsoft::WRL::ComPtr< ID2D1GradientStopCollection > collection;
		if( FAILED( m_target->CreateGradientStopCollection( stops, 2, &collection ) ) )
			return;
		const D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES properties = D2D1::RadialGradientBrushProperties(
			D2D1::Point2F( cx, cy ), D2D1::Point2F( 0.0f, 0.0f ), rx, ry );
		Microsoft::WRL::ComPtr< ID2D1RadialGradientBrush > brush;
		if( SUCCEEDED( m_target->CreateRadialGradientBrush( properties, collection.Get(), &brush ) ) )
			m_target->FillRectangle( D2D1::RectF( 0.0f, 0.0f, m_width, m_height ), brush.Get() );
	};

	glow( m_width * 0.42f, m_topBar.b, m_width * 0.55f, m_height * 0.55f, Col::accent, 0.05f );
	glow( m_width * 0.90f, m_height * 0.92f, m_width * 0.40f, m_height * 0.45f, Col::orange, 0.03f );

	FillRect( { 0.0f, m_topBar.b - 1.0f, m_width, m_topBar.b }, Col::border );
	FillRect( { m_sideBar.r - 1.0f, m_topBar.b, m_sideBar.r, m_transport.t }, Col::border );
	FillRect( { 0.0f, m_transport.t, m_width, m_transport.t + 1.0f }, Col::border );
}

void StudioApp::DrawTopBar()
{
	FillRect( m_topBar, Col::panel );

	const float sWidth = TextWidth( L"s", m_fmtBrand.Get() );
	DrawTextIn( L"s", { 22.0f, 6.0f, 200.0f, 42.0f }, m_fmtBrand.Get(), Col::accent );
	DrawTextIn( L"HUNTER", { 22.0f + sWidth, 6.0f, 420.0f, 42.0f }, m_fmtBrand.Get(), Col::text );
	const float brandRight = 22.0f + sWidth + TextWidth( L"HUNTER", m_fmtBrand.Get() );

	DrawTextIn( L"por SOUZ", { brandRight + 10.0f, 20.0f, brandRight + 96.0f, 40.0f },
				m_fmtTiny.Get(), Col::muted );

	auto infoChip = [ this ]( float x, const std::wstring& text, const D2D1_COLOR_F& color ) {
		const float width = TextWidth( text, m_fmtTiny.Get() ) + 22.0f;
		const RectF rect = { x, 19.0f, x + width, 41.0f };
		FillRound( rect, 11.0f, Col::panel2 );
		StrokeRound( rect, 11.0f, Col::border );
		DrawTextIn( text, { rect.l + 11.0f, rect.t, rect.r - 8.0f, rect.b }, m_fmtTiny.Get(), color );
		return rect.r + 8.0f;
	};

	float chipX = brandRight + 92.0f;
	if( m_hasArena )
	{
		chipX = infoChip( chipX, std::to_wstring( m_build.data.slices.size() ) + L" slices", Col::green );
		chipX = infoChip( chipX, std::to_wstring( m_build.data.width ) + L" × " +
								 std::to_wstring( m_build.data.height ), Col::dim );
	}
	else
	{
		chipX = infoChip( chipX, L"Nenhum arquivo", Col::muted );
	}

	const std::wstring fileName = m_input.empty() ? L"Nenhum arquivo carregado" : m_input.filename().wstring();
	const float fileLeft = chipX + 12.0f;
	const float fileRight = m_statusPill.l - 14.0f;
	if( fileRight > fileLeft + 40.0f )
	{
		DrawTextIn( fileName, { fileLeft, 18.0f, fileRight, 42.0f }, m_fmtSmall.Get(),
					m_input.empty() ? Col::muted : Col::dim );
	}

	DrawStatusPill( m_statusPill, m_statusText, m_status );

	const std::wstring version = L"v0.3.1";
	FillRound( m_versionPill, 11.0f, Col::panel2 );
	StrokeRound( m_versionPill, 11.0f, Col::border );
	DrawTextIn( version, { m_versionPill.l + 12.0f, m_versionPill.t, m_versionPill.r - 10.0f, m_versionPill.b },
				m_fmtTiny.Get(), Col::muted );
}

void StudioApp::DrawSidebar()
{
	FillRect( m_sideBar, Col::panel );
	DrawSidebarNav();

	switch( m_panel )
	{
	case Panel::Origin:
		DrawOriginPanel();
		break;
	case Panel::Sequences:
		DrawSequencesPanel();
		break;
	case Panel::Output:
		DrawOutputPanel();
		break;
	case Panel::Log:
		DrawLogPanel();
		break;
	}

	const bool enabled = m_hasArena;
	const bool hovered = m_hot == Hot::Generate && enabled;
	if( enabled )
	{
		FillRound( { m_generateButton.l - 2.0f, m_generateButton.t - 2.0f,
					 m_generateButton.r + 2.0f, m_generateButton.b + 2.0f },
				   10.0f, Alpha( Col::accent, 0.10f ) );
	}

	FillRound( m_generateButton, 8.0f,
			   enabled ? ( hovered ? Mix( Col::accent, D2D1::ColorF( 0xFFFFFF ), 0.10f ) : Col::accent )
					   : Col::field );
	if( !enabled )
		StrokeRound( m_generateButton, 8.0f, Col::border );

	DrawTextIn( enabled ? L"Gerar chaser.xml" : L"Carregue o arquivo primeiro",
				{ m_generateButton.l + 14.0f, m_generateButton.t,
				  m_generateButton.r - 28.0f, m_generateButton.b },
				m_fmtButtonSmall.Get(), enabled ? D2D1::ColorF( 0xFFFFFF ) : Col::muted );

	if( enabled )
	{
		m_brush->SetColor( D2D1::ColorF( 1.0f, 1.0f, 1.0f, 0.9f ) );
		const float x = m_generateButton.r - 18.0f;
		const float y = ( m_generateButton.t + m_generateButton.b ) * 0.5f;
		m_target->DrawLine( D2D1::Point2F( x - 2.0f, y - 4.0f ), D2D1::Point2F( x + 2.0f, y ), m_brush.Get(), 1.5f );
		m_target->DrawLine( D2D1::Point2F( x + 2.0f, y ), D2D1::Point2F( x - 2.0f, y + 4.0f ), m_brush.Get(), 1.5f );
	}

	FillRect( { 0.0f, m_footerArea.t, m_sideBar.r - 1.0f, m_footerArea.t + 1.0f }, Col::border );
	DrawSouzMark( m_footerArea );
}

void StudioApp::DrawSidebarNav()
{
	const wchar_t* labels[ 4 ] = { L"Origem", L"Sequências", L"Saída", L"Log" };
	for( int i = 0; i < 4 && i < static_cast< int >( m_navRects.size() ); ++i )
	{
		const RectF& rect = m_navRects[ static_cast< size_t >( i ) ];
		const bool selected = static_cast< int >( m_panel ) == i;
		const bool hovered = m_hot == Hot::Nav && m_hotNav == i;

		if( selected )
		{
			FillRound( rect, 6.0f, Alpha( Col::accent, 0.10f ) );
			FillRound( { rect.l, rect.t + 6.0f, rect.l + 3.0f, rect.b - 6.0f }, 1.5f, Col::accent );
		}
		else if( hovered )
		{
			FillRound( rect, 6.0f, Col::hover );
		}

		DrawTextIn( labels[ i ], { rect.l + 14.0f, rect.t, rect.r - 8.0f, rect.b }, m_fmtNav.Get(),
					selected ? Col::accent2 : ( hovered ? Col::text : Col::dim ) );
	}
}

void StudioApp::DrawOriginPanel()
{
	DrawTextIn( L"1 · ARQUIVO DO RESOLUME", { m_panelArea.l, m_panelArea.t, m_panelArea.r, m_panelArea.t + 16.0f },
				m_fmtCard.Get(), Col::muted );

	FillRound( m_pathBox, 8.0f, Col::inset );
	StrokeRound( m_pathBox, 8.0f, m_hasArena ? Col::borderHi : Col::border );

	const float dotY = m_pathBox.t + 22.0f;
	FillRound( { m_pathBox.l + 12.0f, dotY, m_pathBox.l + 18.0f, dotY + 6.0f }, 3.0f,
			   m_hasArena ? Col::green : ( m_input.empty() ? Col::muted : Col::red ) );

	if( m_input.empty() )
	{
		DrawTextIn( L"Nenhum arquivo ainda", { m_pathBox.l + 26.0f, m_pathBox.t + 5.0f,
										 m_pathBox.r - 10.0f, m_pathBox.t + 27.0f },
					m_fmtBody.Get(), Col::dim );
		DrawTextIn( L"Arraste o .xml aqui ou use os botões",
					{ m_pathBox.l + 26.0f, m_pathBox.t + 27.0f, m_pathBox.r - 10.0f, m_pathBox.t + 47.0f },
					m_fmtTiny.Get(), Col::muted );
	}
	else
	{
		DrawTextIn( m_input.filename().wstring(),
					{ m_pathBox.l + 26.0f, m_pathBox.t + 5.0f, m_pathBox.r - 10.0f, m_pathBox.t + 27.0f },
					m_fmtBody.Get(), Col::text );
		DrawTextIn( m_input.parent_path().wstring(),
					{ m_pathBox.l + 26.0f, m_pathBox.t + 27.0f, m_pathBox.r - 10.0f, m_pathBox.t + 47.0f },
					m_fmtTiny.Get(), Col::muted );
	}

	DrawIconButton( m_detectButton, L"Detectar automaticamente", m_hot == Hot::Detect, true );
	DrawIconButton( m_browseButton, L"Escolher arquivo .xml", m_hot == Hot::Browse );

	DrawTextIn( L"Atalho: Ctrl+O ou arraste um .xml",
				{ m_panelArea.l, m_browseButton.b + 8.0f, m_panelArea.r, m_browseButton.b + 26.0f },
				m_fmtTiny.Get(), Col::muted );
}

void StudioApp::DrawSequencesPanel()
{
	DrawTextIn( L"2 · COMO PERCORRER", { m_panelArea.l, m_panelArea.t, m_panelArea.r, m_panelArea.t + 16.0f },
				m_fmtCard.Get(), Col::muted );

	for( size_t i = 0; i < m_chips.size(); ++i )
	{
		const Chip& chip = m_chips[ i ];
		bool selected = false;
		if( chip.id == "all" )
			selected = m_options.allModes;
		else
			selected = !m_options.allModes && m_options.mode == chip.id;

		DrawChip( chip, selected, m_hot == Hot::Chip && m_hotChip == static_cast< int >( i ) );
	}

	DrawTextIn( ModeHelp(), m_modeHelp, m_fmtTiny.Get(), Col::dim );

	D2D1_COLOR_F gridBorder = ( m_hot == Hot::Grid ) ? Col::borderHi : Col::border;
	if( !m_gridValid )
		gridBorder = Col::red;
	else if( m_gridFocused )
		gridBorder = Col::accent;

	FillRound( m_gridBox, 6.0f, Col::inset );
	StrokeRound( m_gridBox, 6.0f, gridBorder );

	if( m_gridText.empty() )
	{
		DrawTextIn( L"grade opcional (ex.: 4 ou 3x2)",
					{ m_gridBox.l + 12.0f, m_gridBox.t, m_gridBox.r - 10.0f, m_gridBox.b },
					m_fmtTiny.Get(), Col::muted );
	}
	else
	{
		DrawTextIn( m_gridText, { m_gridBox.l + 12.0f, m_gridBox.t, m_gridBox.r - 10.0f, m_gridBox.b },
					m_fmtBody.Get(), m_gridValid ? Col::text : Col::red );
	}

	const bool custom = !m_options.allModes && m_options.mode == "custom";
	const std::wstring clearLabel = custom && !m_options.customSteps.empty()
		? L"Limpar (" + std::to_wstring( m_options.customSteps.size() ) + L")"
		: L"Limpar";
	DrawIconButton( m_manualButton, L"Lista manual", m_hot == Hot::Manual, m_options.mode == "manual" );
	DrawIconButton( m_clearButton, clearLabel, m_hot == Hot::Clear, custom );

	DrawTextIn( L"Inverter vertical", { m_flipRow.l, m_flipRow.t, m_flipSwitch.l - 10.0f, m_flipRow.t + 16.0f },
				m_fmtBody.Get(), Col::text );
	DrawTextIn( L"origem embaixo", { m_flipRow.l, m_flipRow.t + 15.0f, m_flipSwitch.l - 10.0f, m_flipRow.b },
				m_fmtTiny.Get(), Col::muted );
	DrawToggle( m_flipSwitch, m_options.flipY, m_hot == Hot::Flip );
}

void StudioApp::DrawOutputPanel()
{
	DrawTextIn( L"3 · ONDE SALVAR", { m_panelArea.l, m_panelArea.t, m_panelArea.r, m_panelArea.t + 16.0f },
				m_fmtCard.Get(), Col::muted );

	FillRound( m_outputPathBox, 8.0f, Col::inset );
	StrokeRound( m_outputPathBox, 8.0f, Col::border );

	const float dotY = m_outputPathBox.t + 22.0f;
	FillRound( { m_outputPathBox.l + 12.0f, dotY, m_outputPathBox.l + 18.0f, dotY + 6.0f }, 3.0f,
			   m_output.empty() ? Col::muted : Col::accent );

	if( m_output.empty() )
	{
		DrawTextIn( L"(local padrão)", { m_outputPathBox.l + 26.0f, m_outputPathBox.t + 5.0f,
								   m_outputPathBox.r - 10.0f, m_outputPathBox.t + 27.0f },
					m_fmtBody.Get(), Col::muted );
		DrawTextIn( L"Documents\\SliceChaser\\chaser.xml",
					{ m_outputPathBox.l + 26.0f, m_outputPathBox.t + 27.0f,
					  m_outputPathBox.r - 10.0f, m_outputPathBox.t + 49.0f },
					m_fmtTiny.Get(), Col::muted );
	}
	else
	{
		DrawTextIn( m_output.filename().wstring(),
					{ m_outputPathBox.l + 26.0f, m_outputPathBox.t + 5.0f,
					  m_outputPathBox.r - 10.0f, m_outputPathBox.t + 27.0f },
					m_fmtBody.Get(), Col::text );
		DrawTextIn( m_output.parent_path().wstring(),
					{ m_outputPathBox.l + 26.0f, m_outputPathBox.t + 27.0f,
					  m_outputPathBox.r - 10.0f, m_outputPathBox.t + 49.0f },
					m_fmtTiny.Get(), Col::muted );
	}

	DrawIconButton( m_changeOutputButton, L"Alterar local", m_hot == Hot::ChangeOutput );
	DrawIconButton( m_openFolderButton, L"Abrir pasta", m_hot == Hot::OpenFolder );

	DrawTextIn( L"O plugin relê o arquivo quando ele muda.",
				{ m_panelArea.l, m_openFolderButton.b + 10.0f, m_panelArea.r, m_openFolderButton.b + 28.0f },
				m_fmtTiny.Get(), Col::muted );
	DrawTextIn( L"No Resolume, use Reload para forçar.",
				{ m_panelArea.l, m_openFolderButton.b + 26.0f, m_panelArea.r, m_openFolderButton.b + 44.0f },
				m_fmtTiny.Get(), Col::muted );
}

void StudioApp::DrawLogPanel()
{
	DrawTextIn( L"MENSAGENS", { m_panelArea.l, m_panelArea.t, m_panelArea.r, m_panelArea.t + 16.0f },
				m_fmtCard.Get(), Col::muted );

	DrawStatusPill( { m_panelArea.l, m_panelArea.t + 18.0f, m_panelArea.r, m_panelArea.t + 44.0f },
				   m_statusText, m_status );

	FillRound( m_logArea, 8.0f, Col::inset );
	StrokeRound( m_logArea, 8.0f, Col::border );

	const RectF textArea = { m_logArea.l + 10.0f, m_logArea.t + 8.0f,
							 m_logArea.r - 12.0f, m_logArea.b - 8.0f };

	if( m_log.empty() )
	{
		DrawTextIn( L"Sem eventos.", textArea, m_fmtMono.Get(), Col::muted );
		return;
	}

	const int lineHeight = 16;
	const int total = static_cast< int >( m_log.size() ) * lineHeight;
	const int viewHeight = static_cast< int >( textArea.h() );
	const int maximum = std::max( 0, total - viewHeight );
	m_logScroll = std::clamp( m_logScroll, 0, maximum );

	float startY = textArea.t;
	if( total > viewHeight )
		startY = textArea.b - static_cast< float >( total ) + static_cast< float >( m_logScroll );

	m_target->PushAxisAlignedClip( textArea.d2d(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE );
	for( size_t i = 0; i < m_log.size(); ++i )
	{
		const float y = startY + static_cast< float >( i ) * lineHeight;
		if( y + lineHeight < textArea.t || y > textArea.b )
			continue;

		D2D1_COLOR_F color = Col::dim;
		switch( m_log[ i ].kind )
		{
		case 1:
			color = Col::green;
			break;
		case 2:
			color = Col::red;
			break;
		case 3:
			color = Col::muted;
			break;
		case 4:
			color = Col::amber;
			break;
		default:
			break;
		}

		FillRound( { textArea.l + 1.0f, y + 7.0f, textArea.l + 5.0f, y + 11.0f }, 2.0f, color );
		DrawTextIn( m_log[ i ].text, { textArea.l + 12.0f, y, textArea.r, y + lineHeight },
					m_fmtMono.Get(), color );
	}
	m_target->PopAxisAlignedClip();

	if( total > viewHeight && maximum > 0 )
	{
		const float trackHeight = textArea.h();
		const float thumbHeight = std::max( 20.0f, trackHeight * static_cast< float >( viewHeight ) / static_cast< float >( total ) );
		const float progress = 1.0f - static_cast< float >( m_logScroll ) / static_cast< float >( maximum );
		const float thumbY = textArea.t + ( trackHeight - thumbHeight ) * progress;
		FillRound( { textArea.r - 2.0f, thumbY, textArea.r, thumbY + thumbHeight }, 1.0f,
				   Alpha( Col::accent, 0.45f ) );
	}
}

void StudioApp::DrawSouzMark( const RectF& area )
{
	float x = area.l + 20.0f;
	const std::wstring logo = L"SOUZ";
	for( wchar_t character : logo )
	{
		const std::wstring letter( 1, character );
		DrawTextIn( letter, { x, area.t + 5.0f, x + 40.0f, area.t + 34.0f },
					m_fmtLogo.Get(), Alpha( Col::text, 0.94f ) );
		x += TextWidth( letter, m_fmtLogo.Get() ) + 2.5f;
	}

	// Orange terminal mark, reading as part of the wordmark instead of a bar.
	FillRound( { x + 1.0f, area.t + 25.0f, x + 8.0f, area.t + 32.0f }, 1.5f, Col::orange );

	DrawTextIn( L"sHUNTER  ·  v0.3.1", { area.l + 20.0f, area.t + 38.0f, area.r - 16.0f, area.t + 56.0f },
				m_fmtTiny.Get(), Col::muted );
}

void StudioApp::DrawTransport()
{
	FillRect( m_transport, Col::panel );

	auto chevron = [ this ]( const RectF& rect, bool left, const D2D1_COLOR_F& color, float size ) {
		m_brush->SetColor( color );
		const float cx = ( rect.l + rect.r ) * 0.5f;
		const float cy = ( rect.t + rect.b ) * 0.5f;
		const float dx = left ? size : -size;
		m_target->DrawLine( D2D1::Point2F( cx + dx, cy - size * 1.4f ),
							D2D1::Point2F( cx - dx, cy ), m_brush.Get(), 1.7f );
		m_target->DrawLine( D2D1::Point2F( cx - dx, cy ),
							D2D1::Point2F( cx + dx, cy + size * 1.4f ), m_brush.Get(), 1.7f );
	};

	auto resetIcon = [ this ]( const RectF& rect, const D2D1_COLOR_F& color ) {
		if( !m_d2d )
			return;

		const float cx = ( rect.l + rect.r ) * 0.5f;
		const float cy = ( rect.t + rect.b ) * 0.5f;
		const float radius = 6.2f;
		const float startAngle = -0.35f;
		const float endAngle = -1.75f;

		Microsoft::WRL::ComPtr< ID2D1PathGeometry > path;
		if( FAILED( m_d2d->CreatePathGeometry( &path ) ) )
			return;
		Microsoft::WRL::ComPtr< ID2D1GeometrySink > sink;
		if( FAILED( path->Open( &sink ) ) )
			return;

		const D2D1_POINT_2F tip = D2D1::Point2F( cx + radius * std::cos( startAngle ),
												 cy + radius * std::sin( startAngle ) );
		sink->BeginFigure( tip, D2D1_FIGURE_BEGIN_HOLLOW );
		sink->AddArc( D2D1::ArcSegment(
			D2D1::Point2F( cx + radius * std::cos( endAngle ),
						   cy + radius * std::sin( endAngle ) ),
			D2D1::SizeF( radius, radius ), 0.0f,
			D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_LARGE ) );
		sink->EndFigure( D2D1_FIGURE_END_OPEN );
		sink->Close();

		m_brush->SetColor( color );
		m_target->DrawGeometry( path.Get(), m_brush.Get(), 1.5f );

		const D2D1_POINT_2F tangent = D2D1::Point2F( -std::sin( startAngle ), std::cos( startAngle ) );
		const D2D1_POINT_2F normal = D2D1::Point2F( -tangent.y, tangent.x );
		const D2D1_POINT_2F base = D2D1::Point2F( tip.x - tangent.x * 3.4f, tip.y - tangent.y * 3.4f );
		m_target->DrawLine( tip, D2D1::Point2F( base.x + normal.x * 2.2f, base.y + normal.y * 2.2f ),
							m_brush.Get(), 1.5f );
		m_target->DrawLine( tip, D2D1::Point2F( base.x - normal.x * 2.2f, base.y - normal.y * 2.2f ),
							m_brush.Get(), 1.5f );
	};

	// Previous / play / next.
	FillRound( m_prevButton, 6.0f, m_hot == Hot::PrevStep ? Col::hover : Col::field );
	StrokeRound( m_prevButton, 6.0f, m_hot == Hot::PrevStep ? Col::borderHi : Col::border );
	chevron( m_prevButton, true, Col::dim, 3.0f );

	const bool playing = m_playing;
	const D2D1_COLOR_F playColor = m_hot == Hot::Play ? Col::orange2 : Col::orange;
	m_brush->SetColor( playColor );
	m_target->FillEllipse( D2D1::Ellipse(
		D2D1::Point2F( ( m_playButton.l + m_playButton.r ) * 0.5f,
					   ( m_playButton.t + m_playButton.b ) * 0.5f ),
		21.0f, 21.0f ), m_brush.Get() );
	DrawPlayGlyph( m_playButton, playing );

	FillRound( m_nextButton, 6.0f, m_hot == Hot::NextStep ? Col::hover : Col::field );
	StrokeRound( m_nextButton, 6.0f, m_hot == Hot::NextStep ? Col::borderHi : Col::border );
	chevron( m_nextButton, false, Col::dim, 3.0f );

	// Step count chip.
	const int count = CurrentStepCount();
	FillRound( m_loopChip, 6.0f, Col::inset );
	StrokeRound( m_loopChip, 6.0f, Col::border );
	const std::wstring countText = std::to_wstring( count ) + ( count == 1 ? L" PASSO" : L" PASSOS" );
	DrawTextIn( countText, { m_loopChip.l + 4.0f, m_loopChip.t, m_loopChip.r - 4.0f, m_loopChip.b },
				m_fmtStep.Get(), count > 0 ? Col::dim : Col::muted );

	// Sequence navigation.
	FillRound( m_prevSeqButton, 6.0f, m_hot == Hot::PrevSeq ? Col::hover : Col::field );
	StrokeRound( m_prevSeqButton, 6.0f, m_hot == Hot::PrevSeq ? Col::borderHi : Col::border );
	chevron( m_prevSeqButton, true, Col::dim, 2.5f );

	FillRound( m_nextSeqButton, 6.0f, m_hot == Hot::NextSeq ? Col::hover : Col::field );
	StrokeRound( m_nextSeqButton, 6.0f, m_hot == Hot::NextSeq ? Col::borderHi : Col::border );
	chevron( m_nextSeqButton, false, Col::dim, 2.5f );

	FillRound( m_resetButton, 6.0f, m_hot == Hot::ResetStep ? Col::hover : Col::field );
	StrokeRound( m_resetButton, 6.0f, m_hot == Hot::ResetStep ? Col::borderHi : Col::border );
	resetIcon( m_resetButton, Col::dim );

	// Current sequence name.
	const chaser::Sequence* sequence = CurrentSequence();
	const std::wstring seqName = sequence ? SequenceLabel( sequence->name ) : L"Nenhuma sequência";
	FillRound( m_seqNamePill, 6.0f, Alpha( Col::accent, 0.12f ) );
	StrokeRound( m_seqNamePill, 6.0f, Alpha( Col::accent, 0.35f ) );
	DrawTextIn( seqName, { m_seqNamePill.l + 10.0f, m_seqNamePill.t, m_seqNamePill.r - 8.0f, m_seqNamePill.b },
				m_fmtTiny.Get(), Col::accent2 );

	// Step readout.
	const int index = CurrentStepIndex();
	std::wstring position = FormatFloat( m_step, 2 );
	std::replace( position.begin(), position.end(), L'.', L',' );
	const std::wstring readout = count > 0
		? L"PASSO " + std::to_wstring( index + 1 ) + L" DE " + std::to_wstring( count ) +
		  L"   ·   POSIÇÃO " + position
		: L"NENHUM PASSO";
	const float readoutWidth = TextWidth( readout, m_fmtTiny.Get() );
	DrawTextIn( readout, { m_width - 24.0f - readoutWidth, m_transport.t + 18.0f,
						   m_width - 24.0f, m_transport.t + 34.0f },
				m_fmtTiny.Get(), Col::muted );

	// Continuous step track.
	FillRound( m_track, 2.0f, Col::border );
	if( count > 1 && count <= 64 )
	{
		for( int i = 1; i < count; ++i )
		{
			const float tickX = m_track.l + m_track.w() * static_cast< float >( i ) / static_cast< float >( count );
			FillRect( { tickX - 0.5f, m_track.t - 2.0f, tickX + 0.5f, m_track.b + 2.0f },
					  Alpha( Col::borderHi, 0.85f ) );
		}
	}

	const float thumbX = m_track.l + std::clamp( m_step, 0.0f, 1.0f ) * m_track.w();
	if( thumbX > m_track.l + 2.0f )
	{
		auto gradient = Gradient( { m_track.l, m_track.t, thumbX, m_track.b }, Col::accent, Col::orange );
		if( gradient )
		{
			m_target->FillRoundedRectangle(
				D2D1::RoundedRect( D2D1::RectF( m_track.l, m_track.t, thumbX, m_track.b ), 2.0f, 2.0f ),
				gradient.Get() );
		}
	}
	const float trackY = ( m_track.t + m_track.b ) * 0.5f;
	m_brush->SetColor( Col::text );
	m_target->FillEllipse( D2D1::Ellipse( D2D1::Point2F( thumbX, trackY ), 5.0f, 5.0f ), m_brush.Get() );
	m_brush->SetColor( Col::orange );
	m_target->DrawEllipse( D2D1::Ellipse( D2D1::Point2F( thumbX, trackY ), 5.0f, 5.0f ), m_brush.Get(), 1.5f );

	DrawStepButtons();
}

void StudioApp::DrawStepButtons()
{
	const int count = static_cast< int >( m_stepButtons.size() );
	if( count == 0 )
	{
		DrawTextIn( L"Escolha uma sequência no menu à esquerda.",
					{ m_track.l, m_transport.t + 78.0f, m_track.r, m_transport.t + 108.0f },
					m_fmtTiny.Get(), Col::muted );
		return;
	}

	const int active = CurrentStepIndex();
	for( int i = 0; i < count; ++i )
	{
		const RectF& rect = m_stepButtons[ static_cast< size_t >( i ) ];
		const bool isActive = i == active;
		const bool hovered = m_hot == Hot::StepButton && m_hotStep == i;

		if( isActive )
		{
			FillRound( { rect.l - 2.0f, rect.t - 2.0f, rect.r + 2.0f, rect.b + 2.0f },
					   6.0f, Alpha( Col::orange, 0.18f ) );
			FillRound( rect, 4.0f, Col::orange );
		}
		else
		{
			FillRound( rect, 4.0f, hovered ? Col::blueHi : Col::blue );
		}

		if( rect.w() < 11.0f )
			continue;

		std::wstring label = rect.w() >= 80.0f
			? L"PASSO " + std::to_wstring( i + 1 )
			: std::to_wstring( i + 1 );
		if( rect.w() >= 170.0f )
		{
			const chaser::Sequence* sequence = CurrentSequence();
			if( sequence && i < static_cast< int >( sequence->steps.size() ) )
			{
				std::wstring names;
				int shown = 0;
				for( const auto& id : sequence->steps[ static_cast< size_t >( i ) ].sliceIds )
				{
					if( shown >= 3 )
					{
						names += L"…";
						break;
					}

					std::wstring name = Widen( id );
					for( const auto& slice : m_build.data.slices )
					{
						if( slice.uniqueId == id )
						{
							if( !slice.name.empty() )
								name = Widen( slice.name );
							break;
						}
					}

					if( !names.empty() )
						names += L", ";
					names += name;
					++shown;
				}
				if( !names.empty() )
					label += L"  ·  " + names;
			}
		}

		DrawTextIn( label, { rect.l + 8.0f, rect.t, rect.r - 8.0f, rect.b }, m_fmtStep.Get(),
					isActive ? D2D1::ColorF( 0x1A0E00 ) : Alpha( Col::text, 0.82f ) );
	}
}

void StudioApp::DrawPlayGlyph( const RectF& area, bool playing )
{
	const float cx = ( area.l + area.r ) * 0.5f;
	const float cy = ( area.t + area.b ) * 0.5f;

	m_brush->SetColor( D2D1::ColorF( 0x1A0E00 ) );
	if( playing )
	{
		FillRound( { cx - 5.0f, cy - 7.0f, cx - 1.0f, cy + 7.0f }, 1.0f, D2D1::ColorF( 0x1A0E00 ) );
		FillRound( { cx + 1.0f, cy - 7.0f, cx + 5.0f, cy + 7.0f }, 1.0f, D2D1::ColorF( 0x1A0E00 ) );
	}
	else
	{
		std::vector< D2D1_POINT_2F > points = {
			D2D1::Point2F( cx - 4.0f, cy - 8.0f ),
			D2D1::Point2F( cx + 8.0f, cy ),
			D2D1::Point2F( cx - 4.0f, cy + 8.0f )
		};
		auto geometry = Polygon( points );
		if( geometry )
		{
			m_brush->SetColor( D2D1::ColorF( 0x1A0E00 ) );
			m_target->FillGeometry( geometry.Get(), m_brush.Get() );
		}
	}
}

void StudioApp::DrawButton( const RectF& rect, const std::wstring& label, bool primary, bool hovered, bool enabled )
{
	D2D1_COLOR_F fill = primary ? Col::accent : Col::field;
	if( hovered && enabled )
		fill = Mix( fill, D2D1::ColorF( 0xFFFFFF ), 0.10f );
	if( !enabled )
		fill = Col::field;

	FillRound( rect, 7.0f, fill );
	StrokeRound( rect, 7.0f, primary ? Alpha( Col::accent, 0.0f ) : Col::border );
	DrawTextIn( label, { rect.l + 10.0f, rect.t, rect.r - 10.0f, rect.b }, m_fmtButtonSmall.Get(),
				enabled ? Col::text : Col::muted );
}

void StudioApp::DrawIconButton( const RectF& rect, const std::wstring& label, bool hovered, bool accent )
{
	D2D1_COLOR_F fill = hovered ? Col::hover : Col::field;
	D2D1_COLOR_F border = hovered ? Col::borderHi : Col::border;
	D2D1_COLOR_F text = Col::text;

	if( accent )
	{
		fill = Alpha( Col::accent, hovered ? 0.20f : 0.12f );
		border = Alpha( Col::accent, 0.55f );
		text = Col::accent2;
	}

	FillRound( rect, 6.0f, fill );
	StrokeRound( rect, 6.0f, border );
	DrawTextIn( label, { rect.l + 6.0f, rect.t, rect.r - 6.0f, rect.b }, m_fmtButtonSmall.Get(), text );
}

void StudioApp::DrawChip( const Chip& chip, bool selected, bool hovered )
{
	if( selected )
	{
		FillRound( chip.rect, 5.0f, Alpha( Col::orange, 0.14f ) );
		StrokeRound( chip.rect, 5.0f, Alpha( Col::orange, 0.75f ) );
	}
	else
	{
		FillRound( chip.rect, 5.0f, hovered ? Col::hover : Col::field );
		StrokeRound( chip.rect, 5.0f, Col::border );
	}

	DrawTextIn( chip.label, { chip.rect.l + 5.0f, chip.rect.t, chip.rect.r - 5.0f, chip.rect.b },
				m_fmtChip.Get(), selected ? Col::orange2 : Col::dim );
}

void StudioApp::DrawToggle( const RectF& track, bool on, bool hovered )
{
	const float radius = track.h() * 0.5f;
	FillRound( track, radius, on ? ( hovered ? Mix( Col::accent, D2D1::ColorF( 0xFFFFFF ), 0.10f ) : Col::accent )
								  : ( hovered ? Col::hover : Col::field ) );
	if( !on )
		StrokeRound( track, radius, Col::border );

	const float knob = track.h() - 6.0f;
	const float x = on ? track.r - 3.0f - knob : track.l + 3.0f;
	FillRound( { x, track.t + 3.0f, x + knob, track.b - 3.0f }, knob * 0.5f, Col::text );
}
