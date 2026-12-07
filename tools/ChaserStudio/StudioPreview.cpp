#include "StudioApp.h"

#include <d2d1helper.h>

#include <algorithm>
#include <cmath>
#include <cwchar>

namespace
{
namespace PCol
{
const D2D1_COLOR_F bg = D2D1::ColorF( 0x0C0E15 );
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
const D2D1_COLOR_F logText = D2D1::ColorF( 0xC6CEDF );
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
	StrokeRound( rect, rect.h() * 0.5f, Alpha( accent, 0.34f ) );
	const float dotY = ( rect.t + rect.b ) * 0.5f;
	FillRound( { rect.l + 11.0f, dotY - 3.0f, rect.l + 17.0f, dotY + 3.0f }, 3.0f, accent );
	DrawTextIn( text, { rect.l + 23.0f, rect.t, rect.r - 10.0f, rect.b }, m_fmtTiny.Get(), textColor );
}

void StudioApp::DrawPreviewCard()
{
	DrawCard( m_previewCard, L"PRÉVIA" );

	const int sequenceCount = static_cast< int >( m_build.data.sequences.size() );
	if( sequenceCount > 1 )
	{
		for( int i = 0; i < sequenceCount && i < static_cast< int >( m_tabRects.size() ); ++i )
		{
			const RectF& rect = m_tabRects[ static_cast< size_t >( i ) ];
			const bool selected = i == m_previewSeq;
			const bool hovered = m_hot == Hot::Tab && m_hotTab == i;

			FillRound( rect, 8.0f, selected ? PCol::field : ( hovered ? PCol::hover : D2D1::ColorF( 0, 0, 0, 0.0f ) ) );
			if( selected )
				StrokeRound( rect, 8.0f, Alpha( PCol::accent, 0.6f ) );

			DrawTextIn( Widen( m_build.data.sequences[ static_cast< size_t >( i ) ].name ),
						{ rect.l + 8.0f, rect.t, rect.r - 8.0f, rect.b }, m_fmtTiny.Get(),
						selected ? PCol::text : ( hovered ? PCol::dim : PCol::muted ) );
		}
	}

	DrawSlicePreview( m_previewArea );

	const int count = CurrentStepCount();
	const int index = CurrentStepIndex();
	const std::wstring left = count > 0
		? L"Passo " + std::to_wstring( index + 1 ) + L" de " + std::to_wstring( count )
		: L"Sem passos";
	DrawTextIn( left, { m_previewCard.l + 20.0f, m_previewCard.t + 332.0f,
						m_previewCard.r - 120.0f, m_previewCard.t + 348.0f },
				m_fmtSmall.Get(), PCol::dim );

	const std::wstring right = L"Step " + FormatFloat( m_step, 2 );
	const float rightWidth = TextWidth( right, m_fmtTiny.Get() );
	DrawTextIn( right, { m_previewCard.r - 20.0f - rightWidth, m_previewCard.t + 332.0f,
						 m_previewCard.r - 20.0f, m_previewCard.t + 348.0f },
				m_fmtTiny.Get(), PCol::muted );

	const RectF track = { m_slider.l, m_slider.t + 5.0f, m_slider.r, m_slider.b - 5.0f };
	FillRound( track, 3.0f, PCol::border );

	const float thumbX = m_slider.l + m_step * m_slider.w();
	auto gradient = Gradient( { m_slider.l, track.t, thumbX, track.b }, PCol::accent, PCol::accent2 );
	if( gradient && thumbX > m_slider.l + 2.0f )
	{
		m_target->FillRoundedRectangle(
			D2D1::RoundedRect( D2D1::RectF( m_slider.l, track.t, thumbX, track.b ), 3.0f, 3.0f ),
			gradient.Get() );
	}

	const float centerY = ( m_slider.t + m_slider.b ) * 0.5f;
	const float radius = ( m_hot == Hot::Slider || m_dragSlider ) ? 8.0f : 7.0f;
	FillRound( { thumbX - radius, centerY - radius, thumbX + radius, centerY + radius },
			   radius, PCol::text );
	StrokeRound( { thumbX - radius, centerY - radius, thumbX + radius, centerY + radius },
				 radius, Alpha( PCol::accent, 0.85f ), 1.5f );

	DrawTextIn( L"Arraste o controle para ver cada passo",
				{ m_previewCard.l + 20.0f, m_previewCard.t + 376.0f,
				  m_previewCard.r - 20.0f, m_previewCard.t + 392.0f },
				m_fmtTiny.Get(), PCol::muted );
}

RectF StudioApp::PreviewComposition() const
{
	if( !m_hasArena || m_build.data.slices.empty() )
		return {};

	const float compositionWidth = static_cast< float >( std::max( 1, m_build.data.width ) );
	const float compositionHeight = static_cast< float >( std::max( 1, m_build.data.height ) );
	const float aspect = compositionWidth / compositionHeight;

	const float availableWidth = m_previewArea.w() - 24.0f;
	const float availableHeight = m_previewArea.h() - 24.0f;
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
	FillRound( area, 12.0f, PCol::bg );
	StrokeRound( area, 12.0f, PCol::border );

	if( !m_hasArena || m_build.data.slices.empty() )
	{
		DrawTextIn( L"Nenhum slice carregado", { area.l + 20.0f, area.t + area.h() * 0.5f - 18.0f,
												area.r - 20.0f, area.t + area.h() * 0.5f + 4.0f },
					m_fmtBody.Get(), PCol::dim );
		DrawTextIn( L"Escolha um Advanced Output para começar",
					{ area.l + 20.0f, area.t + area.h() * 0.5f + 4.0f,
					  area.r - 20.0f, area.t + area.h() * 0.5f + 24.0f },
					m_fmtTiny.Get(), PCol::muted );
		return;
	}

	const RectF composition = PreviewComposition();

	FillRound( composition, 4.0f, D2D1::ColorF( 0x07080C ) );
	StrokeRound( composition, 4.0f, PCol::border );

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

		const bool lit = isActive( slice.uniqueId ) || ( customMode && isSelected( slice.uniqueId ) );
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

		if( lit )
		{
			FillRound( { minX, minY, maxX, maxY }, 3.0f, D2D1::ColorF( 0.49f, 0.42f, 1.0f, 0.10f ) );
			m_brush->SetColor( D2D1::ColorF( 0.49f, 0.42f, 1.0f, 0.92f ) );
		}
		else
		{
			m_brush->SetColor( D2D1::ColorF( 0x1A1F2C, 0.95f ) );
		}
		m_target->FillGeometry( geometry.Get(), m_brush.Get() );

		if( lit )
		{
			m_brush->SetColor( D2D1::ColorF( 0.82f, 0.78f, 1.0f, 0.95f ) );
			m_target->DrawGeometry( geometry.Get(), m_brush.Get(), 1.3f );
		}
		else
		{
			m_brush->SetColor( D2D1::ColorF( 0x353D50, 0.9f ) );
			m_target->DrawGeometry( geometry.Get(), m_brush.Get(), 0.8f );
		}

		if( hovered )
		{
			m_brush->SetColor( D2D1::ColorF( 1.0f, 0.78f, 0.34f, 0.95f ) );
			m_target->DrawGeometry( geometry.Get(), m_brush.Get(), 2.4f );
		}

		if( customOrder > 0 )
		{
			const float size = 20.0f;
			const RectF badge = { minX + 8.0f, minY + 8.0f, minX + 8.0f + size, minY + 8.0f + size };
			FillRound( badge, size * 0.5f, D2D1::ColorF( 0.49f, 0.42f, 1.0f, 0.88f ) );
			DrawTextIn( std::to_wstring( customOrder ), { badge.l + 7.0f, badge.t, badge.r, badge.b },
						m_fmtTiny.Get(), D2D1::ColorF( 0xFFFFFF ) );
		}

		if( maxX - minX > 46.0f && maxY - minY > 18.0f )
		{
			const std::wstring name = Widen( slice.name.empty() ? slice.uniqueId : slice.name );
			DrawTextIn( name, { minX, ( minY + maxY ) * 0.5f - 8.0f, maxX, ( minY + maxY ) * 0.5f + 8.0f },
						m_fmtTiny.Get(), lit ? PCol::text : PCol::dim );
		}
	}

	if( stepCount == 0 )
	{
		const wchar_t* hint = customMode ? L"CLIQUE NOS SLICES" : L"SEM PASSOS";
		const float width = TextWidth( hint, m_fmtTiny.Get() ) + 24.0f;
		const RectF pill = { composition.l + ( composition.w() - width ) * 0.5f,
							 composition.t + composition.h() * 0.5f - 12.0f,
							 composition.l + ( composition.w() - width ) * 0.5f + width,
							 composition.t + composition.h() * 0.5f + 12.0f };
		FillRound( pill, 12.0f, Alpha( PCol::amber, 0.12f ) );
		StrokeRound( pill, 12.0f, Alpha( PCol::amber, 0.45f ) );
		DrawTextIn( hint, pill, m_fmtTiny.Get(), PCol::amber );
	}
	else if( active && active->empty() )
	{
		const float width = TextWidth( L"BLACKOUT", m_fmtTiny.Get() ) + 24.0f;
		const RectF pill = { composition.l + ( composition.w() - width ) * 0.5f,
							 composition.t + composition.h() * 0.5f - 12.0f,
							 composition.l + ( composition.w() - width ) * 0.5f + width,
							 composition.t + composition.h() * 0.5f + 12.0f };
		FillRound( pill, 12.0f, Alpha( PCol::red, 0.12f ) );
		StrokeRound( pill, 12.0f, Alpha( PCol::red, 0.42f ) );
		DrawTextIn( L"BLACKOUT", pill, m_fmtTiny.Get(), PCol::red );
	}

	if( stepCount > 0 )
	{
		const std::wstring label = L"PASSO " + std::to_wstring( stepIndex + 1 ) + L" / " + std::to_wstring( stepCount );
		const float badgeWidth = TextWidth( label, m_fmtTiny.Get() ) + 18.0f;
		const RectF badge = { composition.l + 8.0f, composition.t + 8.0f,
							  composition.l + 8.0f + badgeWidth, composition.t + 28.0f };
		FillRound( badge, 10.0f, D2D1::ColorF( 0, 0, 0, 0.45f ) );
		DrawTextIn( label, { badge.l + 9.0f, badge.t, badge.r - 6.0f, badge.b }, m_fmtTiny.Get(), PCol::dim );
	}
}

void StudioApp::DrawLogCard()
{
	DrawCard( m_logCard, L"RESULTADO" );

	const float pillWidth = TextWidth( m_statusText, m_fmtTiny.Get() ) + 36.0f;
	const RectF pill = { m_logCard.r - 20.0f - pillWidth, m_logCard.t + 12.0f,
						 m_logCard.r - 20.0f, m_logCard.t + 34.0f };
	DrawStatusPill( pill, m_statusText, m_status );

	FillRound( m_logArea, 10.0f, PCol::inset );
	StrokeRound( m_logArea, 10.0f, PCol::border );

	const RectF textArea = { m_logArea.l + 12.0f, m_logArea.t + 8.0f,
							 m_logArea.r - 14.0f, m_logArea.b - 8.0f };

	if( m_log.empty() )
	{
		DrawTextIn( L"Sem eventos.", textArea, m_fmtMono.Get(), PCol::muted );
		return;
	}

	const int lineHeight = 18;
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

		D2D1_COLOR_F color = PCol::logText;
		switch( m_log[ i ].kind )
		{
		case 1:
			color = PCol::green;
			break;
		case 2:
			color = PCol::red;
			break;
		case 3:
			color = PCol::muted;
			break;
		case 4:
			color = PCol::amber;
			break;
		default:
			break;
		}

		FillRound( { textArea.l + 1.0f, y + 8.0f, textArea.l + 6.0f, y + 13.0f }, 2.5f, color );
		DrawTextIn( m_log[ i ].text, { textArea.l + 14.0f, y, textArea.r, y + lineHeight },
					m_fmtMono.Get(), color );
	}
	m_target->PopAxisAlignedClip();

	if( total > viewHeight && maximum > 0 )
	{
		const float trackHeight = textArea.h();
		const float thumbHeight = std::max( 22.0f, trackHeight * static_cast< float >( viewHeight ) / static_cast< float >( total ) );
		const float progress = 1.0f - static_cast< float >( m_logScroll ) / static_cast< float >( maximum );
		const float thumbY = textArea.t + ( trackHeight - thumbHeight ) * progress;
		FillRound( { textArea.r - 3.0f, thumbY, textArea.r, thumbY + thumbHeight }, 1.5f,
				   Alpha( PCol::accent, 0.45f ) );
	}
}
