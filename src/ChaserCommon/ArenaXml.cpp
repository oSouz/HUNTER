#include "ArenaXml.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "Xml.h"

namespace chaser
{
namespace
{
int toInt( const std::string& value, int fallback )
{
	try
	{
		return std::stoi( value );
	}
	catch( ... )
	{
		return fallback;
	}
}

float toFloat( const std::string& value, float fallback )
{
	try
	{
		return std::stof( value );
	}
	catch( ... )
	{
		return fallback;
	}
}

bool toBool( const std::string& value, bool fallback )
{
	if( value == "1" || value == "true" || value == "True" )
		return true;
	if( value == "0" || value == "false" || value == "False" )
		return false;
	return fallback;
}

std::vector< Point > readVertices( const XmlNode& parent )
{
	std::vector< Point > points;
	for( const auto& child : parent.children )
	{
		if( child.name != "v" && child.name != "P" )
			continue;

		Point point;
		point.x = toFloat( child.attribute( "x", "0" ), 0.0f );
		point.y = toFloat( child.attribute( "y", "0" ), 0.0f );
		points.push_back( point );
	}
	return points;
}

void normalizePoints( std::vector< Point >& points, float scaleX, float scaleY )
{
	for( auto& point : points )
	{
		point.x = std::clamp( point.x / scaleX, 0.0f, 1.0f );
		point.y = std::clamp( point.y / scaleY, 0.0f, 1.0f );
	}
}

void readCompositionSize( const XmlNode& root, Data& data )
{
	const XmlNode* sizeNode = root.find( "CurrentCompositionTextureSize" );
	if( !sizeNode )
		sizeNode = root.find( "CompositionTextureSize" );
	if( !sizeNode )
		sizeNode = root.find( "CompositionSize" );
	if( !sizeNode )
		return;

	const int width = toInt( sizeNode->attribute( "width", sizeNode->attribute( "x", "0" ) ), 0 );
	const int height = toInt( sizeNode->attribute( "height", sizeNode->attribute( "y", "0" ) ), 0 );
	if( width > 0 && height > 0 )
	{
		data.width = width;
		data.height = height;
	}
}

std::string screenName( const XmlNode& screen )
{
	return screen.attribute( "name", screen.attribute( "uniqueId", "Screen" ) );
}

bool screenEnabled( const XmlNode& screen )
{
	if( const XmlNode* params = screen.child( "Params" ) )
		if( const XmlNode* enabled = params->child( "Enabled" ) )
			return toBool( enabled->attribute( "value", "1" ), true );
	return true;
}

struct SliceParams
{
	std::string name;
	bool enabled = true;
};

SliceParams readSliceParams( const XmlNode& slice )
{
	SliceParams result;
	if( const XmlNode* params = slice.child( "Params" ) )
	{
		for( const auto& param : params->children )
		{
			if( param.name != "Param" )
				continue;

			const std::string paramName = param.attribute( "name" );
			if( paramName == "Name" )
				result.name = param.attribute( "value" );
			else if( paramName == "Enabled" )
				result.enabled = toBool( param.attribute( "value", "1" ), true );
		}
	}
	return result;
}

std::vector< Point > readSliceMask( const XmlNode& slice )
{
	if( const XmlNode* sliceMask = slice.child( "SliceMask" ) )
	{
		if( const XmlNode* shapeObject = sliceMask->child( "ShapeObject" ) )
		{
			if( const XmlNode* shape = shapeObject->child( "Shape" ) )
			{
				if( const XmlNode* contour = shape->child( "Contour" ) )
				{
					if( const XmlNode* points = contour->child( "points" ) )
					{
						const auto vertices = readVertices( *points );
						if( vertices.size() >= 3 )
							return vertices;
					}
				}
			}
		}
	}

	if( const XmlNode* inputContour = slice.child( "InputContour" ) )
	{
		if( const XmlNode* points = inputContour->child( "points" ) )
		{
			const auto vertices = readVertices( *points );
			if( vertices.size() >= 3 )
				return vertices;
		}
	}

	return {};
}

bool isSliceTag( const std::string& tag )
{
	return tag == "Slice" || tag == "Polygon" || tag == "DmxSlice";
}

std::filesystem::path versionFolderFor( const std::filesystem::path& advancedFile )
{
	const std::string filename = advancedFile.filename().string();
	if( filename == "advanced.xml" )
		return advancedFile.parent_path().parent_path().parent_path();
	return advancedFile.parent_path().parent_path();
}

std::filesystem::path resolvePreset( const std::filesystem::path& advancedFile, const std::string& preset )
{
	const std::filesystem::path versionFolder = versionFolderFor( advancedFile );
	const bool arena5Style = advancedFile.filename().string() == "advanced.xml";

	std::vector< std::filesystem::path > candidates;
	if( arena5Style )
	{
		candidates.push_back( versionFolder / "presets" / "screensetup" / ( preset + ".xml" ) );
	}
	else
	{
		candidates.push_back( versionFolder / "Presets" / "Advanced Output" / ( preset + ".xml" ) );
		candidates.push_back( versionFolder / "presets" / "advanced output" / ( preset + ".xml" ) );
	}

	std::error_code ec;
	for( const auto& candidate : candidates )
		if( std::filesystem::exists( candidate, ec ) )
			return candidate;

	return {};
}
}//End anonymous namespace

bool loadArenaXml( const std::filesystem::path& path, Data& data, std::string& error )
{
	XmlNode root;
	if( !loadXmlFile( path, root, error ) )
		return false;

	const XmlNode* screenSetup = root.find( "ScreenSetup" );
	if( !screenSetup )
	{
		if( root.name == "screens" || root.find( "screens" ) )
			screenSetup = &root;
	}

	if( !screenSetup )
	{
		error = "no <ScreenSetup> element in " + path.string();
		return false;
	}

	const XmlNode* screens = screenSetup->child( "screens" );
	if( !screens )
		screens = screenSetup->find( "screens" );
	if( !screens )
	{
		error = "no <screens> element in " + path.string();
		return false;
	}

	data = Data();
	readCompositionSize( root, data );

	for( const auto& screen : screens->children )
	{
		if( screen.name != "Screen" && screen.name != "DmxScreen" )
			continue;

		const bool enabledScreen = screenEnabled( screen );
		const std::string name = screenName( screen );

		const XmlNode* layers = screen.child( "layers" );
		if( !layers )
			layers = screen.find( "layers" );
		if( !layers )
			continue;

		for( const auto& sliceNode : layers->children )
		{
			if( !isSliceTag( sliceNode.name ) )
				continue;

			const std::string uniqueId = sliceNode.attribute( "uniqueId", "0" );
			if( uniqueId.empty() || uniqueId == "0" )
				continue;

			const XmlNode* inputRect = sliceNode.child( "InputRect" );
			if( !inputRect )
				continue;

			std::vector< Point > rect = readVertices( *inputRect );
			if( rect.size() < 3 )
				continue;

			const SliceParams params = readSliceParams( sliceNode );
			std::vector< Point > mask = readSliceMask( sliceNode );

			Slice slice;
			slice.uniqueId = uniqueId;
			slice.name = params.name.empty() ? ( "Slice " + uniqueId ) : params.name;
			slice.screen = name;
			slice.enabled = enabledScreen && params.enabled;
			slice.inputRect = std::move( rect );
			slice.mask = std::move( mask );
			data.slices.push_back( std::move( slice ) );
		}
	}

	if( data.slices.empty() )
	{
		error = "no slices found in " + path.string();
		return false;
	}

	// Resolume stores InputRect/SliceMask in stage pixels in some versions and
	// in normalized 0..1 coordinates in others. Detect and normalize.
	float maxAbs = 0.0f;
	for( const auto& slice : data.slices )
	{
		for( const auto& point : slice.inputRect )
			maxAbs = std::max( maxAbs, std::max( std::abs( point.x ), std::abs( point.y ) ) );
		for( const auto& point : slice.mask )
			maxAbs = std::max( maxAbs, std::max( std::abs( point.x ), std::abs( point.y ) ) );
	}

	if( maxAbs > 1.5f )
	{
		const float scaleX = data.width > 0 ? static_cast< float >( data.width ) : 1920.0f;
		const float scaleY = data.height > 0 ? static_cast< float >( data.height ) : 1080.0f;
		for( auto& slice : data.slices )
		{
			normalizePoints( slice.inputRect, scaleX, scaleY );
			if( !slice.mask.empty() )
				normalizePoints( slice.mask, scaleX, scaleY );
		}

		// If the composition size was wrong, fall back to the largest coordinate.
		float normalizedMax = 0.0f;
		for( const auto& slice : data.slices )
		{
			for( const auto& point : slice.inputRect )
				normalizedMax = std::max( normalizedMax, std::max( point.x, point.y ) );
			for( const auto& point : slice.mask )
				normalizedMax = std::max( normalizedMax, std::max( point.x, point.y ) );
		}
		if( normalizedMax > 1.5f )
		{
			for( auto& slice : data.slices )
			{
				for( auto& point : slice.inputRect )
				{
					point.x /= normalizedMax;
					point.y /= normalizedMax;
				}
				for( auto& point : slice.mask )
				{
					point.x /= normalizedMax;
					point.y /= normalizedMax;
				}
			}
		}
	}

	for( auto& slice : data.slices )
	{
		for( auto& point : slice.inputRect )
		{
			point.x = std::clamp( point.x, 0.0f, 1.0f );
			point.y = std::clamp( point.y, 0.0f, 1.0f );
		}
		for( auto& point : slice.mask )
		{
			point.x = std::clamp( point.x, 0.0f, 1.0f );
			point.y = std::clamp( point.y, 0.0f, 1.0f );
		}
	}

	return true;
}

std::filesystem::path resolveArenaSetup( const std::filesystem::path& documentsDir )
{
	const std::vector< std::filesystem::path > candidates = {
		documentsDir / "Resolume Arena" / "Preferences" / "AdvancedOutput.xml",
		documentsDir / "Resolume Arena 7" / "Preferences" / "AdvancedOutput.xml",
		documentsDir / "Resolume Arena 6" / "Preferences" / "AdvancedOutput.xml",
		documentsDir / "Resolume Arena 5" / "preferences" / "screensetup" / "advanced.xml",
	};

	for( const auto& candidate : candidates )
	{
		std::error_code ec;
		if( !std::filesystem::exists( candidate, ec ) )
			continue;

		XmlNode root;
		std::string error;
		if( !loadXmlFile( candidate, root, error ) )
			continue;

		const std::string preset = root.attribute( "presetFile" );
		if( !preset.empty() )
		{
			const auto resolved = resolvePreset( candidate, preset );
			if( !resolved.empty() )
				return resolved;
		}

		return candidate;
	}

	return {};
}

}//End namespace chaser
