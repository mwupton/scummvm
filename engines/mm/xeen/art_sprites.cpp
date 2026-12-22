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

// Redrawn versions of the original sprites (item plaques, equipment, spell
// effects ...). The original sprite is still drawn into the 8-bit screen so
// that the game logic does not change; the redrawn picture is put over the
// scaled screen for as long as the original pixels are still there

#include "common/file.h"
#include "mm/xeen/screen.h"
#include "mm/xeen/files.h"
#include "mm/xeen/xeen.h"

namespace MM {
namespace Xeen {

#define MAX_ART_DRAWS 400

static Common::String lowerName(Common::String s) {
	s.toLowercase();
	return s;
}

const HiImage *Screen::artFrame(const Common::String &name, int frame, Common::Point &off) {
	for (int pass = 0; pass < 2; ++pass) {
		const char cc = ((_vm->_files->_ccNum != 0) ^ (pass == 1)) ? 'd' : 'x';
		Common::String dir = Common::String::format("sprites/%c/%s", cc, name.c_str());

		Common::StringArray lines;
		if (_art.readLines(dir + "/same_as.txt", lines)) {
			dir = lines[0];
			while (!dir.empty() && (dir.lastChar() == '\r' || dir.lastChar() == ' '))
				dir.deleteLastChar();
		}

		if (!_artOffsets.contains(dir)) {
			Common::HashMap<int, Common::Point> &m = _artOffsets[dir];
			lines.clear();
			if (_art.readLines(dir + "/offsets.txt", lines)) {
				for (uint i = 0; i < lines.size(); ++i) {
					int n, x, y;
					Common::String ln = lines[i];
					for (uint k = 0; k < ln.size(); ++k)
						if (ln[k] == ',')
							ln.setChar(' ', k);
					if (sscanf(ln.c_str(), "%d %d %d", &n, &x, &y) == 3)
						m[n] = Common::Point(x, y);
				}
			}
		}

		const Common::HashMap<int, Common::Point> &m = _artOffsets[dir];
		if (!m.contains(frame))
			continue;
		const HiImage *img = _art.image(Common::String::format("%s/%02d.png", dir.c_str(), frame));
		if (img) {
			off = m[frame];
			return img;
		}
	}
	return nullptr;
}

bool Screen::artBegin(const Shared::Xeen::SpriteResource *res, const Shared::Xeen::XSurface &dest, int frame,
		const Common::Point &pos, const Common::Rect &bounds, uint flags, int scale) {
	_artCur = nullptr;
	if (!_hires || !_art.hasPack() || (flags & Shared::Xeen::SPRFLAG_RESIZE))
		return false;
	if (frame < 0 || dest.getPixels() == nullptr)
		return false;

	// Where on the screen is the destination?
	const byte *base = (const byte *)getPixels();
	const ptrdiff_t off = (const byte *)dest.getPixels() - base;
	if (off < 0 || off >= (ptrdiff_t)pitch * h)
		return false;
	const int ox = (int)(off % pitch), oy = (int)(off / pitch);

	const Common::String name = lowerName(res->filename().baseName());
	Common::Point aoff;
	const HiImage *img = artFrame(name, frame, aoff);
	if (!img)
		return false;

	const Common::Point fs = res->getFrameSize(frame);
	const int px = pos.x + ox, py = pos.y + oy;
	const bool flip = (flags & Shared::Xeen::SPRFLAG_HORIZ_FLIPPED) != 0;

	static const uint SCALE_TABLE[] = {
		0xFFFF, 0xFFEF, 0xEFEF, 0xEFEE, 0xEEEE, 0xEEAE, 0xAEAE, 0xAEAA,
		0xAAAA, 0xAA8A, 0x8A8A, 0x8A88, 0x8888, 0x8880, 0x8080, 0x8000
	};
	int fac = 16;
	if (scale & Shared::Xeen::SCALE_ENLARGE) {
		fac = 32;
	} else if (scale & Shared::Xeen::SCALE_MASK) {
		fac = 0;
		for (uint m = SCALE_TABLE[scale & 15]; m; m >>= 1)
			fac += m & 1;
	}
	if (fac == 0)
		return false;

	HiArtDraw *d = new HiArtDraw();
	d->_img = img;
	d->_flip = flip;
	d->_fac16 = fac;
	const int W = img->width(), H = img->height();
	const int ax = flip ? fs.x * 4 - aoff.x - W : aoff.x;
	d->_ix = px * 4 + (ax * fac) / 16 + W * (16 - fac) / 32;
	d->_iy = py * 4 + (aoff.y * fac) / 16;
	const int sw = W * fac / 16, sh = H * fac / 16;

	Common::Rect clip(bounds.left + ox, bounds.top + oy, bounds.right + ox, bounds.bottom + oy);
	clip.clip(Common::Rect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT));
	d->_clip4 = Common::Rect(clip.left * 4, clip.top * 4, clip.right * 4, clip.bottom * 4);

	Common::Rect foot(d->_ix / 4, d->_iy / 4, (d->_ix + sw + 3) / 4, (d->_iy + sh + 3) / 4);
	if (fac == 16)
		foot.extend(Common::Rect(px, py, px + fs.x, py + fs.y));
	foot.clip(clip);
	if (foot.isEmpty()) {
		delete d;
		return false;
	}
	d->_foot = foot;

	const int fw = foot.width();
	d->_bg.resize(fw * foot.height());
	for (int y = 0; y < foot.height(); ++y)
		memcpy(&d->_bg[y * fw], getBasePtr(foot.left, foot.top + y), fw);

	_artCur = d;
	return true;
}

void Screen::artEnd() {
	HiArtDraw *d = _artCur;
	_artCur = nullptr;
	if (!d)
		return;

	const Common::Rect &foot = d->_foot;
	const int fw = foot.width();
	for (int y = 0; y < foot.height(); ++y) {
		const byte *s = (const byte *)getBasePtr(foot.left, foot.top + y);
		for (int x = 0; x < fw; ++x) {
			if (s[x] != d->_bg[y * fw + x]) {
				d->_core.push_back(y * fw + x);
				d->_coreVal.push_back(s[x]);
			}
		}
	}
	if (d->_core.empty()) {
		delete d;
		return;
	}

	// Older pictures that this one covers are gone
	for (int i = (int)_artDraws.size() - 1; i >= 0; --i) {
		if (foot.contains(_artDraws[i]->_foot)) {
			delete _artDraws[i];
			_artDraws.remove_at(i);
		}
	}
	if (_artDraws.size() >= MAX_ART_DRAWS) {
		delete _artDraws[0];
		_artDraws.remove_at(0);
	}
	_artDraws.push_back(d);
}

void Screen::clearArt() {
	for (uint i = 0; i < _artDraws.size(); ++i)
		delete _artDraws[i];
	_artDraws.clear();
}

void Screen::applyArt(const Graphics::ManagedSurface &base, const Common::Rect &game, int ox, int oy, int scale) {
	for (int i = 0; i < (int)_artDraws.size(); ++i) {
		HiArtDraw *d = _artDraws[i];
		const Common::Rect inter = d->_foot.findIntersectingRect(game);
		if (inter.isEmpty())
			continue;

		// Still the original pixels?
		const int fw = d->_foot.width();
		uint bad = 0;
		for (uint k = 0; k < d->_core.size(); ++k) {
			const int x = d->_foot.left + d->_core[k] % fw, y = d->_foot.top + d->_core[k] / fw;
			if (*(const byte *)base.getBasePtr(x, y) != d->_coreVal[k])
				++bad;
		}
		if (bad * 2 > d->_core.size()) {
			delete d;
			_artDraws.remove_at(i--);
			continue;
		}

		Common::Array<byte> core(d->_bg.size(), 0);
		for (uint k = 0; k < d->_core.size(); ++k)
			core[d->_core[k]] = 1;

		const HiImage &img = *d->_img;
		const HiImage::Level &lv = img._lv[0];
		for (int gy = inter.top; gy < inter.bottom; ++gy) {
			for (int gx = inter.left; gx < inter.right; ++gx) {
				const int fi = (gy - d->_foot.top) * fw + (gx - d->_foot.left);
				const byte idx = core[fi] ? d->_bg[fi] : *(const byte *)base.getBasePtr(gx, gy);
				const uint32 under = _palArgb[idx];
				for (int sy = 0; sy < scale; ++sy) {
					const int py = gy * 4 + (sy * 4 + 2) / scale; (void)py;
					uint32 *dst = (uint32 *)_out.getBasePtr(ox + (gx - game.left) * scale, oy + (gy - game.top) * scale + sy);
					for (int sx = 0; sx < scale; ++sx) {
						uint32 c = under;
						// Average a few samples of the picture when it is shrunk
						const int taps = (scale != 4) ? 4 : 1;
						uint32 sa = 0, sr = 0, sg = 0, sb = 0;
						for (int t = 0; t < taps; ++t) {
							// position in 1/16 of a pixel of the 4x picture
							int fx, fy;
							if (taps == 1) {
								fx = (gx * 4 + (sx * 4 + 2) / scale) * 16;
								fy = py * 16;
							} else {
								fx = gx * 64 + (sx * 4 + 1 + (t & 1) * 2) * 16 / scale;
								fy = gy * 64 + (sy * 4 + 1 + (t >> 1) * 2) * 16 / scale;
							}
							const int tpx = fx / 16, tpy = fy / 16;
							if (tpx < d->_clip4.left || tpx >= d->_clip4.right || tpy < d->_clip4.top || tpy >= d->_clip4.bottom)
								continue;
							int ax = (tpx - d->_ix) * 16 / d->_fac16;
							const int ay = (tpy - d->_iy) * 16 / d->_fac16;
							if (d->_flip)
								ax = lv._w - 1 - ax;
							if (ax < 0 || ax >= lv._w || ay < 0 || ay >= lv._h)
								continue;
							const uint32 sp = lv._px[ay * lv._w + ax];
							sa += sp >> 24; sr += (sp >> 16) & 0xFF; sg += (sp >> 8) & 0xFF; sb += sp & 0xFF;
						}
						if (sa) {
							const uint32 a = sa / taps;
							const uint32 ia = 255 - a;
							const uint32 r = sr / taps + (((c >> 16) & 0xFF) * ia) / 255;
							const uint32 g = sg / taps + (((c >> 8) & 0xFF) * ia) / 255;
							const uint32 b = sb / taps + ((c & 0xFF) * ia) / 255;
							c = 0xFF000000 | (MIN(r, 255U) << 16) | (MIN(g, 255U) << 8) | MIN(b, 255U);
						}
						dst[sx] = c;
					}
				}
			}
		}
	}
}

} // End of namespace Xeen
} // End of namespace MM
