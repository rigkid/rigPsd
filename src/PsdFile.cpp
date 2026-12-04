#include "PsdFile.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace rigkit {
namespace psd {
namespace {

bool readU8(std::istream& in, uint8_t& v) {
	return static_cast<bool>(in.read(reinterpret_cast<char*>(&v), 1));
}

bool readI16(std::istream& in, int16_t& v) {
	uint8_t b[2];
	if (!in.read(reinterpret_cast<char*>(b), 2)) {
		return false;
	}
	v = static_cast<int16_t>((b[0] << 8) | b[1]);
	return true;
}

bool readI32(std::istream& in, int32_t& v) {
	uint8_t b[4];
	if (!in.read(reinterpret_cast<char*>(b), 4)) {
		return false;
	}
	v = static_cast<int32_t>((b[0] << 24) | (b[1] << 16) | (b[2] << 8) | b[3]);
	return true;
}

bool readU32(std::istream& in, uint32_t& v) {
	int32_t s = 0;
	if (!readI32(in, s)) {
		return false;
	}
	v = static_cast<uint32_t>(s);
	return true;
}

bool skip(std::istream& in, uint32_t n) {
	return n == 0 || static_cast<bool>(in.seekg(static_cast<std::streamoff>(n), std::ios::cur));
}

void writeU8(std::ostream& out, uint8_t v) {
	out.write(reinterpret_cast<const char*>(&v), 1);
}

void writeI16(std::ostream& out, int16_t v) {
	const uint8_t b[2] = {static_cast<uint8_t>((v >> 8) & 0xff), static_cast<uint8_t>(v & 0xff)};
	out.write(reinterpret_cast<const char*>(b), 2);
}

void writeI32(std::ostream& out, int32_t v) {
	const uint8_t b[4] = {static_cast<uint8_t>((v >> 24) & 0xff),
						  static_cast<uint8_t>((v >> 16) & 0xff),
						  static_cast<uint8_t>((v >> 8) & 0xff), static_cast<uint8_t>(v & 0xff)};
	out.write(reinterpret_cast<const char*>(b), 4);
}

void writeU32(std::ostream& out, uint32_t v) {
	writeI32(out, static_cast<int32_t>(v));
}

bool decodeRawChannel(std::istream& in, int w, int h, std::vector<uint8_t>& plane) {
	const size_t n = static_cast<size_t>(std::max(0, w) * std::max(0, h));
	plane.resize(n);
	return n == 0 || static_cast<bool>(in.read(reinterpret_cast<char*>(plane.data()),
											   static_cast<std::streamsize>(n)));
}

bool decodeRleChannel(std::istream& in, int w, int h, std::vector<uint8_t>& plane) {
	if (w <= 0 || h <= 0) {
		plane.clear();
		return true;
	}
	std::vector<int16_t> rowBytes(static_cast<size_t>(h));
	for (int y = 0; y < h; ++y) {
		if (!readI16(in, rowBytes[static_cast<size_t>(y)])) {
			return false;
		}
	}
	plane.assign(static_cast<size_t>(w * h), 0);
	for (int y = 0; y < h; ++y) {
		const int want = std::max(0, static_cast<int>(rowBytes[static_cast<size_t>(y)]));
		std::vector<uint8_t> packed(static_cast<size_t>(want));
		if (want > 0 &&
			!in.read(reinterpret_cast<char*>(packed.data()), static_cast<std::streamsize>(want))) {
			return false;
		}
		int x = 0;
		size_t i = 0;
		uint8_t* dest = plane.data() + static_cast<size_t>(y * w);
		while (x < w && i < packed.size()) {
			const int8_t n = static_cast<int8_t>(packed[i++]);
			if (n >= 0) {
				const int count = std::min(static_cast<int>(n) + 1, w - x);
				for (int k = 0; k < count && i < packed.size(); ++k) {
					dest[x++] = packed[i++];
				}
			} else if (n != -128) {
				if (i >= packed.size()) {
					break;
				}
				const uint8_t v = packed[i++];
				const int count = std::min(1 - static_cast<int>(n), w - x);
				for (int k = 0; k < count; ++k) {
					dest[x++] = v;
				}
			}
		}
	}
	return true;
}

void packRgba(int w, int h, const std::vector<uint8_t>& r, const std::vector<uint8_t>& g,
			  const std::vector<uint8_t>& b, const std::vector<uint8_t>& a,
			  std::vector<uint8_t>& out) {
	out.assign(static_cast<size_t>(w * h * 4), 255);
	const size_t n = static_cast<size_t>(w * h);
	for (size_t i = 0; i < n; ++i) {
		out[i * 4 + 0] = i < r.size() ? r[i] : 0;
		out[i * 4 + 1] = i < g.size() ? g[i] : 0;
		out[i * 4 + 2] = i < b.size() ? b[i] : 0;
		out[i * 4 + 3] = i < a.size() ? a[i] : 255;
	}
}

/** @brief Pack CMYK (+ optional alpha) into C,M,Y,K bytes; alpha multiplies the inks. */
void packCmyk(int w, int h, const std::vector<uint8_t>& c, const std::vector<uint8_t>& m,
			  const std::vector<uint8_t>& y, const std::vector<uint8_t>& k,
			  const std::vector<uint8_t>& a, std::vector<uint8_t>& out) {
	out.assign(static_cast<size_t>(w * h * 4), 0);
	const size_t n = static_cast<size_t>(w * h);
	const bool hasA = !a.empty();
	for (size_t i = 0; i < n; ++i) {
		const float af = hasA ? ((i < a.size() ? a[i] : 255) / 255.f) : 1.f;
		out[i * 4 + 0] = static_cast<uint8_t>(std::lround((i < c.size() ? c[i] : 0) * af));
		out[i * 4 + 1] = static_cast<uint8_t>(std::lround((i < m.size() ? m[i] : 0) * af));
		out[i * 4 + 2] = static_cast<uint8_t>(std::lround((i < y.size() ? y[i] : 0) * af));
		out[i * 4 + 3] = static_cast<uint8_t>(std::lround((i < k.size() ? k[i] : 0) * af));
	}
}

bool keyEq(const char* a, const char* b4) {
	return a[0] == b4[0] && a[1] == b4[1] && a[2] == b4[2] && a[3] == b4[3];
}

} // namespace

int blendModeFromKey(const char key[4]) {
	if (keyEq(key, "mul ")) {
		return 1;
	}
	if (keyEq(key, "scrn")) {
		return 2;
	}
	if (keyEq(key, "over")) {
		return 3;
	}
	if (keyEq(key, "dark")) {
		return 4;
	}
	if (keyEq(key, "lite")) {
		return 5;
	}
	if (keyEq(key, "lddg")) {
		return 6;
	}
	if (keyEq(key, "fsub")) {
		return 7;
	}
	if (keyEq(key, "diff")) {
		return 8;
	}
	if (keyEq(key, "excl")) {
		return 9;
	}
	if (keyEq(key, "hLit")) {
		return 10;
	}
	if (keyEq(key, "sLit")) {
		return 11;
	}
	if (keyEq(key, "div ")) {
		return 12;
	}
	if (keyEq(key, "idiv")) {
		return 13;
	}
	if (keyEq(key, "hue ")) {
		return 14;
	}
	if (keyEq(key, "sat ")) {
		return 15;
	}
	if (keyEq(key, "colr")) {
		return 16;
	}
	if (keyEq(key, "lum ")) {
		return 17;
	}
	return 0;
}

void blendKeyFromMode(int mode, char key[4]) {
	const char* src = "norm";
	switch (mode) {
	case 1:
		src = "mul ";
		break;
	case 2:
		src = "scrn";
		break;
	case 3:
		src = "over";
		break;
	case 4:
		src = "dark";
		break;
	case 5:
		src = "lite";
		break;
	case 6:
		src = "lddg";
		break;
	case 7:
		src = "fsub";
		break;
	case 8:
		src = "diff";
		break;
	case 9:
		src = "excl";
		break;
	case 10:
		src = "hLit";
		break;
	case 11:
		src = "sLit";
		break;
	case 12:
		src = "div ";
		break;
	case 13:
		src = "idiv";
		break;
	case 14:
		src = "hue ";
		break;
	case 15:
		src = "sat ";
		break;
	case 16:
		src = "colr";
		break;
	case 17:
		src = "lum ";
		break;
	default:
		break;
	}
	key[0] = src[0];
	key[1] = src[1];
	key[2] = src[2];
	key[3] = src[3];
}

bool readFile(const std::string& path, PsdFile& out) {
	out = {};
	std::ifstream in(path, std::ios::binary);
	if (!in) {
		return false;
	}
	char sig[4] = {};
	if (!in.read(sig, 4) || std::memcmp(sig, "8BPS", 4) != 0) {
		return false;
	}
	int16_t version = 0;
	if (!readI16(in, version) || (version != 1 && version != 2)) {
		return false;
	}
	if (!skip(in, 6)) {
		return false;
	}
	int16_t channels = 0;
	int32_t height = 0;
	int32_t width = 0;
	int16_t depth = 0;
	int16_t mode = 0;
	if (!readI16(in, channels) || !readI32(in, height) || !readI32(in, width) ||
		!readI16(in, depth) || !readI16(in, mode)) {
		return false;
	}
	if (depth != 8 || (mode != 3 && mode != 4) || width <= 0 || height <= 0) {
		return false;
	}
	out.width = width;
	out.height = height;
	out.colorMode = mode;
	uint32_t colorLen = 0;
	if (!readU32(in, colorLen) || !skip(in, colorLen)) {
		return false;
	}
	uint32_t resLen = 0;
	if (!readU32(in, resLen) || !skip(in, resLen)) {
		return false;
	}
	uint32_t layerMaskLen = 0;
	if (!readU32(in, layerMaskLen)) {
		return false;
	}
	const std::streampos layerEnd = in.tellg() + static_cast<std::streamoff>(layerMaskLen);
	int32_t layerInfoLen = 0;
	if (layerMaskLen >= 4 && !readI32(in, layerInfoLen)) {
		return false;
	}
	int16_t layerCountSigned = 0;
	if (layerInfoLen != 0 && !readI16(in, layerCountSigned)) {
		return false;
	}
	const int layerCount = std::abs(static_cast<int>(layerCountSigned));
	struct Rec {
		int top = 0, left = 0, bottom = 0, right = 0;
		int chCount = 0;
		std::vector<int16_t> chId;
		std::vector<uint32_t> chLen;
		uint8_t opacity = 255;
		uint8_t clipping = 0;
		uint8_t flags = 0;
		std::string name;
		int blendMode = 0;
		int sectionType = 0;
		bool hasMask = false;
		int maskTop = 0, maskLeft = 0, maskBottom = 0, maskRight = 0;
		uint8_t maskDefault = 255;
	};
	std::vector<Rec> recs;
	recs.reserve(static_cast<size_t>(layerCount));
	for (int i = 0; i < layerCount; ++i) {
		Rec rec;
		if (!readI32(in, rec.top) || !readI32(in, rec.left) || !readI32(in, rec.bottom) ||
			!readI32(in, rec.right)) {
			return false;
		}
		int16_t ch = 0;
		if (!readI16(in, ch)) {
			return false;
		}
		rec.chCount = ch;
		rec.chId.resize(static_cast<size_t>(std::max(0, rec.chCount)));
		rec.chLen.resize(rec.chId.size());
		for (int c = 0; c < rec.chCount; ++c) {
			if (!readI16(in, rec.chId[static_cast<size_t>(c)]) ||
				!readU32(in, rec.chLen[static_cast<size_t>(c)])) {
				return false;
			}
		}
		char blendSig[4] = {};
		char blendKey[4] = {};
		if (!in.read(blendSig, 4) || !in.read(blendKey, 4)) {
			return false;
		}
		rec.blendMode = blendModeFromKey(blendKey);
		if (!readU8(in, rec.opacity)) {
			return false;
		}
		if (!readU8(in, rec.clipping) || !readU8(in, rec.flags)) {
			return false;
		}
		uint8_t filler = 0;
		if (!readU8(in, filler)) {
			return false;
		}
		uint32_t extra = 0;
		if (!readU32(in, extra)) {
			return false;
		}
		const std::streampos extraEnd = in.tellg() + static_cast<std::streamoff>(extra);
		uint32_t maskLen = 0;
		if (!readU32(in, maskLen)) {
			return false;
		}
		if (maskLen >= 20) {
			const std::streampos maskEnd = in.tellg() + static_cast<std::streamoff>(maskLen);
			if (!readI32(in, rec.maskTop) || !readI32(in, rec.maskLeft) ||
				!readI32(in, rec.maskBottom) || !readI32(in, rec.maskRight) ||
				!readU8(in, rec.maskDefault)) {
				return false;
			}
			uint8_t maskFlags = 0;
			if (!readU8(in, maskFlags)) {
				return false;
			}
			rec.hasMask = true;
			in.seekg(maskEnd);
		} else if (!skip(in, maskLen)) {
			return false;
		}
		uint32_t blendRange = 0;
		if (!readU32(in, blendRange) || !skip(in, blendRange)) {
			return false;
		}
		uint8_t nameLen = 0;
		if (!readU8(in, nameLen)) {
			return false;
		}
		rec.name.assign(static_cast<size_t>(nameLen), '\0');
		if (nameLen > 0 && !in.read(rec.name.data(), static_cast<std::streamsize>(nameLen))) {
			return false;
		}
		const int pad = (4 - ((1 + nameLen) % 4)) % 4;
		if (!skip(in, static_cast<uint32_t>(pad))) {
			return false;
		}
		while (in.tellg() + static_cast<std::streamoff>(12) <= extraEnd) {
			char sigBlk[4] = {};
			char keyBlk[4] = {};
			uint32_t blkLen = 0;
			if (!in.read(sigBlk, 4) || !in.read(keyBlk, 4) || !readU32(in, blkLen)) {
				return false;
			}
			const uint32_t padded = blkLen + (blkLen & 1u);
			if (keyEq(keyBlk, "lsct") && blkLen >= 4) {
				uint32_t st = 0;
				if (!readU32(in, st)) {
					return false;
				}
				rec.sectionType = static_cast<int>(st);
				if (padded > 4 && !skip(in, padded - 4)) {
					return false;
				}
			} else if (!skip(in, padded)) {
				return false;
			}
		}
		const auto here = in.tellg();
		if (here < extraEnd) {
			if (!skip(in, static_cast<uint32_t>(extraEnd - here))) {
				return false;
			}
		}
		recs.push_back(std::move(rec));
	}
	for (auto& rec : recs) {
		const int w = std::max(0, rec.right - rec.left);
		const int h = std::max(0, rec.bottom - rec.top);
		const int mw = rec.hasMask ? std::max(0, rec.maskRight - rec.maskLeft) : 0;
		const int mh = rec.hasMask ? std::max(0, rec.maskBottom - rec.maskTop) : 0;
		std::vector<uint8_t> r, g, b, k, a, maskPlane;
		for (int c = 0; c < rec.chCount; ++c) {
			int16_t comp = 0;
			if (!readI16(in, comp)) {
				return false;
			}
			const int16_t id = rec.chId[static_cast<size_t>(c)];
			const int cw = (id == -2) ? mw : w;
			const int chh = (id == -2) ? mh : h;
			std::vector<uint8_t> plane;
			const bool ok = (comp == 1) ? decodeRleChannel(in, cw, chh, plane)
										: decodeRawChannel(in, cw, chh, plane);
			if (!ok) {
				return false;
			}
			if (id == 0) {
				r = std::move(plane);
			} else if (id == 1) {
				g = std::move(plane);
			} else if (id == 2) {
				b = std::move(plane);
			} else if (id == 3) {
				k = std::move(plane);
			} else if (id == -1) {
				a = std::move(plane);
			} else if (id == -2) {
				maskPlane = std::move(plane);
			}
		}
		PsdLayer layer;
		layer.name = rec.name.empty() ? "Layer" : rec.name;
		layer.visible = (rec.flags & 0x02) == 0;
		layer.opacity = rec.opacity / 255.f;
		layer.clipping = rec.clipping != 0;
		layer.blendMode = rec.blendMode;
		layer.sectionType = rec.sectionType;
		layer.left = rec.left;
		layer.top = rec.top;
		layer.w = w;
		layer.h = h;
		if (rec.sectionType == 0) {
			if (out.colorMode == 4) {
				packCmyk(w, h, r, g, b, k, a, layer.rgba);
			} else {
				packRgba(w, h, r, g, b, a, layer.rgba);
			}
		}
		if (rec.hasMask && !maskPlane.empty()) {
			layer.hasMask = true;
			layer.maskLeft = rec.maskLeft;
			layer.maskTop = rec.maskTop;
			layer.maskW = mw;
			layer.maskH = mh;
			layer.maskLuma = std::move(maskPlane);
			layer.maskDefaultWhite = rec.maskDefault >= 128;
		}
		out.layers.push_back(std::move(layer));
	}
	if (in.tellg() < layerEnd) {
		in.seekg(layerEnd);
	}
	(void)channels;
	return out.width > 0 && out.height > 0;
}

bool writeFile(const std::string& path, const PsdFile& file) {
	if (file.width <= 0 || file.height <= 0) {
		return false;
	}
	std::ofstream out(path, std::ios::binary);
	if (!out) {
		return false;
	}
	const bool cmyk = file.colorMode == 4;
	out.write("8BPS", 4);
	writeI16(out, 1);
	const uint8_t reserved[6] = {};
	out.write(reinterpret_cast<const char*>(reserved), 6);
	writeI16(out, 4); // document colour planes (RGBA or CMYK); layer alpha is channel -1
	writeI32(out, file.height);
	writeI32(out, file.width);
	writeI16(out, 8);
	writeI16(out, static_cast<int16_t>(cmyk ? 4 : 3));
	writeU32(out, 0);
	writeU32(out, 0);

	const int n = static_cast<int>(file.layers.size());
	std::vector<std::vector<uint8_t>> r(static_cast<size_t>(n));
	std::vector<std::vector<uint8_t>> g(static_cast<size_t>(n));
	std::vector<std::vector<uint8_t>> b(static_cast<size_t>(n));
	std::vector<std::vector<uint8_t>> kk(static_cast<size_t>(n));
	std::vector<std::vector<uint8_t>> a(static_cast<size_t>(n));
	for (int i = 0; i < n; ++i) {
		const auto& L = file.layers[static_cast<size_t>(i)];
		const int w = std::max(0, L.w);
		const int h = std::max(0, L.h);
		const size_t px = static_cast<size_t>(w * h);
		r[static_cast<size_t>(i)].assign(px, 0);
		g[static_cast<size_t>(i)].assign(px, 0);
		b[static_cast<size_t>(i)].assign(px, 0);
		kk[static_cast<size_t>(i)].assign(px, 0);
		a[static_cast<size_t>(i)].assign(px, 255);
		for (size_t p = 0; p < px && (p * 4 + 3) < L.rgba.size(); ++p) {
			r[static_cast<size_t>(i)][p] = L.rgba[p * 4 + 0];
			g[static_cast<size_t>(i)][p] = L.rgba[p * 4 + 1];
			b[static_cast<size_t>(i)][p] = L.rgba[p * 4 + 2];
			if (cmyk) {
				kk[static_cast<size_t>(i)][p] = L.rgba[p * 4 + 3];
				const bool ink =
					L.rgba[p * 4 + 0] | L.rgba[p * 4 + 1] | L.rgba[p * 4 + 2] | L.rgba[p * 4 + 3];
				a[static_cast<size_t>(i)][p] = ink ? 255 : 0;
			} else {
				a[static_cast<size_t>(i)][p] = L.rgba[p * 4 + 3];
			}
		}
	}

	auto nameBytes = [](const std::string& name) {
		const uint8_t len = static_cast<uint8_t>(std::min<size_t>(name.size(), 255));
		const int pad = (4 - ((1 + len) % 4)) % 4;
		std::vector<uint8_t> bytes;
		bytes.push_back(len);
		bytes.insert(bytes.end(), name.begin(), name.begin() + len);
		bytes.insert(bytes.end(), static_cast<size_t>(pad), 0);
		return bytes;
	};

	int32_t layerInfo = 2;
	for (int i = 0; i < n; ++i) {
		const auto& L = file.layers[static_cast<size_t>(i)];
		const auto names = nameBytes(L.name);
		const int w = std::max(0, L.w);
		const int h = std::max(0, L.h);
		const int mw = L.hasMask ? std::max(0, L.maskW) : 0;
		const int mh = L.hasMask ? std::max(0, L.maskH) : 0;
		const int colorCh = cmyk ? 5 : 4; // alpha + RGB or alpha + CMYK
		const int chCount = colorCh + (L.hasMask ? 1 : 0);
		const uint32_t chBytes = static_cast<uint32_t>(w * h + 2);
		const uint32_t maskChBytes = static_cast<uint32_t>(mw * mh + 2);
		const uint32_t maskDataLen = L.hasMask ? 20u : 0u;
		const uint32_t lsctLen = (L.sectionType != 0) ? 16u : 0u; // 8BIM + lsct + len + type
		const uint32_t extra = 4 + maskDataLen + 4 + static_cast<uint32_t>(names.size()) + lsctLen;
		layerInfo += 16 + 2 + chCount * 6 + 8 + 4 + static_cast<int>(extra);
		layerInfo += static_cast<int>(colorCh * static_cast<int>(chBytes));
		if (L.hasMask) {
			layerInfo += static_cast<int>(maskChBytes);
		}
	}
	const bool padLayerInfo = (layerInfo & 1) != 0;
	if (padLayerInfo) {
		++layerInfo;
	}
	writeU32(out, static_cast<uint32_t>(layerInfo + 4));
	writeI32(out, layerInfo);
	writeI16(out, static_cast<int16_t>(-n));
	for (int i = 0; i < n; ++i) {
		const auto& L = file.layers[static_cast<size_t>(i)];
		writeI32(out, L.top);
		writeI32(out, L.left);
		writeI32(out, L.top + L.h);
		writeI32(out, L.left + L.w);
		const int16_t colorCh = cmyk ? 5 : 4;
		const int16_t chCount = static_cast<int16_t>(colorCh + (L.hasMask ? 1 : 0));
		writeI16(out, chCount);
		const uint32_t chBytes = static_cast<uint32_t>(std::max(0, L.w) * std::max(0, L.h) + 2);
		const int16_t rgbIds[4] = {-1, 0, 1, 2};
		const int16_t cmykIds[5] = {-1, 0, 1, 2, 3};
		const int16_t* ids = cmyk ? cmykIds : rgbIds;
		for (int16_t ci = 0; ci < colorCh; ++ci) {
			writeI16(out, ids[ci]);
			writeU32(out, chBytes);
		}
		if (L.hasMask) {
			writeI16(out, -2);
			writeU32(out, static_cast<uint32_t>(std::max(0, L.maskW) * std::max(0, L.maskH) + 2));
		}
		out.write("8BIM", 4);
		char key[4] = {};
		blendKeyFromMode(L.blendMode, key);
		out.write(key, 4);
		writeU8(out, static_cast<uint8_t>(std::clamp(L.opacity, 0.f, 1.f) * 255.f));
		writeU8(out, L.clipping ? 1 : 0);
		writeU8(out, L.visible ? 0 : 2);
		writeU8(out, 0);
		const auto names = nameBytes(L.name);
		const uint32_t maskDataLen = L.hasMask ? 20u : 0u;
		const uint32_t lsctLen = (L.sectionType != 0) ? 16u : 0u;
		writeU32(out, 4 + maskDataLen + 4 + static_cast<uint32_t>(names.size()) + lsctLen);
		writeU32(out, maskDataLen);
		if (L.hasMask) {
			writeI32(out, L.maskTop);
			writeI32(out, L.maskLeft);
			writeI32(out, L.maskTop + L.maskH);
			writeI32(out, L.maskLeft + L.maskW);
			writeU8(out, L.maskDefaultWhite ? 255 : 0);
			writeU8(out, 0);
			writeU8(out, 0);
			writeU8(out, 0);
		}
		writeU32(out, 0);
		out.write(reinterpret_cast<const char*>(names.data()),
				  static_cast<std::streamsize>(names.size()));
		if (L.sectionType != 0) {
			out.write("8BIM", 4);
			out.write("lsct", 4);
			writeU32(out, 4);
			writeU32(out, static_cast<uint32_t>(L.sectionType));
		}
	}
	auto writePlane = [&](const std::vector<uint8_t>& plane) {
		writeI16(out, 0);
		if (!plane.empty()) {
			out.write(reinterpret_cast<const char*>(plane.data()),
					  static_cast<std::streamsize>(plane.size()));
		}
	};
	for (int i = 0; i < n; ++i) {
		const auto& L = file.layers[static_cast<size_t>(i)];
		writePlane(a[static_cast<size_t>(i)]);
		writePlane(r[static_cast<size_t>(i)]);
		writePlane(g[static_cast<size_t>(i)]);
		writePlane(b[static_cast<size_t>(i)]);
		if (cmyk) {
			writePlane(kk[static_cast<size_t>(i)]);
		}
		if (L.hasMask) {
			writePlane(L.maskLuma);
		}
	}
	if (padLayerInfo) {
		writeU8(out, 0);
	}

	writeI16(out, 0);
	const size_t merged = static_cast<size_t>(file.width * file.height);
	std::vector<uint8_t> z(merged, 0);
	for (int p = 0; p < 4; ++p) {
		out.write(reinterpret_cast<const char*>(z.data()), static_cast<std::streamsize>(merged));
	}
	return static_cast<bool>(out);
}

} // namespace psd
} // namespace rigkit
