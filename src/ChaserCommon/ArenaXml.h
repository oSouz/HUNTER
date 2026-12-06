#pragma once

#include <filesystem>
#include <string>

#include "ChaserData.h"

namespace chaser
{
/**
 * Parse a Resolume Advanced Output setup (AdvancedOutput.xml or a named
 * preset). Slices are normalized to 0..1 with a top-left origin.
 */
bool loadArenaXml( const std::filesystem::path& path, Data& data, std::string& error );

/**
 * Find the currently active Advanced Output setup under a Documents folder.
 * Returns an empty path when nothing is found.
 */
std::filesystem::path resolveArenaSetup( const std::filesystem::path& documentsDir );

}//End namespace chaser
