#include "PsdFile.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

namespace {

bool fail(const char* msg) {
	std::fprintf(stderr, "psd_smoke: %s\n", msg);
	return false;
}

bool testBlendModes() {
	for (int mode = 0; mode <= 17; ++mode) {
		char key[4] = {};
		rigkit::psd::blendKeyFromMode(mode, key);
		if (rigkit::psd::blendModeFromKey(key) != mode) {
			return fail("blend mode key round-trip mismatch");
		}
	}
	const char unknown[4] = {'x', 'y', 'z', ' '};
	if (rigkit::psd::blendModeFromKey(unknown) != 0) {
		return fail("unknown blend mode key should map to 0");
	}
	return true;
}

bool testRgbRoundTrip(const std::string& path) {
	using namespace rigkit::psd;

	PsdFile src;
	src.width = 4;
	src.height = 4;
	src.colorMode = 3;

	// Base 4x4 opaque layer.
	PsdLayer base;
	base.name = "Background";
	base.visible = true;
	base.opacity = 1.f;
	base.blendMode = 0;
	base.left = 0;
	base.top = 0;
	base.w = 4;
	base.h = 4;
	base.rgba.resize(4 * 4 * 4);
	for (int i = 0; i < 16; ++i) {
		base.rgba[static_cast<size_t>(i * 4 + 0)] = static_cast<uint8_t>(10 + i * 12);
		base.rgba[static_cast<size_t>(i * 4 + 1)] = static_cast<uint8_t>(200 - i * 8);
		base.rgba[static_cast<size_t>(i * 4 + 2)] = static_cast<uint8_t>(40 + i * 5);
		base.rgba[static_cast<size_t>(i * 4 + 3)] = 255;
	}
	src.layers.push_back(base);

	// Clipped, masked, odd-sized 3x3 layer (exercises odd layer-info padding).
	PsdLayer accent;
	accent.name = "Accent";
	accent.visible = false;
	accent.opacity = 128.f / 255.f;
	accent.clipping = true;
	accent.blendMode = 1; // Multiply
	accent.left = 1;
	accent.top = 1;
	accent.w = 3;
	accent.h = 3;
	accent.rgba.resize(3 * 3 * 4);
	for (int i = 0; i < 9; ++i) {
		accent.rgba[static_cast<size_t>(i * 4 + 0)] = 250;
		accent.rgba[static_cast<size_t>(i * 4 + 1)] = static_cast<uint8_t>(i * 25);
		accent.rgba[static_cast<size_t>(i * 4 + 2)] = 30;
		accent.rgba[static_cast<size_t>(i * 4 + 3)] = 200;
	}
	accent.hasMask = true;
	accent.maskLeft = 1;
	accent.maskTop = 1;
	accent.maskW = 3;
	accent.maskH = 3;
	accent.maskDefaultWhite = false;
	accent.maskLuma = {0, 64, 128, 192, 255, 192, 128, 64, 0};
	src.layers.push_back(accent);

	// Folder section divider + open folder header.
	PsdLayer endGroup;
	endGroup.name = "</Layer group>";
	endGroup.sectionType = 3;
	src.layers.push_back(endGroup);

	PsdLayer openGroup;
	openGroup.name = "Group 1";
	openGroup.sectionType = 1;
	src.layers.push_back(openGroup);

	if (!writeFile(path, src)) {
		return fail("writeFile failed for RGB fixture");
	}

	PsdFile dst;
	if (!readFile(path, dst)) {
		return fail("readFile failed for RGB fixture");
	}
	if (dst.width != src.width || dst.height != src.height || dst.colorMode != 3 ||
		dst.layers.size() != src.layers.size()) {
		return fail("RGB header or layer count mismatch");
	}
	if (dst.layers[0].name != "Background" || dst.layers[0].rgba != base.rgba) {
		return fail("RGB base layer mismatch");
	}
	const auto& d1 = dst.layers[1];
	if (d1.name != "Accent" || d1.visible != false || !d1.clipping || d1.blendMode != 1 ||
		std::fabs(d1.opacity - accent.opacity) > (1.5f / 255.f) || d1.left != 1 || d1.top != 1 ||
		d1.w != 3 || d1.h != 3 || d1.rgba != accent.rgba || !d1.hasMask || d1.maskW != 3 ||
		d1.maskH != 3 || d1.maskDefaultWhite != false || d1.maskLuma != accent.maskLuma) {
		return fail("RGB clipped/masked layer mismatch");
	}
	if (dst.layers[2].sectionType != 3 || dst.layers[3].sectionType != 1 ||
		dst.layers[3].name != "Group 1") {
		return fail("RGB folder section mismatch");
	}
	return true;
}

bool testCmykRoundTrip(const std::string& path) {
	using namespace rigkit::psd;

	PsdFile src;
	src.width = 2;
	src.height = 2;
	src.colorMode = 4;

	PsdLayer ink;
	ink.name = "Process";
	ink.w = 2;
	ink.h = 2;
	ink.rgba = {
		255, 0,	  0,   0,  // C
		0,	 255, 0,   0,  // M
		0,	 0,	  255, 0,  // Y
		0,	 0,	  0,   255 // K
	};
	src.layers.push_back(ink);

	if (!writeFile(path, src)) {
		return fail("writeFile failed for CMYK fixture");
	}
	PsdFile dst;
	if (!readFile(path, dst)) {
		return fail("readFile failed for CMYK fixture");
	}
	if (dst.colorMode != 4 || dst.layers.size() != 1 || dst.layers[0].rgba != ink.rgba) {
		return fail("CMYK round-trip mismatch");
	}
	return true;
}

} // namespace

int main() {
	namespace fs = std::filesystem;
	const fs::path tmpDir = fs::temp_directory_path();
	const fs::path rgbPath = tmpDir / "rigpsd_smoke_rgb.psd";
	const fs::path cmykPath = tmpDir / "rigpsd_smoke_cmyk.psd";

	const bool ok = testBlendModes() && testRgbRoundTrip(rgbPath.string()) &&
					testCmykRoundTrip(cmykPath.string());

	std::error_code ec;
	fs::remove(rgbPath, ec);
	fs::remove(cmykPath, ec);

	if (!ok) {
		return 1;
	}
	std::printf("psd_smoke ok\n");
	return 0;
}
