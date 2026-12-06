#pragma once

#include <string>
#include <vector>

namespace chaser
{
struct Point
{
	float x = 0.0f;
	float y = 0.0f;
};

/**
 * One Resolume slice, expressed in normalized stage coordinates.
 *
 * Coordinates use a top-left origin (x right, y down), the same convention
 * used by the Resolume Advanced Output XML. The plugin converts them to
 * FFGL's bottom-left texture space when sampling.
 */
struct Slice
{
	std::string uniqueId;
	std::string name;
	std::string screen;
	bool enabled = true;
	std::vector< Point > inputRect;
	std::vector< Point > mask;

	const std::vector< Point >& shape() const
	{
		return mask.size() >= 3 ? mask : inputRect;
	}
};

/** One step of a chase. An empty step is a deliberate blackout. */
struct Step
{
	std::vector< std::string > sliceIds;
};

struct Sequence
{
	std::string name;
	std::vector< Step > steps;
};

struct Data
{
	int width = 1920;
	int height = 1080;
	bool flipY = false;
	std::vector< Slice > slices;
	std::vector< Sequence > sequences;

	/** 1-based index of the slice with this uniqueId, or 0 when absent. */
	int sliceIndex( const std::string& uniqueId ) const;
};

}//End namespace chaser
