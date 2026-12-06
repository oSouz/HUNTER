#pragma once
#include <FFGLSDK.h>

/**
 * RGB Split / Glitch
 *
 * FFGL 2.x effect plugin for Resolume Arena/Avenue 7.
 * Splits the RGB channels along a direction, optionally adds a
 * per-row block displacement, scanlines and film grain.
 */
class RGBSplitGlitch : public ffglqs::Effect
{
public:
	RGBSplitGlitch();
	~RGBSplitGlitch() override;
};
