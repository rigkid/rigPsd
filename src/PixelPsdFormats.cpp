#include "PixelPsdFormats.h"

#include "PixelFormatRegistry.h"
#include "PsdFile.h"
#include "ecs/MEcs.h"

#include <spdlog/spdlog.h>

namespace rigkit {
namespace psd {
namespace {

pixel::FormatDoc toFormatDoc(const PsdFile& file) {
	pixel::FormatDoc out;
	out.width = file.width;
	out.height = file.height;
	out.colorMode = file.colorMode;
	out.layers.reserve(file.layers.size());
	for (const auto& src : file.layers) {
		pixel::FormatLayer layer;
		layer.name = src.name;
		layer.visible = src.visible;
		layer.opacity = src.opacity;
		layer.clipping = src.clipping;
		layer.blendMode = src.blendMode;
		layer.sectionType = src.sectionType;
		layer.left = src.left;
		layer.top = src.top;
		layer.w = src.w;
		layer.h = src.h;
		layer.samples = src.rgba;
		layer.hasMask = src.hasMask;
		layer.maskLeft = src.maskLeft;
		layer.maskTop = src.maskTop;
		layer.maskW = src.maskW;
		layer.maskH = src.maskH;
		layer.maskLuma = src.maskLuma;
		layer.maskDefaultWhite = src.maskDefaultWhite;
		out.layers.push_back(std::move(layer));
	}
	return out;
}

PsdFile fromFormatDoc(const pixel::FormatDoc& doc) {
	PsdFile file;
	file.width = doc.width;
	file.height = doc.height;
	file.colorMode = doc.colorMode;
	file.layers.reserve(doc.layers.size());
	for (const auto& src : doc.layers) {
		PsdLayer layer;
		layer.name = src.name;
		layer.visible = src.visible;
		layer.opacity = src.opacity;
		layer.clipping = src.clipping;
		layer.blendMode = src.blendMode;
		layer.sectionType = src.sectionType;
		layer.left = src.left;
		layer.top = src.top;
		layer.w = src.w;
		layer.h = src.h;
		layer.rgba = src.samples;
		layer.hasMask = src.hasMask;
		layer.maskLeft = src.maskLeft;
		layer.maskTop = src.maskTop;
		layer.maskW = src.maskW;
		layer.maskH = src.maskH;
		layer.maskLuma = src.maskLuma;
		layer.maskDefaultWhite = src.maskDefaultWhite;
		file.layers.push_back(std::move(layer));
	}
	return file;
}

} // namespace

void registerPixelFormats(MEcs& ecs) {
	pixel::PixelFormatCodec codec;
	codec.label = "PSD";
	codec.extensions = {".psd"};
	codec.exportNeedsPresent = false;
	codec.exportNeedsLayers = true;
	codec.exportNeedsRender = false;
	codec.importFn = [](const std::string& path, const pixel::FormatImportContext&,
						pixel::FormatDoc& out) -> pixel::FormatImportResult {
		PsdFile file;
		if (!readFile(path, file)) {
			spdlog::error("[rigPsd] PSD import failed '{}'", path);
			return {};
		}
		out = toFormatDoc(file);
		pixel::FormatImportResult result;
		result.ok = true;
		result.clearExisting = true;
		return result;
	};
	codec.exportFn = [](const std::string& path, const pixel::FormatDoc& doc,
						const pixel::FormatExportContext&) -> bool {
		if (!writeFile(path, fromFormatDoc(doc))) {
			spdlog::error("[rigPsd] PSD export failed '{}'", path);
			return false;
		}
		spdlog::info("[rigPsd] exported PSD '{}'", path);
		return true;
	};
	pixel::formatRegistry(ecs).registerFormat(std::move(codec));
}

} // namespace psd
} // namespace rigkit
