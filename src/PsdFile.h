#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace rigkit {
namespace psd {

/**
 * @brief One raster / section record as stored by this pack (not Photoshop's full tagged-block
 * graph).
 * @details Bounds are document pixels. `rgba` is tightly packed 8-bit samples at `w` x `h`:
 * RGB docs use R,G,B,A; CMYK docs use C,M,Y,K (no per-pixel alpha - PSD transparency is
 * multiplied into the inks on read). `blendMode` matches PixelBlendMode integers (0..17).
 * `sectionType` mirrors Photoshop lsct: 0 = raster, 1 = open folder, 2 = closed folder,
 * 3 = bounding divider. Optional `mask*` holds a user layer mask (channel -2) when present.
 */
struct PsdLayer {
	std::string name = "Layer";
	bool visible = true;
	float opacity = 1.f;
	bool clipping = false; ///< Clip to the layer below (Photoshop clipping byte)
	int blendMode = 0;
	int sectionType = 0;
	int left = 0;
	int top = 0;
	int w = 0;
	int h = 0;
	std::vector<uint8_t> rgba;

	bool hasMask = false;
	int maskLeft = 0;
	int maskTop = 0;
	int maskW = 0;
	int maskH = 0;
	std::vector<uint8_t> maskLuma; ///< 1 byte/pixel, size maskW*maskH
	bool maskDefaultWhite = true;
};

/**
 * @brief Format-level PSD document this pack can read and write.
 * @details 8-bit RGB (mode 3) or CMYK (mode 4). No text, smart objects, or adjustment layers.
 */
struct PsdFile {
	int width = 0;
	int height = 0;
	int colorMode = 3; ///< Photoshop color mode: 3 = RGB, 4 = CMYK
	std::vector<PsdLayer> layers;
};

/** @brief Read a layered 8-bit RGB or CMYK PSD into @p out. */
bool readFile(const std::string& path, PsdFile& out);

/** @brief Write modelled layers as a layered 8-bit RGB or CMYK PSD. */
bool writeFile(const std::string& path, const PsdFile& file);

/** @brief Map Photoshop 4-char blend key to PixelBlendMode int (unknown returns 0). */
int blendModeFromKey(const char key[4]);

/** @brief Map PixelBlendMode int to Photoshop 4-char key (padded). */
void blendKeyFromMode(int mode, char key[4]);

} // namespace psd
} // namespace rigkit
