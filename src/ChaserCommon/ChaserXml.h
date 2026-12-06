#pragma once

#include <filesystem>
#include <string>

#include "ChaserData.h"

namespace chaser
{
bool loadChaserXml( const std::filesystem::path& path, Data& data, std::string& error );
bool saveChaserXml( const std::filesystem::path& path, const Data& data, std::string& error );

}//End namespace chaser
