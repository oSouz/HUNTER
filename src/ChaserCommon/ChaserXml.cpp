#include "ChaserXml.h"

#include <algorithm>
#include <fstream>
#include <sstream>

#include "Xml.h"

namespace chaser
{
namespace
{
std::vector< Point > readPoints( const XmlNode& parent )
{
	std::vector< Point > points;
	for( const auto& child : parent.children )
	{
		if( child.name != "P" && child.name != "v" )
			continue;

		Point point;
		point.x = std::stof( child.attribute( "x", "0" ) );
		point.y = std::stof( child.attribute( "y", "0" ) );
		points.push_back( point );
	}
	return points;
}

bool parseBool( const std::string& value, bool fallback )
{
	if( value == "1" || value == "true" || value == "True" )
		return true;
	if( value == "0" || value == "false" || value == "False" )
		return false;
	return fallback;
}

void flipY( std::vector< Point >& points )
{
	for( auto& point : points )
		point.y = 1.0f - point.y;
}
}//End anonymous namespace

int Data::sliceIndex( const std::string& uniqueId ) const
{
	for( size_t i = 0; i < slices.size(); ++i )
		if( slices[ i ].uniqueId == uniqueId )
			return static_cast< int >( i ) + 1;
	return 0;
}

bool loadChaserXml( const std::filesystem::path& path, Data& data, std::string& error )
{
	XmlNode root;
	if( !loadXmlFile( path, root, error ) )
		return false;

	if( root.name != "Chaser" )
	{
		error = "root element is <" + root.name + ">, expected <Chaser>";
		return false;
	}

	data = Data();
	data.width = std::max( 1, std::stoi( root.attribute( "width", "1920" ) ) );
	data.height = std::max( 1, std::stoi( root.attribute( "height", "1080" ) ) );
	data.flipY = parseBool( root.attribute( "flipY", "0" ), false );

	if( const XmlNode* slicesNode = root.child( "Slices" ) )
	{
		for( const auto& sliceNode : slicesNode->children )
		{
			if( sliceNode.name != "Slice" )
				continue;

			Slice slice;
			slice.uniqueId = sliceNode.attribute( "id" );
			slice.name = sliceNode.attribute( "name" );
			slice.screen = sliceNode.attribute( "screen" );
			slice.enabled = parseBool( sliceNode.attribute( "enabled", "1" ), true );

			if( slice.uniqueId.empty() )
			{
				error = "slice without id in " + path.string();
				return false;
			}

			if( const XmlNode* inputRect = sliceNode.child( "InputRect" ) )
				slice.inputRect = readPoints( *inputRect );

			if( const XmlNode* mask = sliceNode.child( "Mask" ) )
				slice.mask = readPoints( *mask );

			if( slice.inputRect.size() < 3 )
			{
				// A slice without a usable input rectangle cannot be placed.
				continue;
			}
			if( slice.mask.size() < 3 )
				slice.mask.clear();

			data.slices.push_back( std::move( slice ) );
		}
	}

	if( data.flipY )
	{
		for( auto& slice : data.slices )
		{
			flipY( slice.inputRect );
			flipY( slice.mask );
		}
	}

	if( const XmlNode* sequencesNode = root.child( "Sequences" ) )
	{
		for( const auto& sequenceNode : sequencesNode->children )
		{
			if( sequenceNode.name != "Sequence" )
				continue;

			Sequence sequence;
			sequence.name = sequenceNode.attribute( "name" );

			for( const auto& stepNode : sequenceNode.children )
			{
				if( stepNode.name != "Step" )
					continue;

				Step step;
				for( const auto& sliceRef : stepNode.children )
				{
					if( sliceRef.name != "S" )
						continue;

					const std::string id = sliceRef.attribute( "id" );
					if( !id.empty() )
						step.sliceIds.push_back( id );
				}
				sequence.steps.push_back( std::move( step ) );
			}

			data.sequences.push_back( std::move( sequence ) );
		}
	}

	if( data.slices.empty() )
	{
		error = "no usable slices in " + path.string();
		return false;
	}

	return true;
}

bool saveChaserXml( const std::filesystem::path& path, const Data& data, std::string& error )
{
	std::error_code ec;
	if( !path.parent_path().empty() )
		std::filesystem::create_directories( path.parent_path(), ec );

	std::ofstream file( path, std::ios::binary | std::ios::trunc );
	if( !file )
	{
		error = "cannot write " + path.string();
		return false;
	}

	file << "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n";
	file << "<Chaser version=\"1\" width=\"" << data.width << "\" height=\"" << data.height
		 << "\" flipY=\"" << ( data.flipY ? 1 : 0 ) << "\">\n";

	file << "  <Slices>\n";
	for( const auto& slice : data.slices )
	{
		file << "    <Slice id=\"" << xmlEscape( slice.uniqueId ) << "\" name=\"" << xmlEscape( slice.name )
			 << "\" screen=\"" << xmlEscape( slice.screen ) << "\" enabled=\"" << ( slice.enabled ? 1 : 0 ) << "\">\n";

		file << "      <InputRect>\n";
		for( const auto& point : slice.inputRect )
			file << "        <P x=\"" << point.x << "\" y=\"" << point.y << "\"/>\n";
		file << "      </InputRect>\n";

		if( !slice.mask.empty() )
		{
			file << "      <Mask>\n";
			for( const auto& point : slice.mask )
				file << "        <P x=\"" << point.x << "\" y=\"" << point.y << "\"/>\n";
			file << "      </Mask>\n";
		}

		file << "    </Slice>\n";
	}
	file << "  </Slices>\n";

	file << "  <Sequences>\n";
	for( const auto& sequence : data.sequences )
	{
		file << "    <Sequence name=\"" << xmlEscape( sequence.name ) << "\">\n";
		for( const auto& step : sequence.steps )
		{
			file << "      <Step>";
			for( const auto& id : step.sliceIds )
				file << "<S id=\"" << xmlEscape( id ) << "\"/>";
			file << "</Step>\n";
		}
		file << "    </Sequence>\n";
	}
	file << "  </Sequences>\n";
	file << "</Chaser>\n";

	return true;
}

}//End namespace chaser
