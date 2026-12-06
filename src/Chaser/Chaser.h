#pragma once

#include <FFGLSDK.h>

#include <ChaserData.h>

#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

/**
 * Slice Chaser
 *
 * FFGL 2.x effect plugin for Resolume Arena/Avenue 7.
 *
 * The companion generator (ChaserGen) reads Resolume's Advanced Output and
 * writes a chaser.xml with the real slice polygons and one or more step
 * sequences. This plugin rasterizes those polygons into an ID/mask map and
 * redraws the incoming image inside the active slices.
 *
 * Step is a normal Resolume parameter, so it can be animated with BPM Sync,
 * Timeline, FFT or MIDI. The plugin has no clock of its own.
 */
class Chaser : public ffglqs::Effect
{
public:
	Chaser();
	~Chaser() override;

	FFResult Init() override;
	void Update() override;
	FFResult Render( ProcessOpenGLStruct* inputTextures ) override;
	void Clean() override;
	char* GetParameterDisplay( unsigned int index ) override;

private:
	std::filesystem::path CurrentXmlPath() const;
	void LoadXml( bool force );
	void BuildTextures();
	void ComputeOpacity();
	void UploadOpacity();

	chaser::Data m_data;
	std::unordered_map< std::string, int > m_sliceIndex;
	std::vector< float > m_opacity;
	mutable std::mutex m_dataMutex;

	bool m_loaded = false;
	bool m_forceReload = true;
	std::string m_lastError;
	std::filesystem::path m_loadedPath;
	std::filesystem::file_time_type m_loadedWriteTime = {};
	float m_lastCheck = -1000.0f;

	GLuint m_idTex = 0;
	GLuint m_maskTex = 0;
	GLuint m_geomTex = 0;
	GLuint m_opacityTex = 0;

	int m_mapWidth = 1;
	int m_mapHeight = 1;
	int m_sliceCount = 0;
};
