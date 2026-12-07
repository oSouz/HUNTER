#include "StudioApp.h"

#include <d2d1helper.h>

#include <algorithm>
#include <cmath>
#include <cwchar>

namespace
{
namespace PCol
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
}//End namespace PCol
}//End anonymous namespace

void StudioApp::DrawStatusPill( const RectF& rect, const std::wstring& text, Status status )
{
	D2D1_COLOR_F accent = PCol::dim;
	D2D1_COLOR_F textColor = PCol::dim;

	switch( status )
	{
	case Status::Ok:
		accent = PCol::green;
		textColor = PCol::green;
		break;
	case Status::Error:
		accent = PCol::red;
		textColor = PCol::red;
		break;
	case Status::Working:
		accent = PCol::accent2;
		textColor = PCol::accent2;
		break;
	default:
		break;
	}

	FillRound( rect, rect.h() * 0.5f, Alpha( accent, 0.10f ) );
	StrokeRound( rect, rect.h() * 0.5f, Alpha( accent, 0.32f ) );
	const float dotY = ( rect.t + rect.b ) * 0.5f;
	FillRound( { rect.l + 10.0f, dotY - 3.0f, rect.l + 16.0f, dotY + 3.0f }, 3.0f, accent );
	DrawTextIn( text, { rect.l + 22.0f, rect.t, rect.r - 8.0f, rect.b }, m_fmtTiny.Get(), textColor );
}

void StudioApp::DrawCanvas()
{
	FillRect( m_canvas, PCol::bg );

	// Faint grid, matching the sequencer canvas of the reference.
	for( float x = m_canvas.l + 48.0f; x < m_canvas.r; x += 48.0f )
		FillRect( { x, m_canvas.t, x + 1.0f, m_canvas.b }, Alpha( PCol::border, 0.20f ) );
	for( float y = m_canvas.t + 48.0f; y < m_canvas.b; y += 48.0f )
		FillRect( { m_canvas.l, y, m_canvas.r, y + 1.0f }, Alpha( PCol::border, 0.20f ) );

	// Sequence tabs.
	const int sequenceCount = static_cast< int >( m_build.data.sequences.size() );
	for( int i = 0; i < sequenceCount && i < static_cast< int >( m_tabRects.size() ); ++i )
	{
		const RectF& rect = m_tabRects[ static_cast< size_t >( i ) ];
		const bool selected = i == m_previewSeq;
		const bool hovered = m_hot == Hot::Tab && m_hotTab == i;

		if( selected )
		{
			FillRound( rect, 5.0f, PCol::field );
			FillRound( { rect.l + 8.0f, rect.b - 2.0f, rect.r - 8.0f, rect.b }, 1.0f, PCol::orange );
		}
		else if( hovered )
		{
			FillRound( rect, 5.0f, PCol::hover );
		}

		DrawTextIn( SequenceLabel( m_build.data.sequences[ static_cast< size_t >( i ) ].name ),
					{ rect.l + 8.0f, rect.t, rect.r - 8.0f, rect.b }, m_fmtTiny.Get(),
					selected ? PCol::orange2 : ( hovered ? PCol::text : PCol::muted ) );
	}

	// Composition info.
	const std::wstring compText = m_hasArena
		? std::to_wstring( m_build.data.width ) + L" × " + std::to_wstring( m_build.data.height )
		: L"SEM COMPOSIÇÃO";
	const float compWidth = TextWidth( compText, m_fmtTiny.Get() ) + 36.0f;
	const RectF compChip = { m_canvas.r - 28.0f - compWidth, m_canvas.t + 20.0f,
							 m_canvas.r - 28.0f, m_canvas.t + 46.0f };
	FillRound( compChip, 13.0f, Alpha( PCol::accent, 0.08f ) );
	StrokeRound( compChip, 13.0f, Alpha( PCol::accent, 0.28f ) );
	const float compDotY = ( compChip.t + compChip.b ) * 0.5f;
	FillRound( { compChip.l + 10.0f, compDotY - 3.0f, compChip.l + 16.0f, compDotY + 3.0f }, 3.0f,
			   m_hasArena ? PCol::accent2 : PCol::muted );
	DrawTextIn( compText, { compChip.l + 22.0f, compChip.t, compChip.r - 6.0f, compChip.b },
				m_fmtTiny.Get(), m_hasArena ? PCol::dim : PCol::muted );

	if( !m_hasArena || m_build.data.slices.empty() )
	{
		const float centerX = ( m_canvas.l + m_canvas.r ) * 0.5f;
		const float top = m_canvas.t + m_canvas.h() * 0.26f;

		auto centered = [ & ]( const std::wstring& text, float y, IDWriteTextFormat* format,
							   const D2D1_COLOR_F& color ) {
			const float width = TextWidth( text, format );
			DrawTextIn( text, { centerX - width * 0.5f, y, centerX + width * 0.5f, y + 34.0f },
						format, color );
		};

		if( m_hasArena )
		{
			centered( L"Este arquivo não tem slices", top, m_fmtBrand.Get(), PCol::text );
			centered( L"Escolha outro Advanced Output para continuar.", top + 34.0f,
					  m_fmtBody.Get(), PCol::dim );
		}
		else
		{
			centered( L"Comece carregando o arquivo do Resolume", top, m_fmtBrand.Get(), PCol::text );
			centered( L"O sHUNTER usa os slices reais do Advanced Output.", top + 34.0f,
					  m_fmtBody.Get(), PCol::dim );
		}

		DrawButton( m_emptyDetect, L"Detectar automaticamente", true, m_hot == Hot::Detect, true );
		DrawButton( m_emptyBrowse, L"Escolher arquivo .xml", false, m_hot == Hot::Browse, true );

		const float guideY = m_emptyDetect.b + 20.0f;
		centered( L"1  Carregue o XML      →      2  Escolha como percorrer      →      3  Gere o chaser.xml",
				  guideY, m_fmtTiny.Get(), PCol::muted );
		centered( L"ou arraste o arquivo .xml para esta janela", guideY + 20.0f,
				  m_fmtTiny.Get(), PCol::muted );
		return;
	}

	DrawSlicePreview( m_previewArea );

	const bool customMode = !m_options.allModes && m_options.mode == "custom";
	const std::wstring hint = HelpText();
	const bool contextual = m_hot != Hot::None;
	DrawTextIn( hint, { m_canvas.l + 28.0f, m_canvas.b - 18.0f, m_canvas.r - 28.0f, m_canvas.b - 2.0f },
				m_fmtTiny.Get(), contextual ? PCol::accent2 : ( customMode ? PCol::orange2 : PCol::muted ) );
}

RectF StudioApp::PreviewComposition() const
{
	if( !m_hasArena || m_build.data.slices.empty() )
		return {};

	const float compositionWidth = static_cast< float >( std::max( 1, m_build.data.width ) );
	const float compositionHeight = static_cast< float >( std::max( 1, m_build.data.height ) );
	const float aspect = compositionWidth / compositionHeight;

	const float availableWidth = m_previewArea.w() - 88.0f;
	const float availableHeight = m_previewArea.h() - 56.0f;
	float width = availableWidth;
	float height = width / aspect;
	if( height > availableHeight )
	{
		height = availableHeight;
		width = height * aspect;
	}

	return { m_previewArea.l + ( m_previewArea.w() - width ) * 0.5f,
			 m_previewArea.t + ( m_previewArea.h() - height ) * 0.5f,
			 m_previewArea.l + ( m_previewArea.w() - width ) * 0.5f + width,
			 m_previewArea.t + ( m_previewArea.h() - height ) * 0.5f + height };
}

void StudioApp::DrawSlicePreview( const RectF& area )
{
	(void)area;

	const RectF composition = PreviewComposition();
	if( composition.w() <= 0.0f || composition.h() <= 0.0f )
		return;

	// The stage sits on a darker plate so the slice map reads as a composition
	// instead of floating over the editor grid.
	FillRound( { composition.l + 4.0f, composition.t + 7.0f,
				 composition.r + 4.0f, composition.b + 7.0f }, 7.0f,
			   D2D1::ColorF( 0x000000, 0.35f ) );
	FillRound( composition, 6.0f, D2D1::ColorF( 0x050C14 ) );
	StrokeRound( composition, 6.0f, Alpha( PCol::borderHi, 0.85f ) );

	m_target->PushAxisAlignedClip( composition.d2d(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE );

	// Faint stage grid keeps the empty parts of the composition readable.
	for( int i = 1; i < 12; ++i )
	{
		const float x = composition.l + composition.w() * static_cast< float >( i ) / 12.0f;
		FillRect( { x, composition.t + 6.0f, x + 1.0f, composition.b - 6.0f },
				  Alpha( D2D1::ColorF( 0xFFFFFF ), 0.035f ) );
	}
	for( int i = 1; i < 8; ++i )
	{
		const float y = composition.t + composition.h() * static_cast< float >( i ) / 8.0f;
		FillRect( { composition.l + 6.0f, y, composition.r - 6.0f, y + 1.0f },
				  Alpha( D2D1::ColorF( 0xFFFFFF ), 0.035f ) );
	}

	const chaser::Sequence* sequence = CurrentSequence();
	const int stepCount = CurrentStepCount();
	const int stepIndex = CurrentStepIndex();
	const std::vector< std::string >* active = nullptr;
	if( sequence && stepCount > 0 )
		active = &sequence->steps[ static_cast< size_t >( stepIndex ) ].sliceIds;

	auto isActive = [ active ]( const std::string& id ) {
		if( !active )
			return false;
		for( const auto& candidate : *active )
			if( candidate == id )
				return true;
		return false;
	};

	const bool customMode = !m_options.allModes && m_options.mode == "custom";
	auto isSelected = [ this ]( const std::string& id ) {
		for( const auto& step : m_options.customSteps )
			for( const auto& candidate : step )
				if( candidate == id )
					return true;
		return false;
	};

	for( const auto& slice : m_build.data.slices )
	{
		const auto& shape = slice.shape();
		if( shape.size() < 3 )
			continue;

		std::vector< D2D1_POINT_2F > points;
		points.reserve( shape.size() );
		float minX = 1.0e9f, minY = 1.0e9f, maxX = -1.0e9f, maxY = -1.0e9f;
		for( const auto& point : shape )
		{
			const float x = composition.l + point.x * composition.w();
			const float y = composition.t + point.y * composition.h();
			points.push_back( D2D1::Point2F( x, y ) );
			minX = std::min( minX, x );
			minY = std::min( minY, y );
			maxX = std::max( maxX, x );
			maxY = std::max( maxY, y );
		}

		auto geometry = Polygon( points );
		if( !geometry )
			continue;

		const bool lit = isActive( slice.uniqueId );
		const bool selected = customMode && isSelected( slice.uniqueId );
		const bool hovered = m_hot == Hot::Preview && m_hotSlice == slice.uniqueId;

		int customOrder = 0;
		if( customMode )
		{
			for( size_t s = 0; s < m_options.customSteps.size(); ++s )
			{
				const auto& step = m_options.customSteps[ s ];
				if( std::find( step.begin(), step.end(), slice.uniqueId ) != step.end() )
				{
					customOrder = static_cast< int >( s ) + 1;
					break;
				}
			}
		}

		D2D1_COLOR_F fill = PCol::blue;
		if( lit )
			fill = PCol::orange;
		else if( selected )
			fill = PCol::blueHi;

		m_brush->SetColor( fill );
		m_target->FillGeometry( geometry.Get(), m_brush.Get() );

		D2D1_COLOR_F border = D2D1::ColorF( 0x061019 );
		float borderWidth = 1.0f;
		if( lit )
		{
			border = PCol::orange2;
			borderWidth = 1.2f;
		}
		else if( selected )
		{
			border = PCol::accent;
			borderWidth = 1.0f;
		}

		m_brush->SetColor( border );
		m_target->DrawGeometry( geometry.Get(), m_brush.Get(), borderWidth );

		if( hovered )
		{
			m_brush->SetColor( PCol::accent2 );
			m_target->DrawGeometry( geometry.Get(), m_brush.Get(), 2.2f );
		}

		if( customOrder > 0 )
		{
			const float size = 18.0f;
			const RectF badge = { minX + 6.0f, minY + 6.0f, minX + 6.0f + size, minY + 6.0f + size };
			FillRound( badge, 4.0f, D2D1::ColorF( 0x061019, 0.88f ) );
			StrokeRound( badge, 4.0f, Alpha( PCol::orange, 0.65f ) );
			DrawTextIn( std::to_wstring( customOrder ),
						{ badge.l, badge.t, badge.r, badge.b }, m_fmtStep.Get(), PCol::orange2 );
		}

		if( maxX - minX > 64.0f && maxY - minY > 28.0f && ( lit || hovered ) )
		{
			const std::wstring name = Widen( slice.name.empty() ? slice.uniqueId : slice.name );
			const float textWidth = std::min( TextWidth( name, m_fmtStep.Get() ), maxX - minX - 16.0f );
			const float pillWidth = textWidth + 18.0f;
			const float cx = ( minX + maxX ) * 0.5f;
			const float cy = ( minY + maxY ) * 0.5f;
			const RectF pill = { cx - pillWidth * 0.5f, cy - 10.0f,
								 cx + pillWidth * 0.5f, cy + 10.0f };
			FillRound( pill, 5.0f, D2D1::ColorF( 0x061019, 0.82f ) );
			if( lit )
				StrokeRound( pill, 5.0f, Alpha( PCol::orange, 0.55f ) );
			DrawTextIn( name, { pill.l + 4.0f, pill.t, pill.r - 4.0f, pill.b },
						m_fmtStep.Get(), lit ? PCol::orange2 : PCol::accent2 );
		}
	}

	m_target->PopAxisAlignedClip();
	StrokeRound( composition, 6.0f, Alpha( PCol::borderHi, 0.85f ) );

	if( stepCount == 0 )
	{
		const wchar_t* hint = customMode ? L"CLIQUE NOS SLICES" : L"NENHUM PASSO";
		const float width = TextWidth( hint, m_fmtTiny.Get() ) + 26.0f;
		const RectF pill = { composition.l + ( composition.w() - width ) * 0.5f,
							 composition.t + composition.h() * 0.5f - 13.0f,
							 composition.l + ( composition.w() - width ) * 0.5f + width,
							 composition.t + composition.h() * 0.5f + 13.0f };
		FillRound( pill, 13.0f, Alpha( customMode ? PCol::orange : PCol::amber, 0.12f ) );
		StrokeRound( pill, 13.0f, Alpha( customMode ? PCol::orange : PCol::amber, 0.42f ) );
		DrawTextIn( hint, pill, m_fmtTiny.Get(), customMode ? PCol::orange2 : PCol::amber );
	}
	else if( active && active->empty() )
	{
		const float width = TextWidth( L"TELA PRETA", m_fmtTiny.Get() ) + 26.0f;
		const RectF pill = { composition.l + ( composition.w() - width ) * 0.5f,
							 composition.t + composition.h() * 0.5f - 13.0f,
							 composition.l + ( composition.w() - width ) * 0.5f + width,
							 composition.t + composition.h() * 0.5f + 13.0f };
		FillRound( pill, 13.0f, Alpha( PCol::red, 0.12f ) );
		StrokeRound( pill, 13.0f, Alpha( PCol::red, 0.42f ) );
		DrawTextIn( L"TELA PRETA", pill, m_fmtTiny.Get(), PCol::red );
	}
}
