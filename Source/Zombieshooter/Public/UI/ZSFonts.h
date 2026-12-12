#pragma once

#include "CoreMinimal.h"

class UFont;

/**
 * Crisp HUD fonts. Runtime (vector) fonts built from the Roboto faces that ship with the engine's Slate fonts
 * (Apache-licensed), so text stays sharp at any size instead of scaling a small bitmap. Each falls back to the
 * engine's default font if the face file is missing.
 */
namespace ZSFonts
{
	/** Heavy slanted display face: round numbers, announcer call-outs, big hit numbers. */
	UFont* Display();
	/** Bold condensed face: labels, banners, stat names. */
	UFont* Condensed();
	/** Medium face: body text. */
	UFont* Body();
	/**
	 * Canvas text is rasterised at the font's nominal size and then stretched, so these fonts are rasterised large and
	 * drawn scaled down: multiply a text scale written for the engine font by this (1 for any other font).
	 */
	float ScaleFor(const UFont* Font);
}
