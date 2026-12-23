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

#include "common/hashmap.h"
#include "common/file.h"
#include "mm/xeen/screen.h"
#include "mm/xeen/files.h"
#include "mm/xeen/xeen.h"

namespace MM {
namespace Xeen {

#define MAX_ART_DRAWS 2500

static Common::String lowerName(Common::String s) {
	s.toLowercase();
	return s;
}

const HiImage *Screen::artFrame(const Common::String &name, int frame, Common::Point &off) {
	for (int pass = 0; pass < 2; ++pass) {
		const char cc = ((_vm->_files->_ccNum != 0) ^ (pass == 1)) ? 'd' : 'x';
		Common::String dir = Common::String::format("sprites/%c/%s", cc, name.c_str());

		Common::StringArray lines;
		if (_artRedir.contains(dir)) {
			dir = _artRedir[dir];
		} else {
			// A folder with its own offsets.txt uses its own pictures, even if an old same_as.txt is left in it
			const Common::String own = dir;
			Common::String target = dir;
			Common::StringArray tmp;
			if (_art.readLines(dir + "/same_as.txt", lines) && !lines.empty() && !_art.readLines(dir + "/offsets.txt", tmp)) {
				target = lines[0];
				while (!target.empty() && (target.lastChar() == '\r' || target.lastChar() == ' '))
					target.deleteLastChar();
			}
			_artRedir[own] = target;
			dir = target;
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
	if (off < 0 || off >= (ptrdiff_t)pitch * h) {
		if (res->filename().baseName().hasSuffixIgnoreCase(".mon")) {
			// Original monsters are drawn into another buffer and show as stray pixels: remember where
			const Common::Point fs = res->getFrameSize(frame);
			if (_monRects.size() > 40)
				_monRects.remove_at(0);
			_monRects.push_back(Common::Rect(pos.x - 3, pos.y - 3, pos.x + fs.x + 3, pos.y + fs.y + 3));
		}
		return false;
	}
	const int ox = (int)(off % pitch), oy = (int)(off / pitch);

	const Common::String name = lowerName(res->filename().baseName());
	Common::Point aoff;
	const HiImage *img = artFrame(name, frame, aoff);
	if (!img && !(_partyScreen && _btnDraw))
		return false;

	if (_btnDraw && !(flags & Shared::Xeen::SPRFLAG_RESIZE)) {
		const Common::Point bfs = res->getFrameSize(frame);
		const Common::Rect br(pos.x + ox, pos.y + oy, pos.x + ox + bfs.x, pos.y + oy + bfs.y);
		bool have = false;
		// Buttons never overlap: an older button that does is gone (a different dialog)
		for (int i = (int)_hiBtns.size() - 1; i >= 0; --i) {
			if (_hiBtns[i] == br)
				have = true;
			else if (!_hiBtns[i].findIntersectingRect(br).isEmpty())
				_hiBtns.remove_at(i);
		}
		if (!have && _hiBtns.size() < 64)
			_hiBtns.push_back(br);
	}
	if (!img)
		return false;
	const int RES = name.hasSuffix(".til") ? 12 : 4;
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
	d->_night = nightOutdoors() && !name.hasSuffix(".sky") && !name.contains("lava") && !name.contains("ember");
	d->_dim = roofedMap() && name.hasSuffix(".srf") && (name.contains("water") || name.contains("grass") || name.contains("snow") || name.contains("swamp") || name.contains("desert") || name.contains("dirt"));
	d->_img = img;
	d->_flip = flip;
	d->_fac16 = fac;
	const int W = img->width(), H = img->height();
	const int ax = flip ? fs.x * RES - aoff.x - W : aoff.x;
	d->_ix = px * RES + (ax * fac) / 16 + W * (16 - fac) / 32;
	d->_iy = py * RES + (aoff.y * fac) / 16;
	d->_res = RES;
	const int sw = W * fac / 16, sh = H * fac / 16;

	Common::Rect clip(bounds.left + ox, bounds.top + oy, bounds.right + ox, bounds.bottom + oy);
	clip.clip(Common::Rect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT));
	d->_clip4 = Common::Rect(clip.left * RES, clip.top * RES, clip.right * RES, clip.bottom * RES);

	Common::Rect foot(d->_ix / RES, d->_iy / RES, (d->_ix + sw + RES - 1) / RES, (d->_iy + sh + RES - 1) / RES);
	if (fac == 16)
		foot.extend(Common::Rect(px, py, px + fs.x, py + fs.y));
	foot.clip(clip);
	if (foot.isEmpty()) {
		delete d;
		return false;
	}
	d->_artFoot = foot;
	// Only the 3D view is dimmed at night, never the interface pictures
	if (d->_night && !HUD_VIEW_SRC.contains(foot.left + foot.width() / 2, foot.top + foot.height() / 2))
		d->_night = false;
	if (fac != 16) {
		// The original sprite is scaled around its own origin: look wider, shrink when it is drawn
		foot.extend(Common::Rect(px - fs.x, py - fs.y, px + fs.x * 2, py + fs.y * 2));
		foot.clip(clip);
		d->_wide = true;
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

	if (d->_wide) {
		const Common::Rect wf = d->_foot;
		const int wfw = wf.width();
		Common::Rect nf = d->_artFoot;
		for (int y = 0; y < wf.height(); ++y) {
			const byte *s = (const byte *)getBasePtr(wf.left, wf.top + y);
			for (int x = 0; x < wfw; ++x)
				if (s[x] != d->_bg[y * wfw + x])
					nf.extend(Common::Rect(wf.left + x, wf.top + y, wf.left + x + 1, wf.top + y + 1));
		}
		Common::Array<byte> nb;
		const int nw = nf.width();
		nb.resize(nw * nf.height());
		for (int y = 0; y < nf.height(); ++y)
			memcpy(&nb[y * nw], &d->_bg[(nf.top - wf.top + y) * wfw + (nf.left - wf.left)], nw);
		d->_bg = nb;
		d->_foot = nf;
		d->_wide = false;
	}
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
	bool watchAll = false;
	if (d->_core.empty() || (foot.width() * foot.height() > 3000 && (int)d->_core.size() * 20 < foot.width() * foot.height())) {
		watchAll = true;
		d->_core.clear();
		d->_coreVal.clear();
		// The original sprite changed nothing (it matches what was there): watch every pixel
		for (int y = 0; y < foot.height(); ++y) {
			const byte *s = (const byte *)getBasePtr(foot.left, foot.top + y);
			for (int x = 0; x < fw; ++x) {
				d->_core.push_back(y * fw + x);
				d->_coreVal.push_back(s[x]);
			}
		}
	}

	if (_btnDraw) {
		// A button picture that overlaps an older one replaces it
		for (int i = (int)_artDraws.size() - 1; i >= 0; --i) {
			if (_artDraws[i]->_foot != foot && _artDraws[i]->_btn && !_artDraws[i]->_foot.findIntersectingRect(foot).isEmpty()) {
				delete _artDraws[i];
				_artDraws.remove_at(i);
			}
		}
		d->_btn = true;
	}
	// A picture that is opaque, covers a whole older footprint and is drawn on every pixel
	// of its own (full-screen scenes such as the laughing Xeen) hides the older ones: drop them
	// so they are not composited on every update
	if (!_btnDraw && d->_img && !d->_night && foot.width() * foot.height() >= 300 * 180) {
		bool isOpaque = true;
		const HiImage::Level &lv = d->_img->_lv[0];
		for (uint i = 0; i < lv._px.size() && isOpaque; i += 7)
			isOpaque = (lv._px[i] >> 24) == 255;
		const int W = d->_img->width() * d->_fac16 / 16 / d->_res, H = d->_img->height() * d->_fac16 / 16 / d->_res;
		const Common::Rect pic(d->_ix / d->_res, d->_iy / d->_res, d->_ix / d->_res + W, d->_iy / d->_res + H);
		if (isOpaque && pic.contains(foot)) {
			d->_full = foot.width() * foot.height() >= 300 * 180;
			for (int i = (int)_artDraws.size() - 1; i >= 0; --i) {
				if (!_artDraws[i]->_btn && pic.contains(_artDraws[i]->_foot)) {
					delete _artDraws[i];
					_artDraws.remove_at(i);
				}
			}
		}
	}
	// Older pictures that this one covers are gone
	for (int i = (int)_artDraws.size() - 1; i >= 0; --i) {
		if (_artDraws[i]->_foot == foot && _artDraws[i]->_img == d->_img) {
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

void Screen::textBegin(const byte *cell, bool reduced) {
	_txtCur = false;
	if (!_hires || !_art.hasPack())
		return;
	const byte *base = (const byte *)getPixels();
	const ptrdiff_t off = cell - base;
	if (off < 0 || off >= (ptrdiff_t)pitch * h)
		return;
	const int sx = (int)(off % pitch), sy = (int)(off / pitch);
	if (sx + 8 > SCREEN_WIDTH || sy + 9 > SCREEN_HEIGHT)
		return;
	_txtCell = HiTextCell();
	_txtCell._r = Common::Rect(sx, sy, sx + 8, sy + 9);
	_txtCell._bg.resize(8 * 9);
	for (int y = 0; y < 9; ++y)
		memcpy(&_txtCell._bg[y * 8], getBasePtr(sx, sy + y), 8);
	_txtReduced = reduced;
	_txtCur = true;
}

void Screen::textEnd(int ch, int advance) {
	if (!_txtCur)
		return;
	_txtCur = false;
	HiTextCell &c = _txtCell;
	int hist[256];
	memset(hist, 0, sizeof(hist));
	for (int y = 0; y < 9; ++y) {
		const byte *s = (const byte *)getBasePtr(c._r.left, c._r.top + y);
		for (int x = 0; x < 8; ++x) {
			if (s[x] != c._bg[y * 8 + x]) {
				c._core.push_back(y * 8 + x);
				c._coreVal.push_back(s[x]);
				++hist[s[x]];
			}
		}
	}
	if (c._core.empty()) {
		// Spaces and blanks: they only move the run on
		if (!_textRuns.empty() && ch == ' ' && _textRuns.back()->_endX == c._r.left && _textRuns.back()->_cells[0]._r.top == c._r.top) {
			_textRuns.back()->_text += ' ';
			_textRuns.back()->_endX += advance;
		}
		return;
	}
	int best = 0;
	for (int i = 1; i < 256; ++i)
		if (hist[i] > hist[best])
			best = i;

	HiTextRun *run = _textRuns.empty() ? nullptr : _textRuns.back();
	if (run && run->_cells[0]._r.top == c._r.top && run->_color == best && run->_reduced == _txtReduced
			&& c._r.left - run->_endX > 0 && c._r.left - run->_endX <= 6
			&& !(ch >= 'A' && ch <= 'Z' && run->_text.size() > 1 && run->_text.lastChar() >= 'a' && run->_text.lastChar() <= 'z' && run->_cells[0]._r.top >= 125 && run->_cells[0]._r.top < 140)) {
		// A space was skipped
		run->_text += ' ';
		run->_endX = c._r.left;
	}
	if (run && run->_endX == c._r.left && run->_cells[0]._r.top == c._r.top && run->_color == best && run->_reduced == _txtReduced) {
		run->_text += (char)ch;
		run->_endX = c._r.left + advance;
		run->_cells.push_back(c);
		return;
	}

	// A new run: older text at the same place is gone
	for (int i = (int)_textRuns.size() - 1; i >= 0; --i) {
		if (_textRuns[i]->_cells[0]._r.top == c._r.top && c._r.left < _textRuns[i]->_endX && c._r.left + MAX(advance, 1) > _textRuns[i]->_cells[0]._r.left) {
			delete _textRuns[i];
			_textRuns.remove_at(i);
		}
	}
	if (_textRuns.size() >= 3000) {
		delete _textRuns[0];
		_textRuns.remove_at(0);
	}
	run = new HiTextRun();
	run->_color = best;
	run->_reduced = _txtReduced;
	run->_text = Common::String::format("%c", ch);
	run->_endX = c._r.left + advance;
	run->_cells.push_back(c);
	_textRuns.push_back(run);
}

void Screen::applyText(const Graphics::ManagedSurface &base, const Common::Rect &game, int ox, int oy, int scale) {
	if (scale < 2)
		return;
	const HiFont *font = hf(scale >= 3 ? "b18" : "b13");
	const HiFont *fontSmall = hf(scale >= 3 ? "b15" : "r11");
	if (!font || !font->isValid())
		return;

	// The end of the previous word: a word that goes on right behind it (the coloured hot key letter
	// and the rest of the word) is set directly after it
	int prevRight = -1000, prevTop = -1000, prevEndPx = 0;
	if (_partyScreen) {
		// "Create E": the first letter of the next label was written in the same run
		for (int i = 0; i < (int)_textRuns.size(); ++i) {
			HiTextRun *run = _textRuns[i];
			const uint n = run->_text.size();
			if (n < 3 || (run->_cells.size() != n && run->_cells.size() != n - 1) || run->_text[n - 2] != ' ' || run->_cells[0]._r.top < 100)
				continue;
			const uint nc = run->_cells.size();
			HiTextRun *tail = new HiTextRun();
			tail->_cells.push_back(run->_cells[nc - 1]);
			tail->_text = Common::String(run->_text.c_str() + n - 1);
			tail->_color = run->_color;
			tail->_reduced = run->_reduced;
			tail->_endX = run->_endX;
			run->_endX = run->_cells[nc - 2]._r.right;
			run->_cells.resize(nc - (nc == n ? 2 : 1));
			run->_text = Common::String(run->_text.c_str(), n - 2);
			_textRuns.insert_at(i + 1, tail);
		}
	}
	// The party screen sets its labels apart from where they were written: all the old glyphs
	// are taken off first and the new text goes on afterwards
	for (int pass = 0; pass < (_partyScreen ? 2 : 1); ++pass) {
	const bool doRestore = !_partyScreen || pass == 0, doDraw = !_partyScreen || pass == 1;
	prevRight = -1000;
	prevTop = -1000;
	prevEndPx = 0;
	for (int i = 0; i < (int)_textRuns.size(); ++i) {
		HiTextRun *run = _textRuns[i];
		Common::Rect box = run->_cells[0]._r;
		for (uint k = 1; k < run->_cells.size(); ++k)
			box.extend(run->_cells[k]._r);
		if (box.findIntersectingRect(game).isEmpty())
			continue;
		// Text of the screen under a window is drawn by that screen itself
		if (_create._on && !game.contains(box))
			continue;

		// Still the original glyphs?
		uint total = 0, bad = 0;
		for (uint k = 0; k < run->_cells.size(); ++k) {
			const HiTextCell &c = run->_cells[k];
			for (uint j = 0; j < c._core.size(); ++j) {
				const int x = c._r.left + c._core[j] % 8, y = c._r.top + c._core[j] / 8;
				++total;
				if (*(const byte *)base.getBasePtr(x, y) != c._coreVal[j])
					++bad;
			}
		}
		if (bad * 2 > total) {
			// Only the screen itself shows that the text is gone, the other surfaces are copies
			if ((const void *)&base == (const void *)this && !_partyScreen) {
				delete run;
				_textRuns.remove_at(i--);
			}
			continue;
		}

		// Put back what was under the glyphs
		for (uint k = 0; doRestore && k < run->_cells.size(); ++k) {
			const HiTextCell &c = run->_cells[k];
			Common::Array<byte> isCore(72, 0);
			for (uint j = 0; j < c._core.size(); ++j)
				isCore[c._core[j]] = 1;
			for (int y = 0; y < 9; ++y) {
				for (int x = 0; x < 8; ++x) {
					const int gx = c._r.left + x, gy = c._r.top + y;
					if (!game.contains(Common::Point(gx, gy)))
						continue;
					const byte idx = isCore[y * 8 + x] ? c._bg[y * 8 + x] : *(const byte *)base.getBasePtr(gx, gy);
					if (_skinPanel) {
						// Text on a button picture: the picture is already there
						bool onArt = false;
						for (uint q = 0; q < _artDraws.size() && !onArt; ++q)
							onArt = _artDraws[q]->_btn && _artDraws[q]->_foot.contains(gx, gy);
						if (onArt)
							continue;
					}
					if (_skinPanel && _skinBg[idx] && !inButtonPlate(gx, gy)) {
						// The parchment shows here: put it back
						if (const HiImage *parch = _art.image("ui/window_parchment.png")) {
							const Common::Rect cell(ox + (gx - game.left) * scale, oy + (gy - game.top) * scale,
								ox + (gx - game.left + 1) * scale, oy + (gy - game.top + 1) * scale);
							drawNineSlice(_out, *parch, _panelRect, _panelM, 0, &cell);
						}
						continue;
					}
					const uint32 col = skinColor(idx, gx, gy);
					for (int sy = 0; sy < scale; ++sy) {
						uint32 *d = (uint32 *)_out.getBasePtr(ox + (gx - game.left) * scale, oy + (gy - game.top) * scale + sy);
						for (int sx = 0; sx < scale; ++sx)
							d[sx] = col;
					}
				}
			}
		}

		if (!doDraw)
			continue;
		// The text, with the pack font
		const HiFont *f = run->_reduced ? fontSmall : font;
		uint32 col = _palArgb[run->_color];
		if (_skinOn && run->_text.size() == 1 && ((run->_text[0] | 0x20) >= 'a' && (run->_text[0] | 0x20) <= 'z')) {
			// Hot key letters: dark red like the headings
			const int lum = (((col >> 16) & 0xFF) * 3 + ((col >> 8) & 0xFF) * 6 + (col & 0xFF)) / 10;
			if (lum > 110)
				col = 0xFF000000 | (150 << 16) | (32 << 8) | 24;
		} else if (_skinOn && (run->_text.size() > 1 || (run->_text[0] >= '0' && run->_text[0] <= '9'))) {
			// Bright text colours do not read on the parchment: darken them, keeping the hue
			const int r = (col >> 16) & 0xFF, g = (col >> 8) & 0xFF, b = col & 0xFF;
			const int lum = (r * 3 + g * 6 + b) / 10;
			if (lum > 110) {
				const int k = 110 * 256 / lum * 70 / 100;
				col = 0xFF000000u | ((r * k >> 8) << 16) | ((g * k >> 8) << 8) | (b * k >> 8);
			}
		}
		const int boxW = (run->_endX - run->_cells[0]._r.left) * scale;
		const int textW = HiRes::textWidth(f, run->_text);
		int tx = ox + (run->_cells[0]._r.left - game.left) * scale + (textW > boxW ? -MIN((textW - boxW) / 2, scale * 2) : 0);
		// Centred lines stay centred with the pack font, which has other letter widths
		const int boxMid2 = run->_cells[0]._r.left + run->_endX, gameMid2 = game.left + game.right;
		if (abs(boxMid2 - gameMid2) <= 4 && run->_text.size() > 2)
			tx = ox + ((boxMid2 * scale) - (game.left * 2 * scale)) / 2 - textW / 2;
		if (run->_cells[0]._r.left == prevRight && run->_cells[0]._r.top == prevTop)
			tx = prevEndPx;
		if (_partyScreen) {
			// Labels under the buttons are centred on their button
			auto owner = [&](const HiTextRun *o) -> int {
				const Common::Rect &orc = o->_cells[0]._r;
				const int mid = (orc.left + o->_endX) / 2;
				int best = -1, bestD = 1000;
				for (uint bi = 0; bi < _hiBtns.size(); ++bi) {
					const Common::Rect &bb = _hiBtns[bi];
					if (orc.top < bb.bottom - 2 || orc.top > bb.bottom + 14)
						continue;
					const int d = abs(mid - (bb.left + bb.right) / 2);
					if (d < bestD) {
						bestD = d;
						best = bi;
					}
				}
				return bestD <= 24 ? best : -1;
			};
			const int bi = owner(run);
			if (bi >= 0) {
				const Common::Rect &b = _hiBtns[bi];
				const Common::Rect &rc = run->_cells[0]._r;
				int total = 0, before = 0;
				for (uint j = 0; j < _textRuns.size(); ++j) {
					const HiTextRun *o = _textRuns[j];
					if (abs(o->_cells[0]._r.top - rc.top) > 2 || owner(o) != bi)
						continue;
					const int w = HiRes::textWidth(o->_reduced ? fontSmall : font, o->_text);
					total += w;
					if (o->_cells[0]._r.left < rc.left)
						before += w;
				}
				tx = ox + ((b.left + b.right) * scale - (game.left * 2 * scale)) / 2 - total / 2 + before;
			}
		}
		prevRight = run->_endX;
		prevTop = run->_cells[0]._r.top;
		prevEndPx = tx + textW;
		const int cy = oy + (run->_cells[0]._r.top - game.top) * scale + scale * 9 / 2;
		HiRes::drawText(_out, f, tx, cy - f->_ch / 2, run->_text, (col >> 16) & 0xFF, (col >> 8) & 0xFF, col & 0xFF, false);
	}
	}
}

void Screen::pruneButtons() {
	if (_partyScreen)
		return;
	// A button is only there while its picture is still on the screen
	for (int i = (int)_artDraws.size() - 1; i >= 0; --i) {
		HiArtDraw *d = _artDraws[i];
		if (!d->_btn || d->_core.empty())
			continue;
		const int fw = d->_foot.width();
		uint bad = 0;
		for (uint k = 0; k < d->_core.size(); ++k) {
			const int x = d->_foot.left + d->_core[k] % fw, y = d->_foot.top + d->_core[k] / fw;
			if (*(const byte *)getBasePtr(x, y) != d->_coreVal[k])
				++bad;
		}
		if (bad * 2 > d->_core.size()) {
			delete d;
			_artDraws.remove_at(i);
		}
	}
	for (int i = (int)_hiBtns.size() - 1; i >= 0; --i) {
		bool live = false;
		for (uint k = 0; k < _artDraws.size() && !live; ++k)
			live = _artDraws[k]->_btn && !_artDraws[k]->_foot.findIntersectingRect(_hiBtns[i]).isEmpty();
		if (!live)
			_hiBtns.remove_at(i);
	}
}

void Screen::clearArt() {
	for (uint i = 0; i < _artDraws.size(); ++i)
		delete _artDraws[i];
	_artDraws.clear();
}

void Screen::applyArt(const Graphics::ManagedSurface &base, const Common::Rect &game, int ox, int oy, int scale) {
	// Pictures that were drawn later cover the older ones: their pixels are not a sign
	// that the older picture is gone. Go from the newest to the oldest
	const bool owner = (const void *)&base == (const void *)this;
	Common::Array<byte> later(SCREEN_WIDTH * SCREEN_HEIGHT, 0);
	Common::Array<int16> newest(SCREEN_WIDTH * SCREEN_HEIGHT, -1);
	Common::Array<byte> valid(_artDraws.size(), 1);
	for (int i = (int)_artDraws.size() - 1; i >= 0; --i) {
		HiArtDraw *d = _artDraws[i];
		if (d->_foot.findIntersectingRect(game).isEmpty())
			continue;
		if (_deathMode && d->_pre) {
			valid[i] = 0;
			continue;
		}
		const int fw = d->_foot.width();
		uint bad = 0;
		for (uint k = 0; k < d->_core.size(); ++k) {
			const int x = d->_foot.left + d->_core[k] % fw, y = d->_foot.top + d->_core[k] / fw;
			if (!later[y * SCREEN_WIDTH + x] && *(const byte *)base.getBasePtr(x, y) != d->_coreVal[k])
				++bad;
		}
		// Inside a dialog the parchment can share colours with a picture that is gone: a picture
		// that is only partly there is not shown
		if (_skinOn && !d->_btn && bad * 40 > d->_core.size()) {
			valid[i] = 0;
			continue;
		}
		// A big picture (the sky) can be mostly covered by walls and still be there
		const bool big = false;
		if (big ? bad * 20 > d->_core.size() * 19 : bad * 2 > d->_core.size()) {
			// Only the screen itself says that the picture is gone: the other surfaces are copies
			// that can differ
			valid[i] = 0;
			if (owner) {
				delete d;
				_artDraws.remove_at(i);
				valid.remove_at(i);
			}
			continue;
		}
		for (uint k = 0; k < d->_core.size(); ++k) {
			const int x = d->_foot.left + d->_core[k] % fw, y = d->_foot.top + d->_core[k] / fw;
			later[y * SCREEN_WIDTH + x] = 1;
			if (newest[y * SCREEN_WIDTH + x] < 0)
				newest[y * SCREEN_WIDTH + x] = i;
		}
	}

	Common::Array<byte> written((game.width()) * game.height(), 0);
	// A valid, fully opaque full-screen picture hides everything drawn before it
	int firstDraw = 0;
	for (int i = (int)_artDraws.size() - 1; i >= 0 && !_skinOn; --i) {
		const HiArtDraw *d = _artDraws[i];
		if (valid[i] && d->_full && !d->_flip && d->_fac16 == 16 && !d->_night && !d->_dim && d->_foot.contains(game)) {
			firstDraw = i;
			break;
		}
	}
	for (int i = firstDraw; i < (int)_artDraws.size(); ++i) {
		HiArtDraw *d = _artDraws[i];
		const Common::Rect inter = d->_foot.findIntersectingRect(game);
		if (inter.isEmpty() || !valid[i])
			continue;
		if (i == firstDraw && d->_full && !_skinOn && !d->_flip && d->_fac16 == 16 && !d->_night && !d->_dim && d->_foot.contains(game)) {
			// Fast path: plain copy of the picture, one sample for each output pixel
			const HiImage::Level &flv = d->_img->_lv[0];
			const int res = d->_res;
			for (int gy = inter.top; gy < inter.bottom; ++gy) {
				for (int sy = 0; sy < scale; ++sy) {
					uint32 *dst = (uint32 *)_out.getBasePtr(ox + (inter.left - game.left) * scale, oy + (gy - game.top) * scale + sy);
					const int tpy = (gy * 16 * res + ((sy * 2 + 1) * 8 * res) / scale) / 16;
					const int ay = tpy - d->_iy;
					for (int gx = inter.left; gx < inter.right; ++gx) {
						for (int sx = 0; sx < scale; ++sx, ++dst) {
							const int tpx = (gx * 16 * res + ((sx * 2 + 1) * 8 * res) / scale) / 16;
							const int ax = tpx - d->_ix;
							if (tpx < d->_clip4.left || tpx >= d->_clip4.right || tpy < d->_clip4.top || tpy >= d->_clip4.bottom ||
									ax < 0 || ax >= flv._w || ay < 0 || ay >= flv._h)
								continue;
							const uint32 sp = flv._px[ay * flv._w + ax];
							const uint32 a = sp >> 24;
							if (a == 255) {
								*dst = sp;
							} else if (a) {
								const uint32 c = *dst, ia = 255 - a;
								const uint32 r = ((sp >> 16) & 0xFF) + (((c >> 16) & 0xFF) * ia) / 255;
								const uint32 g = ((sp >> 8) & 0xFF) + (((c >> 8) & 0xFF) * ia) / 255;
								const uint32 b = (sp & 0xFF) + ((c & 0xFF) * ia) / 255;
								*dst = 0xFF000000 | (MIN(r, 255U) << 16) | (MIN(g, 255U) << 8) | MIN(b, 255U);
							}
						}
					}
				}
			}
			continue;
		}
		// Inside a dialog only pictures that lie within the window belong to it
		if (_skinOn && !d->_btn && game.findIntersectingRect(d->_foot) != d->_foot)
			continue;
		const int fw = d->_foot.width();

		Common::Array<byte> core(d->_bg.size(), 0);
		Common::Array<byte> cval(d->_bg.size(), 0);
		for (uint k = 0; k < d->_core.size(); ++k) {
			core[d->_core[k]] = 1;
			cval[d->_core[k]] = d->_coreVal[k];
		}

		const HiImage &img = *d->_img;
		const HiImage::Level &lv = img._lv[0];
		for (int gy = inter.top; gy < inter.bottom; ++gy) {
			for (int gx = inter.left; gx < inter.right; ++gx) {
				const int fi = (gy - d->_foot.top) * fw + (gx - d->_foot.left);
				// Inside a dialog: something else was drawn over this pixel after the picture
				if (core[fi] && !_skinOn && newest[gy * SCREEN_WIDTH + gx] <= i && *(const byte *)base.getBasePtr(gx, gy) != cval[fi]) {
					bool monster = false;
					for (uint q = 0; q < _monRects.size() && !monster; ++q)
						monster = _monRects[q].contains(gx, gy);
					if (!monster)
						continue;
				}
				if (_skinOn && (core[fi] ? *(const byte *)base.getBasePtr(gx, gy) != cval[fi] : *(const byte *)base.getBasePtr(gx, gy) != d->_bg[fi]))
					continue;
				const byte idx = core[fi] ? d->_bg[fi] : *(const byte *)base.getBasePtr(gx, gy);
				const int wi = (gy - game.top) * game.width() + (gx - game.left);
				const bool layered = written[wi] != 0 && core[fi];
				const uint32 under = skinColor(idx, gx, gy);
				bool opq = true;
				for (int sy = 0; sy < scale; ++sy) {
					const int py = gy * 4 + (sy * 4 + 2) / scale; (void)py;
					uint32 *dst = (uint32 *)_out.getBasePtr(ox + (gx - game.left) * scale, oy + (gy - game.top) * scale + sy);
					for (int sx = 0; sx < scale; ++sx) {
						uint32 c = core[fi] ? ((layered || _artKeep) ? dst[sx] : under) : dst[sx];
						// Average samples of the picture when it is shrunk
						const int res = d->_res;
						const int n = CLIP((res * 16 + scale * d->_fac16 - 1) / (scale * d->_fac16), 1, 8);
						uint32 sa = 0, sr = 0, sg = 0, sb = 0, cnt = 0;
						for (int ty = 0; ty < n; ++ty) {
							for (int tx = 0; tx < n; ++tx) {
								++cnt;
								// position in 1/16 of a pixel of the picture
								const int fx = gx * 16 * res + ((sx * 2 * n + 2 * tx + 1) * 8 * res) / (n * scale);
								const int fy = gy * 16 * res + ((sy * 2 * n + 2 * ty + 1) * 8 * res) / (n * scale);
								const int tpx = fx / 16, tpy = fy / 16;
								if (tpx < d->_clip4.left || tpx >= d->_clip4.right || tpy < d->_clip4.top || tpy >= d->_clip4.bottom)
									continue;
								int ax = (tpx - d->_ix) * 16 / d->_fac16;
								const int ay = (tpy - d->_iy) * 16 / d->_fac16;
								if (d->_flip)
									ax = lv._w - 1 - ax;
								if (ax < 0 || ax >= lv._w || ay < 0 || ay >= lv._h)
									continue;
								uint32 sp = lv._px[ay * lv._w + ax];
								if (d->_fac16 > 16) {
									// Enlarged: bilinear on the picture, in 1/16 of a picture pixel
									int ux = (fx - d->_ix * 16) * 16 / d->_fac16 - 8;
									const int uy = (fy - d->_iy * 16) * 16 / d->_fac16 - 8;
									if (d->_flip)
										ux = lv._w * 16 - 16 - ux;
									const int x0 = (ux >> 4), y0 = (uy >> 4), wx = ux & 15, wy = uy & 15;
									uint32 acc[4] = { 0, 0, 0, 0 };
									for (int q = 0; q < 4; ++q) {
										const int qx = CLIP(x0 + (q & 1), 0, lv._w - 1), qy = CLIP(y0 + (q >> 1), 0, lv._h - 1);
										const int wgt = ((q & 1) ? wx : 16 - wx) * ((q >> 1) ? wy : 16 - wy);
										const uint32 qp = lv._px[qy * lv._w + qx];
										acc[0] += (qp >> 24) * wgt; acc[1] += ((qp >> 16) & 0xFF) * wgt;
										acc[2] += ((qp >> 8) & 0xFF) * wgt; acc[3] += (qp & 0xFF) * wgt;
									}
									sp = ((acc[0] >> 8) << 24) | ((acc[1] >> 8) << 16) | ((acc[2] >> 8) << 8) | (acc[3] >> 8);
								}
								sa += sp >> 24;
								if (d->_night) {
									sr += (((sp >> 16) & 0xFF) * 97) >> 8; sg += (((sp >> 8) & 0xFF) * 115) >> 8; sb += ((sp & 0xFF) * 174) >> 8;
								} else if (d->_dim) {
									sr += (((sp >> 16) & 0xFF) * 102) >> 8; sg += (((sp >> 8) & 0xFF) * 115) >> 8; sb += ((sp & 0xFF) * 133) >> 8;
								} else {
									sr += (sp >> 16) & 0xFF; sg += (sp >> 8) & 0xFF; sb += sp & 0xFF;
								}
							}
						}
						const int taps = cnt;
						if (sa / taps < 250)
							opq = false;
						if (!sa && !core[fi]) {
							// nothing of this picture here, keep what is already there
							continue;
						}
						if (core[fi] && !layered && !_artKeep && sa / taps < 64) {
							// The original sprite had a pixel here but the new picture has none, and what
							// lay behind was not redrawn: take the colour of the nearest finished pixel to the left
							for (int k = 1; k <= 6; ++k) {
								const int nx = gx - k;
								if (nx < game.left)
									break;
								const int nfi = fi - k;
								if (nx >= d->_foot.left && core[nfi])
									continue;
								c = ((const uint32 *)_out.getBasePtr(ox + (nx - game.left) * scale + sx, oy + (gy - game.top) * scale + sy))[0];
								break;
							}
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
				if (core[fi] || opq)
					written[wi] = 1;
			}
		}
	}
	applyText(base, game, ox, oy, scale);
}

} // End of namespace Xeen
} // End of namespace MM

namespace MM {
namespace Xeen {

bool Screen::roofedMap() const {
	if (!_vm->_map || _vm->_map->_isOutdoors)
		return false;
	const Common::String kind = Res.TERRAIN_TYPES[_vm->_map->mazeData()._wallKind];
	return kind == "cave" || kind == "dung" || kind == "cstl";
}

bool Screen::nightOutdoors() const {
	if (!_vm->_party || !_vm->_map)
		return false;
	const int id = _vm->_party->_mazeId;
	return _vm->_map->_isOutdoors && _vm->_party->_isNight
		&& !((id >= 89 && id <= 112) || id == 128 || id == 129);
}

} // End of namespace Xeen
} // End of namespace MM
