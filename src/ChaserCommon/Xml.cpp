#include "Xml.h"

#include <cctype>
#include <cstring>
#include <fstream>
#include <sstream>

namespace chaser
{
namespace
{
struct Parser
{
	const std::string& source;
	size_t position = 0;
	std::string error;

	explicit Parser( const std::string& src ) :
		source( src )
	{
	}

	bool eof() const
	{
		return position >= source.size();
	}

	char peek() const
	{
		return position < source.size() ? source[ position ] : '\0';
	}

	bool startsWith( const char* literal ) const
	{
		return source.compare( position, std::strlen( literal ), literal ) == 0;
	}

	void skipWhitespace()
	{
		while( !eof() && std::isspace( static_cast< unsigned char >( source[ position ] ) ) )
			++position;
	}

	bool skipUntil( const char* terminator, const char* what )
	{
		size_t end = source.find( terminator, position );
		if( end == std::string::npos )
		{
			error = std::string( "unterminated " ) + what;
			return false;
		}
		position = end + std::strlen( terminator );
		return true;
	}

	bool skipComment()
	{
		return skipUntil( "-->", "comment" );
	}

	bool skipMisc()
	{
		for( ;; )
		{
			skipWhitespace();
			if( startsWith( "<?" ) )
			{
				if( !skipUntil( "?>", "processing instruction" ) )
					return false;
			}
			else if( startsWith( "<!--" ) )
			{
				if( !skipComment() )
					return false;
			}
			else if( startsWith( "<!" ) )
			{
				if( !skipUntil( ">", "declaration" ) )
					return false;
			}
			else
			{
				return true;
			}
		}
	}

	static void decodeEntities( const std::string& input, std::string& output )
	{
		output.clear();
		output.reserve( input.size() );

		for( size_t i = 0; i < input.size(); ++i )
		{
			if( input[ i ] != '&' )
			{
				output += input[ i ];
				continue;
			}

			size_t semicolon = input.find( ';', i + 1 );
			if( semicolon == std::string::npos || semicolon - i > 12 )
			{
				output += input[ i ];
				continue;
			}

			const std::string entity = input.substr( i + 1, semicolon - i - 1 );
			if( entity == "amp" )
				output += '&';
			else if( entity == "lt" )
				output += '<';
			else if( entity == "gt" )
				output += '>';
			else if( entity == "quot" )
				output += '"';
			else if( entity == "apos" )
				output += '\'';
			else if( !entity.empty() && entity[ 0 ] == '#' )
			{
				long code = 0;
				bool valid = true;
				if( entity.size() > 1 && ( entity[ 1 ] == 'x' || entity[ 1 ] == 'X' ) )
				{
					for( size_t j = 2; j < entity.size(); ++j )
					{
						const char c = entity[ j ];
						int digit = ( c >= '0' && c <= '9' ) ? c - '0'
							: ( c >= 'a' && c <= 'f' ) ? c - 'a' + 10
							: ( c >= 'A' && c <= 'F' ) ? c - 'A' + 10
							: -1;
						if( digit < 0 )
						{
							valid = false;
							break;
						}
						code = code * 16 + digit;
					}
				}
				else
				{
					for( size_t j = 1; j < entity.size(); ++j )
					{
						if( !std::isdigit( static_cast< unsigned char >( entity[ j ] ) ) )
						{
							valid = false;
							break;
						}
						code = code * 10 + ( entity[ j ] - '0' );
					}
				}

				if( valid && code > 0 && code < 0x110000 )
				{
					if( code < 0x80 )
						output += static_cast< char >( code );
					else if( code < 0x800 )
					{
						output += static_cast< char >( 0xC0 | ( code >> 6 ) );
						output += static_cast< char >( 0x80 | ( code & 0x3F ) );
					}
					else if( code < 0x10000 )
					{
						output += static_cast< char >( 0xE0 | ( code >> 12 ) );
						output += static_cast< char >( 0x80 | ( ( code >> 6 ) & 0x3F ) );
						output += static_cast< char >( 0x80 | ( code & 0x3F ) );
					}
					else
					{
						output += static_cast< char >( 0xF0 | ( code >> 18 ) );
						output += static_cast< char >( 0x80 | ( ( code >> 12 ) & 0x3F ) );
						output += static_cast< char >( 0x80 | ( ( code >> 6 ) & 0x3F ) );
						output += static_cast< char >( 0x80 | ( code & 0x3F ) );
					}
				}
				else
				{
					output += input.substr( i, semicolon - i + 1 );
				}
			}
			else
			{
				output += input.substr( i, semicolon - i + 1 );
			}

			i = semicolon;
		}
	}

	bool parseName( std::string& name )
	{
		name.clear();
		if( eof() )
		{
			error = "unexpected end of input";
			return false;
		}

		const char first = peek();
		if( !( std::isalpha( static_cast< unsigned char >( first ) ) || first == '_' || first == ':' ) )
		{
			error = "invalid XML name";
			return false;
		}

		while( !eof() )
		{
			const char c = peek();
			if( std::isalnum( static_cast< unsigned char >( c ) ) || c == '_' || c == ':' || c == '-' || c == '.' )
			{
				name += c;
				++position;
			}
			else
			{
				break;
			}
		}
		return true;
	}

	bool parseElement( XmlNode& node )
	{
		if( peek() != '<' )
		{
			error = "expected '<'";
			return false;
		}
		++position;

		if( !parseName( node.name ) )
			return false;

		for( ;; )
		{
			skipWhitespace();
			if( eof() )
			{
				error = "unterminated start tag <" + node.name + ">";
				return false;
			}

			if( peek() == '/' )
			{
				++position;
				if( peek() != '>' )
				{
					error = "expected '>' after '/'";
					return false;
				}
				++position;
				return true;
			}

			if( peek() == '>' )
			{
				++position;
				break;
			}

			std::string key;
			if( !parseName( key ) )
				return false;

			skipWhitespace();
			if( peek() != '=' )
			{
				error = "expected '=' after attribute " + key;
				return false;
			}
			++position;
			skipWhitespace();

			const char quote = peek();
			if( quote != '"' && quote != '\'' )
			{
				error = "expected quote for attribute " + key;
				return false;
			}
			++position;

			const size_t start = position;
			while( !eof() && peek() != quote )
				++position;

			if( eof() )
			{
				error = "unterminated attribute " + key;
				return false;
			}

			const std::string raw = source.substr( start, position - start );
			++position;

			std::string value;
			decodeEntities( raw, value );
			node.attributes.emplace_back( key, value );
		}

		for( ;; )
		{
			const size_t textStart = position;
			while( !eof() && peek() != '<' )
				++position;

			if( position > textStart )
			{
				std::string decoded;
				decodeEntities( source.substr( textStart, position - textStart ), decoded );
				node.text += decoded;
			}

			if( eof() )
			{
				error = "unterminated element <" + node.name + ">";
				return false;
			}

			if( startsWith( "<!--" ) )
			{
				if( !skipComment() )
					return false;
				continue;
			}

			if( startsWith( "<![CDATA[" ) )
			{
				const size_t end = source.find( "]]>", position + 9 );
				if( end == std::string::npos )
				{
					error = "unterminated CDATA";
					return false;
				}
				node.text += source.substr( position + 9, end - ( position + 9 ) );
				position = end + 3;
				continue;
			}

			if( startsWith( "</" ) )
			{
				position += 2;
				std::string closingName;
				if( !parseName( closingName ) )
					return false;
				skipWhitespace();
				if( peek() != '>' )
				{
					error = "expected '>' in closing tag";
					return false;
				}
				++position;
				if( closingName != node.name )
				{
					error = "mismatched closing tag </" + closingName + "> for <" + node.name + ">";
					return false;
				}
				return true;
			}

			if( startsWith( "<?" ) )
			{
				if( !skipUntil( "?>", "processing instruction" ) )
					return false;
				continue;
			}

			XmlNode child;
			if( !parseElement( child ) )
				return false;
			node.children.push_back( std::move( child ) );
		}
	}
};
}//End anonymous namespace

bool XmlNode::hasAttribute( const std::string& key ) const
{
	for( const auto& attribute : attributes )
		if( attribute.first == key )
			return true;
	return false;
}

std::string XmlNode::attribute( const std::string& key, const std::string& fallback ) const
{
	for( const auto& attribute : attributes )
		if( attribute.first == key )
			return attribute.second;
	return fallback;
}

const XmlNode* XmlNode::child( const std::string& childName ) const
{
	for( const auto& candidate : children )
		if( candidate.name == childName )
			return &candidate;
	return nullptr;
}

std::vector< const XmlNode* > XmlNode::childrenNamed( const std::string& childName ) const
{
	std::vector< const XmlNode* > result;
	for( const auto& candidate : children )
		if( candidate.name == childName )
			result.push_back( &candidate );
	return result;
}

const XmlNode* XmlNode::find( const std::string& childName ) const
{
	if( name == childName )
		return this;

	for( const auto& candidate : children )
		if( const XmlNode* found = candidate.find( childName ) )
			return found;

	return nullptr;
}

bool parseXml( const std::string& source, XmlNode& root, std::string& error )
{
	Parser parser( source );

	if( source.size() >= 3 &&
		static_cast< unsigned char >( source[ 0 ] ) == 0xEF &&
		static_cast< unsigned char >( source[ 1 ] ) == 0xBB &&
		static_cast< unsigned char >( source[ 2 ] ) == 0xBF )
	{
		parser.position = 3;
	}

	if( !parser.skipMisc() )
	{
		error = parser.error;
		return false;
	}

	if( parser.eof() )
	{
		error = "empty XML document";
		return false;
	}

	if( !parser.parseElement( root ) )
	{
		error = parser.error;
		return false;
	}

	parser.skipWhitespace();
	while( !parser.eof() )
	{
		if( parser.startsWith( "<!--" ) )
		{
			if( !parser.skipComment() )
			{
				error = parser.error;
				return false;
			}
		}
		else if( parser.startsWith( "<?" ) )
		{
			if( !parser.skipUntil( "?>", "processing instruction" ) )
			{
				error = parser.error;
				return false;
			}
		}
		else
		{
			error = "trailing content after root element";
			return false;
		}
		parser.skipWhitespace();
	}

	return true;
}

bool loadXmlFile( const std::filesystem::path& path, XmlNode& root, std::string& error )
{
	std::ifstream file( path, std::ios::binary );
	if( !file )
	{
		error = "cannot open " + path.string();
		return false;
	}

	std::ostringstream buffer;
	buffer << file.rdbuf();
	return parseXml( buffer.str(), root, error );
}

std::string xmlEscape( const std::string& value )
{
	std::string result;
	result.reserve( value.size() + 16 );
	for( const char c : value )
	{
		switch( c )
		{
		case '&':
			result += "&amp;";
			break;
		case '<':
			result += "&lt;";
			break;
		case '>':
			result += "&gt;";
			break;
		case '"':
			result += "&quot;";
			break;
		case '\'':
			result += "&apos;";
			break;
		default:
			result += c;
			break;
		}
	}
	return result;
}

}//End namespace chaser
