#pragma once

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace chaser
{
/**
 * Small, dependency-free XML DOM used by both the generator and the plugin.
 *
 * It intentionally supports only the subset needed by Resolume's Advanced
 * Output files and by our own chaser.xml: elements, attributes, text,
 * comments, processing instructions, CDATA and the five predefined entities.
 */
struct XmlNode
{
	std::string name;
	std::vector< std::pair< std::string, std::string > > attributes;
	std::vector< XmlNode > children;
	std::string text;

	bool hasAttribute( const std::string& key ) const;
	std::string attribute( const std::string& key, const std::string& fallback = "" ) const;
	const XmlNode* child( const std::string& childName ) const;
	std::vector< const XmlNode* > childrenNamed( const std::string& childName ) const;
	const XmlNode* find( const std::string& childName ) const;
};

bool parseXml( const std::string& source, XmlNode& root, std::string& error );
bool loadXmlFile( const std::filesystem::path& path, XmlNode& root, std::string& error );
std::string xmlEscape( const std::string& value );

}//End namespace chaser
