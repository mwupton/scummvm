/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "common/config-manager.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/system.h"
#include "common/tokenizer.h"
#include "common/util.h"
#include "graphics/surface.h"
#include "image/png.h"
#include "mm/xeen/hires.h"

namespace MM {
namespace Xeen {

const int HiMonsterSet::MAX_FRAMES[HiMonsterSet::KINDS] = { 12, 8, 6, 8 };

// Largest size that monster frames are kept at in memory (the pack stores 720)
static const int MONSTER_MAX_SIZE = 512;
// Memory allowed for decoded monster frames
static const size_t MONSTER_BYTES_LIMIT = 320 * 1024 * 1024;

size_t HiImage::bytes() const {
	size_t n = 0;
	for (int i = 0; i < 3; ++i)
		n += _lv[i]._px.size() * 4;
	return n;
}

HiMonsterSet::HiMonsterSet() : _lastUse(0), _usable(false) {
	for (int k = 0; k < KINDS; ++k) {
		_count[k] = 0;
		for (int i = 0; i < 12; ++i) {
			_frames[k][i] = nullptr;
			_tried[k][i] = false;
		}
	}
}

HiMonsterSet::~HiMonsterSet() {
	freeFrames();
}

void HiMonsterSet::freeFrames() {
	for (int k = 0; k < KINDS; ++k) {
		for (int i = 0; i < 12; ++i) {
			delete _frames[k][i];
			_frames[k][i] = nullptr;
			_tried[k][i] = false;
		}
	}
}

size_t HiMonsterSet::bytes() const {
	size_t n = 0;
	for (int k = 0; k < KINDS; ++k)
		for (int i = 0; i < 12; ++i)
			if (_frames[k][i])
				n += _frames[k][i]->bytes();
	return n;
}

/*------------------------------------------------------------------------*/

namespace {

/**
 * Area-averaging resize of premultiplied ARGB pixels
 */
void resizeArea(const Common::Array<uint32> &src, int sw, int sh, Common::Array<uint32> &dst, int dw, int dh) {
	// Horizontal pass into floats, then vertical
	Common::Array<float> tmp((size_t)dw * sh * 4);
	for (int y = 0; y < sh; ++y) {
		const uint32 *row = &src[(size_t)y * sw];
		for (int x = 0; x < dw; ++x) {
			float x0 = (float)x * sw / dw, x1 = (float)(x + 1) * sw / dw;
			int i0 = (int)x0, i1 = MIN((int)ceilf(x1), sw);
			float acc[4] = { 0, 0, 0, 0 }, wsum = 0;
			for (int i = i0; i < i1; ++i) {
				float w = MIN(x1, (float)(i + 1)) - MAX(x0, (float)i);
				if (w <= 0)
					continue;
				uint32 v = row[i];
				acc[0] += w * (v >> 24);
				acc[1] += w * ((v >> 16) & 255);
				acc[2] += w * ((v >> 8) & 255);
				acc[3] += w * (v & 255);
				wsum += w;
			}
			float *t = &tmp[((size_t)y * dw + x) * 4];
			for (int c = 0; c < 4; ++c)
				t[c] = wsum > 0 ? acc[c] / wsum : 0;
		}
	}
	dst.resize((size_t)dw * dh);
	for (int y = 0; y < dh; ++y) {
		float y0 = (float)y * sh / dh, y1 = (float)(y + 1) * sh / dh;
		int j0 = (int)y0, j1 = MIN((int)ceilf(y1), sh);
		for (int x = 0; x < dw; ++x) {
			float acc[4] = { 0, 0, 0, 0 }, wsum = 0;
			for (int j = j0; j < j1; ++j) {
				float w = MIN(y1, (float)(j + 1)) - MAX(y0, (float)j);
				if (w <= 0)
					continue;
				const float *t = &tmp[((size_t)j * dw + x) * 4];
				for (int c = 0; c < 4; ++c)
					acc[c] += w * t[c];
				wsum += w;
			}
			int v[4];
			for (int c = 0; c < 4; ++c)
				v[c] = wsum > 0 ? CLIP((int)(acc[c] / wsum + 0.5f), 0, 255) : 0;
			// Keep the colours premultiplied: never above alpha
			v[1] = MIN(v[1], v[0]);
			v[2] = MIN(v[2], v[0]);
			v[3] = MIN(v[3], v[0]);
			dst[(size_t)y * dw + x] = ((uint32)v[0] << 24) | (v[1] << 16) | (v[2] << 8) | v[3];
		}
	}
}

void buildMips(HiImage &img) {
	for (int i = 1; i < 3; ++i) {
		const HiImage::Level &p = img._lv[i - 1];
		HiImage::Level &l = img._lv[i];
		l._w = MAX(p._w / 2, 1);
		l._h = MAX(p._h / 2, 1);
		resizeArea(p._px, p._w, p._h, l._px, l._w, l._h);
	}
}

inline uint32 *rowPtr(Graphics::ManagedSurface &s, int y) {
	return (uint32 *)s.getBasePtr(0, y);
}

/**
 * Blends a premultiplied source pixel over a destination pixel
 */
inline uint32 over(uint32 s, uint32 d) {
	uint32 a = s >> 24;
	if (a == 255)
		return s;
	if (a == 0)
		return d;
	// The destination is always opaque
	const uint32 ia = 255 - a;
	uint32 r = ((s >> 16) & 255) + ((((d >> 16) & 255) * ia + 128) * 257 >> 16);
	uint32 g = ((s >> 8) & 255) + ((((d >> 8) & 255) * ia + 128) * 257 >> 16);
	uint32 b = (s & 255) + (((d & 255) * ia + 128) * 257 >> 16);
	return 0xFF000000 | (MIN(r, 255u) << 16) | (MIN(g, 255u) << 8) | MIN(b, 255u);
}

} // End of anonymous namespace

/*------------------------------------------------------------------------*/

HiRes::HiRes() : _packChecked(false), _hasPack(false), _useCounter(0), _monsterBytes(0) {
}

HiRes::~HiRes() {
	for (auto &it : _sets)
		delete it._value;
	for (auto &it : _images)
		delete it._value;
	for (auto &it : _fonts)
		delete it._value;
}

bool HiRes::fileExists(const Common::String &rel) const {
	return nodeFor(rel).isReadable();
}

bool HiRes::hasPack() {
	if (_packChecked)
		return _hasPack;
	_packChecked = true;

	// Folders that may hold the pack: set by hand, next to the game files,
	// in the extra path, or next to where the program is run from
	Common::Array<Common::FSNode> candidates;
	if (ConfMan.hasKey("xeen_art_path"))
		candidates.push_back(Common::FSNode(Common::Path(ConfMan.get("xeen_art_path"), Common::Path::kNativeSeparator)));
	static const char *const SUBS[] = { "redraw/pack", "pack", "redraw" };
	Common::Array<Common::Path> bases;
	if (ConfMan.hasKey("path"))
		bases.push_back(ConfMan.getPath("path"));
	if (ConfMan.hasKey("extrapath"))
		bases.push_back(ConfMan.getPath("extrapath"));
	bases.push_back(Common::Path("."));
	for (const Common::Path &base : bases) {
		for (const char *sub : SUBS)
			candidates.push_back(Common::FSNode(base.join(sub)));
	}

	for (const Common::FSNode &node : candidates) {
		if (!node.isDirectory())
			continue;
		if (node.getChild("pack.txt").exists() || node.getChild("ui").getChild("layout.txt").exists()
				|| node.getChild("monsters").isDirectory()) {
			// Not added to the search manager: that would scan every file of the pack
			_rootNode = node;
			_hasPack = true;
			debug(1, "Xeen art pack: %s", node.getPath().toString().c_str());
			break;
		}
	}
	return _hasPack;
}

Common::FSNode HiRes::nodeFor(const Common::String &rel) const {
	Common::FSNode n = _rootNode;
	Common::String part;
	for (uint i = 0; i <= rel.size(); ++i) {
		if (i == rel.size() || rel[i] == '/') {
			if (!part.empty())
				n = n.getChild(part);
			part.clear();
		} else {
			part += rel[i];
		}
	}
	return n;
}

bool HiRes::load(const Common::String &rel, HiImage &out, int maxSize) const {
	const Common::FSNode fn = nodeFor(rel);
	if (!fn.isReadable())
		return false;
	Common::SeekableReadStream *f = fn.createReadStream();
	if (!f)
		return false;

	Image::PNGDecoder dec;
	const bool decoded = dec.loadStream(*f);
	delete f;
	if (!decoded || !dec.getSurface())
		return false;

	const Graphics::PixelFormat fmt(4, 8, 8, 8, 8, 16, 8, 0, 24);
	const Graphics::Palette &pal = dec.getPalette();
	Graphics::Surface *s = dec.getSurface()->convertTo(fmt, pal.empty() ? nullptr : pal.data(), pal.size());
	if (!s)
		return false;

	int w = s->w, h = s->h;
	Common::Array<uint32> px((size_t)w * h);
	for (int y = 0; y < h; ++y) {
		const uint32 *row = (const uint32 *)s->getBasePtr(0, y);
		for (int x = 0; x < w; ++x) {
			uint32 v = row[x];
			uint32 a = v >> 24;
			uint32 r = ((v >> 16) & 255) * a / 255;
			uint32 g = ((v >> 8) & 255) * a / 255;
			uint32 b = (v & 255) * a / 255;
			px[(size_t)y * w + x] = (a << 24) | (r << 16) | (g << 8) | b;
		}
	}
	s->free();
	delete s;

	out._lv[0]._w = w;
	out._lv[0]._h = h;
	if (maxSize > 0 && MAX(w, h) > maxSize) {
		int nw = MAX(1, w * maxSize / MAX(w, h)), nh = MAX(1, h * maxSize / MAX(w, h));
		resizeArea(px, w, h, out._lv[0]._px, nw, nh);
		out._lv[0]._w = nw;
		out._lv[0]._h = nh;
	} else {
		out._lv[0]._px = px;
	}
	if (maxSize > 0)
		buildMips(out);
	return true;
}

const HiImage *HiRes::image(const Common::String &rel, int maxSize) {
	if (!hasPack())
		return nullptr;
	if (_images.contains(rel))
		return _images[rel];

	HiImage *img = new HiImage();
	if (!load(rel, *img, maxSize)) {
		delete img;
		img = nullptr;
	}
	_images[rel] = img;
	return img;
}

bool HiRes::readLines(const Common::String &rel, Common::StringArray &lines) const {
	const Common::FSNode fn = nodeFor(rel);
	if (!fn.isReadable())
		return false;
	Common::SeekableReadStream *f = fn.createReadStream();
	if (!f)
		return false;
	while (!f->eos()) {
		Common::String line = f->readLine();
		if (!line.empty())
			lines.push_back(line);
	}
	delete f;
	return true;
}

const HiFont *HiRes::font(const Common::String &name) {
	if (_fonts.contains(name))
		return _fonts[name];

	HiFont *font = nullptr;
	Common::StringArray lines;
	if (hasPack() && readLines("ui/fonts.txt", lines)) {
		for (const Common::String &line : lines) {
			Common::StringTokenizer tok(line, " ");
			Common::StringArray parts;
			while (!tok.empty())
				parts.push_back(tok.nextToken());
			if (parts.size() < 4 + 96 || parts[0] != name)
				continue;

			font = new HiFont();
			font->_cw = atoi(parts[1].c_str());
			font->_ch = atoi(parts[2].c_str());
			font->_ascent = atoi(parts[3].c_str());
			for (int i = 0; i < 96; ++i)
				font->_adv[i] = atoi(parts[4 + i].c_str());
			if (!load("ui/font_" + name + ".png", font->_atlas, 0)) {
				delete font;
				font = nullptr;
			}
			break;
		}
	}
	_fonts[name] = font;
	return font;
}

/*------------------------------------------------------------------------*/

HiMonsterSet *HiRes::monsterSet(int cc, int picture, int monsterId) {
	if (!hasPack())
		return nullptr;

	// A monster with its own look first, then the picture's shared one
	const Common::String shared = Common::String::format("%c%03d", cc ? 'd' : 'x', picture);
	const Common::String own = Common::String::format("%s_m%02d", shared.c_str(), monsterId);
	const Common::String *names[2] = { &own, &shared };

	for (int n = 0; n < 2; ++n) {
		const Common::String &key = *names[n];
		HiMonsterSet *set;
		if (_sets.contains(key)) {
			set = _sets[key];
		} else {
			set = new HiMonsterSet();
			set->_dir = "monsters/" + key + "/";
			static const char *const PREFIX[HiMonsterSet::KINDS] = { "idle", "attack", "hit", "death" };
			for (int k = 0; k < HiMonsterSet::KINDS; ++k) {
				int count = 0;
				while (count < HiMonsterSet::MAX_FRAMES[k] &&
						fileExists(set->_dir + Common::String::format("%s_%02d.png", PREFIX[k], count)))
					++count;
				set->_count[k] = count;
			}
			set->_usable = set->_count[HiMonsterSet::IDLE] > 0;
			_sets[key] = set;
		}
		if (set->_usable) {
			set->_lastUse = ++_useCounter;
			return set;
		}
	}
	return nullptr;
}

const HiImage *HiRes::monsterFrame(HiMonsterSet *set, int kind, int frame) {
	if (!set || kind < 0 || kind >= HiMonsterSet::KINDS)
		return nullptr;
	// Missing animations fall back to the idle one
	if (set->_count[kind] == 0)
		kind = HiMonsterSet::IDLE;
	if (set->_count[kind] == 0)
		return nullptr;
	frame = CLIP(frame, 0, set->_count[kind] - 1);

	set->_lastUse = ++_useCounter;
	if (set->_frames[kind][frame])
		return set->_frames[kind][frame];
	if (set->_tried[kind][frame])
		return nullptr;
	set->_tried[kind][frame] = true;

	static const char *const PREFIX[HiMonsterSet::KINDS] = { "idle", "attack", "hit", "death" };
	HiImage *img = new HiImage();
	if (!load(set->_dir + Common::String::format("%s_%02d.png", PREFIX[kind], frame), *img, MONSTER_MAX_SIZE)) {
		delete img;
		return nullptr;
	}
	set->_frames[kind][frame] = img;
	_monsterBytes += img->bytes();
	if (_monsterBytes > MONSTER_BYTES_LIMIT)
		trimMonsters(set);
	return img;
}

void HiRes::trimMonsters(HiMonsterSet *keep) {
	// Drop the frames of the least recently used monsters
	while (_monsterBytes > MONSTER_BYTES_LIMIT * 3 / 4) {
		HiMonsterSet *oldest = nullptr;
		for (auto &it : _sets) {
			HiMonsterSet *s = it._value;
			if (s == keep || s->bytes() == 0)
				continue;
			if (!oldest || s->_lastUse < oldest->_lastUse)
				oldest = s;
		}
		if (!oldest)
			break;
		_monsterBytes -= MIN(_monsterBytes, oldest->bytes());
		oldest->freeFrames();
	}
}

/*------------------------------------------------------------------------*/

void HiRes::blit(Graphics::ManagedSurface &dst, const HiImage &img, int x, int y) {
	blitCell(dst, img, Common::Rect(0, 0, img.width(), img.height()), x, y);
}

void HiRes::blitCell(Graphics::ManagedSurface &dst, const HiImage &img, const Common::Rect &src, int x, int y, int alpha) {
	const HiImage::Level &lv = img._lv[0];
	for (int sy = 0; sy < src.height(); ++sy) {
		int dy = y + sy;
		if (dy < 0 || dy >= dst.h)
			continue;
		int srcY = src.top + sy;
		if (srcY < 0 || srcY >= lv._h)
			continue;
		const uint32 *s = &lv._px[(size_t)srcY * lv._w];
		uint32 *d = rowPtr(dst, dy);
		for (int sx = 0; sx < src.width(); ++sx) {
			int dx = x + sx;
			int srcX = src.left + sx;
			if (dx < 0 || dx >= dst.w || srcX < 0 || srcX >= lv._w)
				continue;
			uint32 v = s[srcX];
			if (alpha < 256) {
				uint32 a = (v >> 24) * alpha >> 8;
				uint32 r = ((v >> 16) & 255) * alpha >> 8, g = ((v >> 8) & 255) * alpha >> 8, b = (v & 255) * alpha >> 8;
				v = (a << 24) | (r << 16) | (g << 8) | b;
			}
			d[dx] = over(v, d[dx]);
		}
	}
}

void HiRes::drawScaled(Graphics::ManagedSurface &dst, const HiImage &img, int left, int top,
		int size, const HiDrawParams &p, const Common::Rect &clip) {
	if (size < 2 || !img.isValid())
		return;
	int lvIdx = 0;
	for (int i = 2; i >= 0; --i) {
		if (img._lv[i]._w >= size) {
			lvIdx = i;
			break;
		}
	}
	const HiImage::Level &lv = img._lv[lvIdx];
	if (lv._w < 1 || lv._h < 1)
		return;
	const int dw = size, dh = (int)((int64)size * lv._h / lv._w);

	Common::Rect r(left, top, left + dw, top + dh);
	r.clip(clip);
	r.clip(Common::Rect(0, 0, dst.w, dst.h));
	if (r.isEmpty())
		return;

	const int64 stepX = ((int64)lv._w << 16) / dw;
	const int64 stepY = ((int64)lv._h << 16) / dh;
	const int alpha = p._alpha;

	for (int dy = r.top; dy < r.bottom; ++dy) {
		int64 fy = (((int64)(dy - top) * 2 + 1) * stepY >> 1) - 32768;
		int y0 = (int)(fy >> 16);
		int wy = (int)((fy >> 8) & 255);
		int y1 = y0 + 1;
		y0 = CLIP(y0, 0, lv._h - 1);
		y1 = CLIP(y1, 0, lv._h - 1);
		const uint32 *row0 = &lv._px[(size_t)y0 * lv._w];
		const uint32 *row1 = &lv._px[(size_t)y1 * lv._w];
		uint32 *d = rowPtr(dst, dy);

		for (int dx = r.left; dx < r.right; ++dx) {
			int sx = p._flip ? (dw - 1 - (dx - left)) : (dx - left);
			int64 fx = (((int64)sx * 2 + 1) * stepX >> 1) - 32768;
			int x0 = (int)(fx >> 16);
			int wx = (int)((fx >> 8) & 255);
			int x1 = x0 + 1;
			x0 = CLIP(x0, 0, lv._w - 1);
			x1 = CLIP(x1, 0, lv._w - 1);

			uint32 c00 = row0[x0], c10 = row0[x1], c01 = row1[x0], c11 = row1[x1];
			if (!(c00 | c10 | c01 | c11))
				continue;
			const int w00 = (256 - wx) * (256 - wy), w10 = wx * (256 - wy), w01 = (256 - wx) * wy, w11 = wx * wy;
			int a = (int)(((c00 >> 24) * w00 + (c10 >> 24) * w10 + (c01 >> 24) * w01 + (c11 >> 24) * w11) >> 16);
			if (a == 0)
				continue;
			int rr = (int)((((c00 >> 16) & 255) * w00 + ((c10 >> 16) & 255) * w10 + ((c01 >> 16) & 255) * w01 + ((c11 >> 16) & 255) * w11) >> 16);
			int gg = (int)((((c00 >> 8) & 255) * w00 + ((c10 >> 8) & 255) * w10 + ((c01 >> 8) & 255) * w01 + ((c11 >> 8) & 255) * w11) >> 16);
			int bb = (int)(((c00 & 255) * w00 + (c10 & 255) * w10 + (c01 & 255) * w01 + (c11 & 255) * w11) >> 16);

			// Tint and haze work on the premultiplied colours
			rr = rr * p._mulR >> 8;
			gg = gg * p._mulG >> 8;
			bb = bb * p._mulB >> 8;
			if (p._add) {
				rr += p._add * a >> 8;
				gg += p._add * a >> 8;
				bb += p._add * a >> 8;
			}
			if (p._haze) {
				rr = (rr * (256 - p._haze) + (p._fogR * a / 255) * p._haze) >> 8;
				gg = (gg * (256 - p._haze) + (p._fogG * a / 255) * p._haze) >> 8;
				bb = (bb * (256 - p._haze) + (p._fogB * a / 255) * p._haze) >> 8;
			}
			if (alpha < 256) {
				a = a * alpha >> 8;
				rr = rr * alpha >> 8;
				gg = gg * alpha >> 8;
				bb = bb * alpha >> 8;
			}
			a = MIN(a, 255);
			rr = MIN(rr, a);
			gg = MIN(gg, a);
			bb = MIN(bb, a);
			d[dx] = over(((uint32)a << 24) | (rr << 16) | (gg << 8) | bb, d[dx]);
		}
	}
}

void HiRes::fillRect(Graphics::ManagedSurface &dst, const Common::Rect &rect, int rr, int gg, int bb, int a) {
	Common::Rect r = rect;
	r.clip(Common::Rect(0, 0, dst.w, dst.h));
	if (r.isEmpty() || a <= 0)
		return;
	uint32 s = ((uint32)a << 24) | ((rr * a / 255) << 16) | ((gg * a / 255) << 8) | (bb * a / 255);
	for (int y = r.top; y < r.bottom; ++y) {
		uint32 *d = rowPtr(dst, y);
		for (int x = r.left; x < r.right; ++x)
			d[x] = over(s, d[x]);
	}
}

void HiRes::frameRect(Graphics::ManagedSurface &dst, const Common::Rect &r, int rr, int gg, int bb, int a, int w) {
	fillRect(dst, Common::Rect(r.left, r.top, r.right, r.top + w), rr, gg, bb, a);
	fillRect(dst, Common::Rect(r.left, r.bottom - w, r.right, r.bottom), rr, gg, bb, a);
	fillRect(dst, Common::Rect(r.left, r.top + w, r.left + w, r.bottom - w), rr, gg, bb, a);
	fillRect(dst, Common::Rect(r.right - w, r.top + w, r.right, r.bottom - w), rr, gg, bb, a);
}

int HiRes::textWidth(const HiFont *f, const Common::String &s) {
	if (!f)
		return 0;
	int w = 0;
	for (uint i = 0; i < s.size(); ++i) {
		int c = (byte)s[i];
		if (c >= 32 && c < 127)
			w += f->_adv[c - 32];
	}
	return w;
}

void HiRes::drawText(Graphics::ManagedSurface &dst, const HiFont *f, int x, int y, const Common::String &s,
		int r, int g, int b, bool shadow, int alpha) {
	if (!f || !f->isValid())
		return;
	const HiImage::Level &lv = f->_atlas._lv[0];
	for (int pass = shadow ? 0 : 1; pass < 2; ++pass) {
		int cx = x + (pass == 0 ? 1 : 0), cy = y + (pass == 0 ? 1 : 0);
		const int cr = pass == 0 ? 0 : r, cg = pass == 0 ? 0 : g, cb = pass == 0 ? 0 : b;
		const int pa = pass == 0 ? alpha * 200 / 255 : alpha;
		for (uint i = 0; i < s.size(); ++i) {
			int c = (byte)s[i];
			if (c < 32 || c >= 127)
				continue;
			int gi = c - 32;
			const int gx = (gi % 16) * f->_cw, gy = (gi / 16) * f->_ch;
			for (int py = 0; py < f->_ch; ++py) {
				int dy = cy + py;
				if (dy < 0 || dy >= dst.h)
					continue;
				const uint32 *srow = &lv._px[(size_t)(gy + py) * lv._w + gx];
				uint32 *d = rowPtr(dst, dy);
				for (int px = 0; px < f->_cw; ++px) {
					int dx = cx + px;
					if (dx < 0 || dx >= dst.w)
						continue;
					uint32 a = (srow[px] >> 24) * pa >> 8;
					if (!a)
						continue;
					uint32 sv = (a << 24) | ((cr * a / 255) << 16) | ((cg * a / 255) << 8) | (cb * a / 255);
					d[dx] = over(sv, d[dx]);
				}
			}
			cx += f->_adv[gi];
		}
	}
}

void HiRes::drawTextCentered(Graphics::ManagedSurface &dst, const HiFont *f, int cx, int y, const Common::String &s,
		int r, int g, int b, bool shadow) {
	drawText(dst, f, cx - textWidth(f, s) / 2, y, s, r, g, b, shadow);
}

void HiRes::drawTextRight(Graphics::ManagedSurface &dst, const HiFont *f, int right, int y, const Common::String &s,
		int r, int g, int b, bool shadow) {
	drawText(dst, f, right - textWidth(f, s), y, s, r, g, b, shadow);
}

Common::String HiRes::fitText(const HiFont *f, const Common::String &s, int width) {
	if (textWidth(f, s) <= width)
		return s;
	Common::String t = s;
	while (!t.empty() && textWidth(f, t + "..") > width)
		t.deleteLastChar();
	return t + "..";
}

} // End of namespace Xeen
} // End of namespace MM
