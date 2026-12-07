#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "ChaserData.h"

namespace chaser
{
/**
 * Options for turning an Advanced Output snapshot into chaser sequences.
 *
 * Shared by the ChaserGen CLI and the Chaser Studio GUI so both produce
 * exactly the same XML for the same inputs.
 */
struct BuildOptions
{
	std::string mode = "rows";
	bool allModes = false;
	bool flipY = false;
	int gridRows = 0;
	int gridCols = 0;
	int width = 0;
	int height = 0;
	std::filesystem::path manual;

	/**
	 * Steps for the "custom" mode, chosen directly in the Studio preview.
	 * Each step is a list of slice uniqueIds (or names); one step per chase
	 * position. Empty steps are kept as deliberate blackouts.
	 */
	std::vector< std::vector< std::string > > customSteps;
};

struct BuildResult
{
	Data data;
	std::vector< std::string > warnings;
	std::string error;
	bool ok = false;
};

/** Display name for a mode id ("rows" -> "Rows"). */
std::string modeDisplayName( const std::string& mode );

/**
 * Builds a copy of `source` with the requested sequences.
 *
 * Applies width/height overrides and flipY before generating, because the
 * grouping depends on the final coordinates.
 */
BuildResult buildChaser( const Data& source, const BuildOptions& options );

/** Builds one sequence. Used directly by the selftest. */
Sequence buildSequence( const Data& data, const std::string& mode, const BuildOptions& options,
						std::vector< std::string >& warnings );

}//End namespace chaser
