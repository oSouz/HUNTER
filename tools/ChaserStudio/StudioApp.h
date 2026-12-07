#pragma once

#define NOMINMAX
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <filesystem>
#include <string>
#include <vector>

#include "ChaserBuild.h"
#include "ChaserData.h"

struct RectF
{
	float l = 0.0f;
	float t = 0.0f;
	float r = 0.0f;
	float b = 0.0f;

	float w() const { return r - l; }
	float h() const { return b - t; }
	bool contains( float x, float y ) const { return x >= l && x <= r && y >= t && y <= b; }
	D2D1_RECT_F d2d() const { return D2D1::RectF( l, t, r, b ); }
};

/** Native Direct2D front end for the Slice Chaser generator. */
class StudioApp
{
public:
	StudioApp();
	~StudioApp();

	bool Create( HINSTANCE instance, int showCommand, const std::wstring& initialInput );
	int Run();

private:
	enum class Hot
	{
		None,
		Detect,
		Browse,
		Manual,
		Clear,
		ChangeOutput,
		OpenFolder,
		Generate,
		Grid,
		Flip,
		Chip,
		Tab,
		Slider,
		Preview
	};

	enum class Status
	{
		Info,
		Working,
		Ok,
		Error
	};

	struct LogLine
	{
		std::wstring text;
		int kind = 0; // 0 normal, 1 success, 2 error, 3 muted, 4 accent
	};

	struct Chip
	{
		std::string id;
		std::wstring label;
		RectF rect;
	};

	static LRESULT CALLBACK WndProc( HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam );
	LRESULT Handle( UINT message, WPARAM wparam, LPARAM lparam );

	// --- lifecycle -------------------------------------------------------
	bool CreateDeviceResources();
	void DiscardDeviceResources();
	void CreateTextFormats();
	void UpdateLayout();
	void RecomputeTabs();
	void Paint();
	void LoadConfig();
	void SaveConfig();

	// --- actions ---------------------------------------------------------
	void AutoDetect();
	void BrowseInput();
	void BrowseManual();
	void BrowseOutput();
	void LoadInput( const std::filesystem::path& path, bool quiet = false );
	void Rebuild();
	void ApplyOptions();
	void ApplyGrid();
	void Generate();
	void OpenOutputFolder();
	void SetStatus( const std::wstring& text, Status status );
	void Log( const std::wstring& text, int kind = 0 );
	void SetStepFromX( float x );
	void UpdateHover( float x, float y );
	void ToggleCustomSlice( const std::string& id );
	void ClearCustomSlices();
	bool SliceAt( float x, float y, std::string* id ) const;

	// --- helpers ---------------------------------------------------------
	std::filesystem::path DocumentsPath() const;
	std::filesystem::path ConfigPath() const;
	const chaser::Sequence* CurrentSequence() const;
	int CurrentStepCount() const;
	int CurrentStepIndex() const;

	// --- drawing (StudioDraw.cpp) ---------------------------------------
	void Draw();
	void DrawBackground();
	void DrawHeader();
	void DrawOriginCard();
	void DrawSequencesCard();
	void DrawOutputCard();
	void DrawGenerateButton();
	void DrawTipCard();
	void DrawPreviewCard();
	void DrawLogCard();
	void DrawSlicePreview( const RectF& area );
	RectF PreviewComposition() const;
	void DrawCard( const RectF& rect, const wchar_t* title );
	void DrawButton( const RectF& rect, const std::wstring& label, bool primary, bool hovered, bool enabled );
	void DrawIconButton( const RectF& rect, const std::wstring& label, bool hovered );
	void DrawChip( const Chip& chip, bool selected, bool hovered );
	void DrawToggle( const RectF& track, bool on, bool hovered );
	void DrawTextIn( const std::wstring& text, const RectF& rect, IDWriteTextFormat* format,
					 const D2D1_COLOR_F& color );
	void DrawStatusPill( const RectF& rect, const std::wstring& text, Status status );
	void FillRound( const RectF& rect, float radius, const D2D1_COLOR_F& color );
	void StrokeRound( const RectF& rect, float radius, const D2D1_COLOR_F& color, float width = 1.0f );
	void FillRect( const RectF& rect, const D2D1_COLOR_F& color );
	Microsoft::WRL::ComPtr< ID2D1LinearGradientBrush > Gradient( const RectF& rect,
																const D2D1_COLOR_F& from,
																const D2D1_COLOR_F& to );
	Microsoft::WRL::ComPtr< ID2D1PathGeometry > Polygon( const std::vector< D2D1_POINT_2F >& points );
	float TextWidth( const std::wstring& text, IDWriteTextFormat* format );

	static std::wstring Widen( const std::string& utf8 );
	static std::wstring FormatFloat( float value, int decimals );
	static D2D1_COLOR_F Alpha( D2D1_COLOR_F color, float alpha );
	static D2D1_COLOR_F Mix( D2D1_COLOR_F a, D2D1_COLOR_F b, float t );

	// --- state -----------------------------------------------------------
	HINSTANCE m_instance = nullptr;
	HWND m_hwnd = nullptr;
	UINT m_dpi = 96;
	float m_scale = 1.0f;
	float m_width = 0.0f;
	float m_height = 0.0f;
	bool m_closing = false;

	Microsoft::WRL::ComPtr< ID2D1Factory > m_d2d;
	Microsoft::WRL::ComPtr< IDWriteFactory > m_dwrite;
	Microsoft::WRL::ComPtr< ID2D1HwndRenderTarget > m_target;
	Microsoft::WRL::ComPtr< ID2D1SolidColorBrush > m_brush;

	Microsoft::WRL::ComPtr< IDWriteTextFormat > m_fmtBrand;
	Microsoft::WRL::ComPtr< IDWriteTextFormat > m_fmtSub;
	Microsoft::WRL::ComPtr< IDWriteTextFormat > m_fmtCard;
	Microsoft::WRL::ComPtr< IDWriteTextFormat > m_fmtBody;
	Microsoft::WRL::ComPtr< IDWriteTextFormat > m_fmtSmall;
	Microsoft::WRL::ComPtr< IDWriteTextFormat > m_fmtTiny;
	Microsoft::WRL::ComPtr< IDWriteTextFormat > m_fmtButton;
	Microsoft::WRL::ComPtr< IDWriteTextFormat > m_fmtButtonSmall;
	Microsoft::WRL::ComPtr< IDWriteTextFormat > m_fmtChip;
	Microsoft::WRL::ComPtr< IDWriteTextFormat > m_fmtPath;
	Microsoft::WRL::ComPtr< IDWriteTextFormat > m_fmtMono;

	chaser::Data m_arena;
	chaser::BuildResult m_build;
	bool m_hasArena = false;
	chaser::BuildOptions m_options;
	std::filesystem::path m_input;
	std::filesystem::path m_output;
	std::filesystem::path m_manual;

	int m_previewSeq = 0;
	float m_step = 0.0f;
	bool m_dragSlider = false;
	bool m_gridFocused = false;
	bool m_gridValid = true;
	std::wstring m_gridText;

	std::vector< LogLine > m_log;
	int m_logScroll = 0;
	std::wstring m_statusText = L"Pronto";
	Status m_status = Status::Info;

	// Layout rects, recomputed on resize and DPI changes.
	RectF m_originCard;
	RectF m_sequenceCard;
	RectF m_outputCard;
	RectF m_generateButton;
	RectF m_tipCard;
	RectF m_previewCard;
	RectF m_logCard;
	RectF m_pathBox;
	RectF m_detectButton;
	RectF m_browseButton;
	RectF m_manualButton;
	RectF m_outputPathBox;
	RectF m_changeOutputButton;
	RectF m_openFolderButton;
	RectF m_gridBox;
	RectF m_clearButton;
	RectF m_flipRow;
	RectF m_flipSwitch;
	RectF m_previewArea;
	RectF m_slider;
	RectF m_logArea;

	std::vector< Chip > m_chips;
	std::vector< RectF > m_tabRects;
	int m_hotChip = -1;
	int m_hotTab = -1;
	Hot m_hot = Hot::None;
	std::string m_hotSlice;
};
