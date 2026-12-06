#pragma once

#include <FFGLSDK.h>

#include <ChaserData.h>

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace chaser
{
/**
 * Shared runtime for the slice plugins.
 *
 * Loads chaser.xml, rasterizes the real Advanced Output slice polygons into an
 * ID/mask map and keeps a per-slice opacity row used by the shaders.
 *
 * The original Hybrid Constructs suite keeps its data in proprietary .dat
 * files; this runtime deliberately reads our own portable chaser.xml instead.
 */
struct TextureBinding
{
	GLenum unit = 0;
	GLuint texture = 0;
	GLint previous = 0;
};

void bindTexture( TextureBinding& binding, GLenum unit, GLuint texture );
void restoreTexture( const TextureBinding& binding );

/** Creates (if needed) and uploads a 2D texture, preserving the GL binding. */
void ensureTexture( GLuint& texture, int width, int height, GLint internalFormat,
					GLenum format, GLenum type, GLint filter, const void* data );

/** Same path rules as the Chaser plugin: SLICECHASER_XML or Documents/SliceChaser. */
std::filesystem::path currentXmlPath();

/** 0 Linear, 1 Sine, 2 Exponential, 3 Smooth, 4 Triangle. */
float envelopeValue( int shape, float x );

class SliceRuntime
{
public:
	SliceRuntime() = default;
	~SliceRuntime();

	bool Init();
	void Clean();

	/** Reloads when the XML mtime changes, at most once per second. */
	void Tick( float now, bool forceReload );

	bool loaded() const
	{
		return m_loaded;
	}
	const Data& data() const
	{
		return m_data;
	}
	int sliceCount() const
	{
		return m_sliceCount;
	}
	int mapWidth() const
	{
		return m_mapWidth;
	}
	int mapHeight() const
	{
		return m_mapHeight;
	}

	GLuint idTexture() const
	{
		return m_idTex;
	}
	GLuint maskTexture() const
	{
		return m_maskTex;
	}
	GLuint geometryTexture() const
	{
		return m_geomTex;
	}
	GLuint opacityTexture() const
	{
		return m_opacityTex;
	}

	std::vector< float >& opacity()
	{
		return m_opacity;
	}
	const std::vector< float >& opacity() const
	{
		return m_opacity;
	}

	void ClearOpacity();
	void SetAllOpacity( float value );
	void SetSliceOpacity( int index, float value );

	/** ORs the slices of one step into the opacity row. */
	void AddStepOpacity( int sequenceIndex, int stepIndex, float value );

	/**
	 * Chaser-style sequence evaluation.
	 *
	 * @param echoes 0..1, matching the original plugin's continuous Echoes
	 *               control. The current step is always full; older steps fade.
	 * @param envelope 0 Linear, 1 Sine, 2 Exponential, 3 Smooth, 4 Triangle.
	 */
	void ComputeSequence( int sequenceIndex, float step, float echoes, int envelope );

	void UploadOpacity();

private:
	void LoadXml( bool force );
	void BuildTextures();

	Data m_data;
	std::unordered_map< std::string, int > m_sliceIndex;
	std::vector< float > m_opacity;
	int m_sliceCount = 0;
	int m_mapWidth = 1;
	int m_mapHeight = 1;

	GLuint m_idTex = 0;
	GLuint m_maskTex = 0;
	GLuint m_geomTex = 0;
	GLuint m_opacityTex = 0;

	bool m_loaded = false;
	std::filesystem::path m_loadedPath;
	std::filesystem::file_time_type m_loadedWriteTime = {};
	float m_lastCheck = -1000.0f;
};

}//End namespace chaser
