#include "StudioApp.h"

#include <d2d1helper.h>

#include <algorithm>
#include <cmath>
#include <cwchar>

namespace
{
namespace Col
{
const D2D1_COLOR_F bg = D2D1::ColorF( 0x090A0F );
const D2D1_COLOR_F card = D2D1::ColorF( 0x12151E );
const D2D1_COLOR_F inset = D2D1::ColorF( 0x0D0F16 );
const D2D1_COLOR_F field = D2D1::ColorF( 0x161A24 );
const D2D1_COLOR_F hover = D2D1::ColorF( 0x1C2130 );
const D2D1_COLOR_F border = D2D1::ColorF( 0x232837 );
const D2D1_COLOR_F borderHi = D2D1::ColorF( 0x353D50 );
const D2D1_COLOR_F text = D2D1::ColorF( 0xF3F5FA );
const D2D1_COLOR_F dim = D2D1::ColorF( 0x9CA5B8 );
const D2D1_COLOR_F muted = D2D1::ColorF( 0x626C80 );
const D2D1_COLOR_F accent = D2D1::ColorF( 0x7C6BFF );
const D2D1_COLOR_F accent2 = D2D1::ColorF( 0x2BD9FF );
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
	DrawHeader();
	DrawOriginCard();
	DrawSequencesCard();
	DrawOutputCard();
	DrawGenerateButton();
	if( m_tipCard.h() > 0.0f )
		DrawTipCard();
	DrawPreviewCard();
	DrawLogCard();
}

void StudioApp::DrawBackground()
{
	m_target->Clear( Col::bg );

	auto glow = [ this ]( float cx, float cy, float rx, float ry, const D2D1_COLOR_F& color ) {
		D2D1_GRADIENT_STOP stops[ 2 ] = { { 0.0f, Alpha( color, 0.11f ) }, { 1.0f, Alpha( color, 0.0f ) } };
		Microsoft::WRL::ComPtr< ID2D1GradientStopCollection > collection;
		if( FAILED( m_target->CreateGradientStopCollection( stops, 2, &collection ) ) )
			return;
		const D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES properties = D2D1::RadialGradientBrushProperties(
			D2D1::Point2F( cx, cy ), D2D1::Point2F( 0.0f, 0.0f ), rx, ry );
		Microsoft::WRL::ComPtr< ID2D1RadialGradientBrush > brush;
		if( SUCCEEDED( m_target->CreateRadialGradientBrush( properties, collection.Get(), &brush ) ) )
			m_target->FillRectangle( D2D1::RectF( 0.0f, 0.0f, m_width, m_height ), brush.Get() );
	};

	glow( m_width * 0.16f, -m_height * 0.04f, m_width * 0.62f, m_height * 0.72f, Col::accent );
	glow( m_width * 0.96f, m_height * 1.02f, m_width * 0.45f, m_height * 0.55f, Col::accent2 );
}

void StudioApp::DrawHeader()
{
	DrawTextIn( L"Slice Chaser", { 28.0f, 16.0f, 640.0f, 54.0f }, m_fmtBrand.Get(), Col::text );
	const float prefix = TextWidth( L"Slice Chaser ", m_fmtBrand.Get() );
	DrawTextIn( L"Studio", { 28.0f + prefix, 16.0f, 760.0f, 54.0f }, m_fmtBrand.Get(), Col::accent2 );

	DrawTextIn( L"Gerador de sequências para o Advanced Output do Resolume",
				{ 28.0f, 58.0f, 760.0f, 82.0f }, m_fmtSub.Get(), Col::dim );

	const std::wstring version = L"v" + std::wstring( L"0.2.0" );
	const float versionWidth = TextWidth( version, m_fmtTiny.Get() ) + 24.0f;
	const RectF versionPill = { m_width - 28.0f - versionWidth, 26.0f, m_width - 28.0f, 52.0f };

	const std::wstring badge = L"CHR1 · FFGL 2.1";
	const float badgeWidth = TextWidth( badge, m_fmtTiny.Get() ) + 40.0f;
	const RectF badgePill = { versionPill.l - 8.0f - badgeWidth, 26.0f, versionPill.l - 8.0f, 52.0f };

	FillRound( badgePill, 13.0f, Col::card );
	StrokeRound( badgePill, 13.0f, Col::border );
	FillRound( { badgePill.l + 12.0f, badgePill.t + 10.0f, badgePill.l + 18.0f, badgePill.t + 16.0f },
			   3.0f, Col::green );
	DrawTextIn( badge, { badgePill.l + 24.0f, badgePill.t, badgePill.r - 8.0f, badgePill.b },
				m_fmtTiny.Get(), Col::dim );

	FillRound( versionPill, 13.0f, Col::card );
	StrokeRound( versionPill, 13.0f, Col::border );
	DrawTextIn( version, { versionPill.l + 12.0f, versionPill.t, versionPill.r - 12.0f, versionPill.b },
				m_fmtTiny.Get(), Col::muted );

	// A short gradient accent under the brand.
	const RectF underline = { 28.0f, 88.0f, 128.0f, 90.0f };
	auto gradient = Gradient( underline, Col::accent, Col::accent2 );
	if( gradient )
		m_target->FillRoundedRectangle( D2D1::RoundedRect( underline.d2d(), 1.0f, 1.0f ), gradient.Get() );
}

void StudioApp::DrawCard( const RectF& rect, const wchar_t* title )
{
	FillRound( { rect.l, rect.t + 3.0f, rect.r, rect.b + 6.0f }, 16.0f, D2D1::ColorF( 0, 0, 0, 0.22f ) );
	FillRound( rect, 14.0f, Col::card );
	StrokeRound( rect, 14.0f, Col::border );

	m_brush->SetColor( D2D1::ColorF( 1.0f, 1.0f, 1.0f, 0.035f ) );
	m_target->DrawLine( D2D1::Point2F( rect.l + 16.0f, rect.t + 1.0f ),
						D2D1::Point2F( rect.r - 16.0f, rect.t + 1.0f ), m_brush.Get(), 1.0f );

	DrawTextIn( title, { rect.l + 20.0f, rect.t + 12.0f, rect.r - 20.0f, rect.t + 34.0f },
				m_fmtCard.Get(), Col::muted );
}

void StudioApp::DrawIconButton( const RectF& rect, const std::wstring& label, bool hovered )
{
	FillRound( rect, 9.0f, hovered ? Col::hover : Col::field );
	StrokeRound( rect, 9.0f, hovered ? Col::borderHi : Col::border );
	DrawTextIn( label, { rect.l + 8.0f, rect.t, rect.r - 8.0f, rect.b }, m_fmtButtonSmall.Get(), Col::text );
}

void StudioApp::DrawOriginCard()
{
	DrawCard( m_originCard, L"ORIGEM" );

	FillRound( m_pathBox, 10.0f, Col::inset );
	StrokeRound( m_pathBox, 10.0f, m_hasArena ? Col::borderHi : Col::border );

	FillRound( { m_pathBox.l + 12.0f, m_pathBox.t + 14.0f, m_pathBox.l + 15.0f, m_pathBox.t + 30.0f },
			   2.0f, m_hasArena ? Col::green : Col::muted );

	if( m_input.empty() )
	{
		DrawTextIn( L"Nenhum arquivo carregado", { m_pathBox.l + 26.0f, m_pathBox.t, m_pathBox.r - 12.0f, m_pathBox.b },
					m_fmtPath.Get(), Col::muted );
	}
	else
	{
		DrawTextIn( m_input.wstring(), { m_pathBox.l + 26.0f, m_pathBox.t, m_pathBox.r - 12.0f, m_pathBox.b },
					m_fmtPath.Get(), Col::dim );
	}

	DrawIconButton( m_detectButton, L"Detectar", m_hot == Hot::Detect );
	DrawIconButton( m_browseButton, L"Escolher arquivo", m_hot == Hot::Browse );

	DrawTextIn( L"Arraste um .xml para a janela  ·  Ctrl+O",
				{ m_originCard.l + 20.0f, m_detectButton.b + 6.0f, m_originCard.r - 20.0f, m_originCard.b - 10.0f },
				m_fmtTiny.Get(), Col::muted );
}

void StudioApp::DrawChip( const Chip& chip, bool selected, bool hovered )
{
	FillRound( chip.rect, 9.0f, selected ? Alpha( Col::accent, 0.16f ) : ( hovered ? Col::hover : Col::field ) );
	StrokeRound( chip.rect, 9.0f, selected ? Alpha( Col::accent, 0.8f ) : Col::border );
	DrawTextIn( chip.label, { chip.rect.l + 6.0f, chip.rect.t, chip.rect.r - 6.0f, chip.rect.b },
				m_fmtChip.Get(), selected ? D2D1::ColorF( 0xE9E5FF ) : Col::dim );
}

void StudioApp::DrawToggle( const RectF& track, bool on, bool hovered )
{
	const float radius = track.h() * 0.5f;
	FillRound( track, radius, on ? ( hovered ? Mix( Col::accent, D2D1::ColorF( 0xFFFFFF ), 0.1f ) : Col::accent )
								  : ( hovered ? Col::hover : D2D1::ColorF( 0x262C3A ) ) );
	const float knob = track.h() - 6.0f;
	const float x = on ? track.r - 3.0f - knob : track.l + 3.0f;
	FillRound( { x, track.t + 3.0f, x + knob, track.b - 3.0f }, knob * 0.5f, Col::text );
}

void StudioApp::DrawSequencesCard()
{
	DrawCard( m_sequenceCard, L"SEQUÊNCIAS" );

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

	DrawTextIn( L"GRADE", { m_sequenceCard.l + 20.0f, m_sequenceCard.t + 142.0f,
						   m_sequenceCard.l + 120.0f, m_sequenceCard.t + 160.0f },
				m_fmtCard.Get(), Col::muted );

	const bool gridHover = m_hot == Hot::Grid;
	D2D1_COLOR_F gridBorder = gridHover ? Col::borderHi : Col::border;
	if( !m_gridValid )
		gridBorder = Col::red;
	else if( m_gridFocused )
		gridBorder = Col::accent;

	FillRound( m_gridBox, 9.0f, Col::inset );
	StrokeRound( m_gridBox, 9.0f, gridBorder );

	if( m_gridText.empty() )
	{
		DrawTextIn( L"auto", { m_gridBox.l + 12.0f, m_gridBox.t, m_gridBox.r - 10.0f, m_gridBox.b },
					m_fmtBody.Get(), Col::muted );
	}
	else
	{
		DrawTextIn( m_gridText, { m_gridBox.l + 12.0f, m_gridBox.t, m_gridBox.r - 10.0f, m_gridBox.b },
					m_fmtBody.Get(), m_gridValid ? Col::text : Col::red );
	}

	DrawIconButton( m_manualButton, L"Manual (.txt)", m_hot == Hot::Manual );
	if( !m_options.allModes && m_options.mode == "manual" && !m_manual.empty() )
	{
		DrawTextIn( m_manual.filename().wstring(),
					{ m_manualButton.r + 10.0f, m_manualButton.t, m_sequenceCard.r - 20.0f, m_manualButton.b },
					m_fmtPath.Get(), Col::muted );
	}

	if( !m_options.allModes && m_options.mode == "custom" )
		DrawIconButton( m_clearButton, L"Limpar", m_hot == Hot::Clear );

	DrawTextIn( L"Inverter Y", { m_flipRow.l, m_flipRow.t - 1.0f, m_flipSwitch.l - 10.0f, m_flipRow.t + 16.0f },
				m_fmtBody.Get(), Col::text );
	DrawTextIn( L"para setups com origem embaixo",
				{ m_flipRow.l, m_flipRow.t + 14.0f, m_flipSwitch.l - 10.0f, m_flipRow.b },
				m_fmtTiny.Get(), Col::muted );

	DrawToggle( m_flipSwitch, m_options.flipY, m_hot == Hot::Flip );
}

void StudioApp::DrawOutputCard()
{
	DrawCard( m_outputCard, L"SAÍDA" );

	FillRound( m_outputPathBox, 10.0f, Col::inset );
	StrokeRound( m_outputPathBox, 10.0f, Col::border );

	const std::wstring path = m_output.empty() ? std::wstring( L"(padrão)" ) : m_output.wstring();
	DrawTextIn( path, { m_outputPathBox.l + 14.0f, m_outputPathBox.t, m_outputPathBox.r - 12.0f, m_outputPathBox.b },
				m_fmtPath.Get(), m_output.empty() ? Col::muted : Col::dim );

	DrawIconButton( m_changeOutputButton, L"Alterar", m_hot == Hot::ChangeOutput );
	DrawIconButton( m_openFolderButton, L"Abrir pasta", m_hot == Hot::OpenFolder );
}

void StudioApp::DrawGenerateButton()
{
	const bool enabled = m_hasArena;
	const bool hovered = m_hot == Hot::Generate && enabled;

	if( enabled )
	{
		FillRound( { m_generateButton.l, m_generateButton.t + 4.0f, m_generateButton.r, m_generateButton.b + 6.0f },
				   13.0f, D2D1::ColorF( 0.35f, 0.29f, 0.9f, 0.25f ) );

		D2D1_COLOR_F from = Col::accent;
		D2D1_COLOR_F to = Col::accent2;
		if( hovered )
		{
			from = Mix( from, D2D1::ColorF( 0xFFFFFF ), 0.10f );
			to = Mix( to, D2D1::ColorF( 0xFFFFFF ), 0.10f );
		}
		auto gradient = Gradient( m_generateButton, from, to );
		if( gradient )
		{
			m_target->FillRoundedRectangle(
				D2D1::RoundedRect( m_generateButton.d2d(), 13.0f, 13.0f ), gradient.Get() );
		}

		DrawTextIn( L"Gerar chaser.xml", { m_generateButton.l + 20.0f, m_generateButton.t,
										 m_generateButton.r - 40.0f, m_generateButton.b },
					m_fmtButton.Get(), D2D1::ColorF( 0xFFFFFF ) );

		// Small chevron on the right.
		m_brush->SetColor( D2D1::ColorF( 1.0f, 1.0f, 1.0f, 0.85f ) );
		const float x = m_generateButton.r - 34.0f;
		const float y = ( m_generateButton.t + m_generateButton.b ) * 0.5f;
		m_target->DrawLine( D2D1::Point2F( x, y - 5.0f ), D2D1::Point2F( x + 5.0f, y ), m_brush.Get(), 1.6f );
		m_target->DrawLine( D2D1::Point2F( x + 5.0f, y ), D2D1::Point2F( x, y + 5.0f ), m_brush.Get(), 1.6f );
	}
	else
	{
		FillRound( m_generateButton, 13.0f, Col::field );
		StrokeRound( m_generateButton, 13.0f, Col::border );
		DrawTextIn( L"Carregue um Advanced Output", { m_generateButton.l + 20.0f, m_generateButton.t,
													 m_generateButton.r - 20.0f, m_generateButton.b },
					m_fmtButton.Get(), Col::muted );
	}
}

void StudioApp::DrawTipCard()
{
	DrawCard( m_tipCard, L"COMO USAR" );

	const wchar_t* lines[ 3 ] = {
		L"Carregue o Advanced Output (ou arraste o .xml)",
		L"Escolha a sequência e ajuste a grade",
		L"Gere o chaser.xml e clique em Reload no plugin"
	};

	const float spacing = std::clamp( ( m_tipCard.h() - 44.0f ) / 3.0f, 20.0f, 28.0f );
	float y = m_tipCard.t + 38.0f;
	for( int i = 0; i < 3; ++i )
	{
		const RectF circle = { m_tipCard.l + 20.0f, y + 2.0f, m_tipCard.l + 36.0f, y + 18.0f };
		FillRound( circle, 8.0f, Alpha( Col::accent, 0.16f ) );
		DrawTextIn( std::to_wstring( i + 1 ), circle, m_fmtTiny.Get(), Col::accent2 );

		DrawTextIn( lines[ i ], { m_tipCard.l + 46.0f, y, m_tipCard.r - 20.0f, y + 20.0f },
					m_fmtTiny.Get(), Col::dim );
		y += spacing;
	}
}
