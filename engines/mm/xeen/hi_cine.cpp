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

#include "common/system.h"
#include "common/tokenizer.h"
#include "graphics/cursorman.h"
#include "graphics/managed_surface.h"
#include "mm/xeen/screen.h"
#include "mm/xeen/xeen.h"

namespace MM {
namespace Xeen {

/*
 * Cinematic movie scenes: a redrawn picture with a slow camera move, cut-out layers and
 * talking mouths, shown over the window while the original movie loops keep running
 * underneath (sound, waiting, subtitles and skipping stay as they were).
 * Scene data is in pack/movies/scenes.txt, see redraw/movies/MOVIES.md
 */

static double ease(double t) {
	t = CLIP(t, 0.0, 1.0);
	return t * t * (3.0 - 2.0 * t);
}

static bool g_cineMouseHidden = false;

bool Screen::cineShow(const Common::String &id) {
	cineEnd();
	if (!_hires || !_art.hasPack())
		return false;

	if (!_cineLinesLoaded) {
		_cineLinesLoaded = true;
		_art.readLines("movies/scenes.txt", _cineLines);
	}

	debug(1, "Cine scene %s", id.c_str());
	// A scene is only played if scenes.txt has a "scene <id>" line for it
	bool listed = false;
	for (uint i = 0; i < _cineLines.size() && !listed; ++i) {
		Common::StringTokenizer t(_cineLines[i], " \t");
		Common::String a = t.empty() ? Common::String() : t.nextToken();
		Common::String b = t.empty() ? Common::String() : t.nextToken();
		listed = (a == "scene" && b == id);
	}
	if (!listed)
		return false;
	// A picture that is not in memory yet takes a while to load: show black meanwhile,
	// not the screen that was there
	const Common::String bgRel = "movies/" + id + ".png";
	if (!_art.isCached(bgRel) && _art.hasFile(bgRel)) {
		_out.fillRect(Common::Rect(0, 0, HI_WIDTH, HI_HEIGHT), 0xFF000000);
		g_system->copyRectToScreen(_out.getPixels(), _out.pitch, 0, 0, HI_WIDTH, HI_HEIGHT);
		updateScreen();
	}
	CineScene sc;
	sc._id = id;
	sc._bg = _art.image("movies/" + id + ".png");
	if (!sc._bg)
		return false;

	// A window of the whole picture, if the scene file says nothing else
	for (int i = 0; i < 4; ++i)
		sc._from[i] = sc._to[i] = 0;
	sc._from[2] = sc._to[2] = sc._bg->width();
	sc._from[3] = sc._to[3] = sc._bg->height();

	for (uint i = 0; i < _cineLines.size(); ++i) {
		Common::StringTokenizer tok(_cineLines[i], " \t");
		Common::StringArray w;
		while (!tok.empty())
			w.push_back(tok.nextToken());
		if (w.size() < 3 || w[0].hasPrefix("#") || w[1] != id)
			continue;
		if (w[0] == "scene") {
			for (uint k = 2; k + 1 < w.size(); ++k) {
				if (w[k] == "view" && k + 4 < w.size()) {
					for (int j = 0; j < 4; ++j)
						sc._from[j] = sc._to[j] = atof(w[k + 1 + j].c_str());
					k += 4;
				} else if (w[k] == "to" && k + 4 < w.size()) {
					for (int j = 0; j < 4; ++j)
						sc._to[j] = atof(w[k + 1 + j].c_str());
					k += 4;
				} else if (w[k] == "secs") {
					sc._secs = atof(w[k + 1].c_str());
					++k;
				}
			}
		} else if (w[0] == "layer" && w.size() >= 6) {
			CineLayer l;
			l._name = w[2];
			l._x = atoi(w[3].c_str());
			l._y = atoi(w[4].c_str());
			int frames = 1;
			for (uint k = 5; k < w.size(); ++k) {
				if (w[k] == "frames" && k + 1 < w.size())
					frames = MAX(1, atoi(w[++k].c_str()));
				else if (w[k] == "fps" && k + 1 < w.size())
					l._fps = MAX(1, atoi(w[++k].c_str()));
				else if (w[k] == "loop")
					l._mode = 0;
				else if (w[k] == "talk")
					l._mode = 1;
				else if (w[k] == "once")
					l._mode = 2;
			}
			for (int f = 0; f < frames; ++f) {
				const HiImage *img = _art.image(Common::String::format("movies/%s_%s_%02d.png", id.c_str(), l._name.c_str(), f));
				if (!img && frames == 1)
					img = _art.image("movies/" + id + "_" + l._name + ".png");
				if (img)
					l._imgs.push_back(img);
			}
			if (!l._imgs.empty())
				sc._layers.push_back(l);
		} else if (w[0] == "drift" && w.size() >= 5) {
			for (uint k = 0; k < sc._layers.size(); ++k) {
				if (sc._layers[k]._name == w[2]) {
					sc._layers[k]._dx = atof(w[3].c_str());
					sc._layers[k]._dy = atof(w[4].c_str());
				}
			}
		} else if (w[0] == "mirror" && w.size() >= 6) {
			for (int j = 0; j < 4; ++j)
				sc._mir[j] = atof(w[2 + j].c_str());
			// optional: oval cx cy rx ry (the monster is clipped to it)
			if (w.size() >= 11 && w[6] == "oval") {
				for (int j = 0; j < 4; ++j)
					sc._ov[j] = atof(w[7 + j].c_str());
				sc._oval = sc._ov[2] > 0 && sc._ov[3] > 0;
			}
		} else if (w[0] == "overlay" && w.size() >= 6) {
			// Part of the original 320x200 screen (the scroll with its text) kept on top
			sc._overlays.push_back(Common::Rect(atoi(w[2].c_str()), atoi(w[3].c_str()),
				atoi(w[2].c_str()) + atoi(w[4].c_str()), atoi(w[3].c_str()) + atoi(w[5].c_str())));
		}
	}

	if (sc._mir[2] <= 0) {
		// no mirror line: the middle of the picture
		sc._mir[0] = sc._bg->width() * 0.35; sc._mir[1] = sc._bg->height() * 0.1;
		sc._mir[2] = sc._bg->width() * 0.3; sc._mir[3] = sc._bg->height() * 0.6;
	}
	sc._t0 = g_system->getMillis();
	sc._on = true;
	// No mouse pointer over a movie scene
	if (!g_cineMouseHidden && CursorMan.isVisible()) {
		CursorMan.showMouse(false);
		g_cineMouseHidden = true;
	}
	_cine = sc;
	return true;
}

bool Screen::cineMonster(int picture, int monsterId, int kind, int frame, int dx, int dy) {
	if (!_cine._on || !_hires || !_art.hasPack())
		return false;
	HiMonsterSet *set = _art.monsterSet(_vm->_files->_ccNum ? 1 : 0, picture, monsterId);
	if (!set)
		return false;
	int k = kind ? HiMonsterSet::ATTACK : HiMonsterSet::IDLE, f = frame;
	if (kind) {
		// the original has three attack frames: spread them over the redrawn ones
		const int n = MAX(1, set->_count[HiMonsterSet::ATTACK]);
		f = CLIP(frame * (n - 1) / 2, 0, n - 1);
	}
	_cine._monImg = _art.monsterFrame(set, k, f);
	_cine._monDx = dx * 4;
	_cine._monDy = dy * 4;
	return _cine._monImg != nullptr;
}

void Screen::cineEnd() {
	if (g_cineMouseHidden) {
		g_cineMouseHidden = false;
		CursorMan.showMouse(true);
	}
	_cine = CineScene();
}

void Screen::renderCine() {
	const uint32 now = g_system->getMillis();
	const double t = (now - _cine._t0) / 1000.0;
	const double e = _cine._secs > 0 ? ease(t / _cine._secs) : 1.0;

	double v[4];
	for (int i = 0; i < 4; ++i)
		v[i] = _cine._from[i] + (_cine._to[i] - _cine._from[i]) * e;
	if (v[2] < 16)
		v[2] = 16;
	// 16:9 window: the width of the view decides, the height is cut from the middle
	const double vh = v[2] * HI_HEIGHT / HI_WIDTH;
	const double vx = v[0], vy = v[1] + v[3] / 2 - vh / 2;
	const double sc = HI_WIDTH / v[2];

	_out.fillRect(Common::Rect(0, 0, HI_WIDTH, HI_HEIGHT), 0xFF000000);
	const Common::Rect all(0, 0, HI_WIDTH, HI_HEIGHT);
	HiDrawParams p;
	HiRes::drawScaled(_out, *_cine._bg, (int)(-vx * sc), (int)(-vy * sc), (int)(_cine._bg->width() * sc + 0.5), p, all);

	const bool voice = _vm->_sound && _vm->_sound->isSoundPlaying();
	for (uint i = 0; i < _cine._layers.size(); ++i) {
		const CineLayer &l = _cine._layers[i];
		if (l._name == "front")
			continue;		// drawn after the monster
		const int n = l._imgs.size();
		int f = 0;
		const int tick = (int)(t * l._fps);
		if (l._mode == 1) {
			// 0 is a closed mouth, 1 to n-1 are open ones while a voice sounds
			f = (voice && n > 1) ? 1 + tick % (n - 1) : 0;
		} else if (l._mode == 2) {
			f = MIN(tick, n - 1);
		} else {
			f = tick % n;
		}
		const HiImage *img = l._imgs[f];
		const double lx = l._x + l._dx * t, ly = l._y + l._dy * t;
		HiRes::drawScaled(_out, *img, (int)((lx - vx) * sc), (int)((ly - vy) * sc), (int)(img->width() * sc + 0.5), p, all);
	}

	if (_cine._monImg) {
		const HiImage *m = _cine._monImg;
		const double k = _cine._mir[3] / m->height();
		const double ww = m->width() * k;
		const double mx = _cine._mir[0] + _cine._mir[2] / 2 - ww / 2 + _cine._monDx, my = _cine._mir[1] + _cine._monDy;
		Graphics::ManagedSurface saved;
		if (_cine._oval) {
			saved.create(HI_WIDTH, HI_HEIGHT, _out.format);
			saved.blitFrom(_out);
		}
		HiRes::drawScaled(_out, *m, (int)((mx - vx) * sc), (int)((my - vy) * sc), (int)(ww * sc + 0.5), p, all);
		if (_cine._oval) {
			// Put back everything outside the oval
			for (int y = 0; y < HI_HEIGHT; ++y) {
				const double py = (y / sc + vy - _cine._ov[1]) / _cine._ov[3];
				int x0 = 0, x1 = -1;
				if (fabs(py) < 1.0) {
					const double hw = _cine._ov[2] * sqrt(1.0 - py * py);
					x0 = CLIP((int)((_cine._ov[0] - hw - vx) * sc), 0, HI_WIDTH);
					x1 = CLIP((int)((_cine._ov[0] + hw - vx) * sc), 0, HI_WIDTH);
				}
				uint32 *d = (uint32 *)_out.getBasePtr(0, y);
				const uint32 *o = (const uint32 *)saved.getBasePtr(0, y);
				for (int x = 0; x < HI_WIDTH; ++x) {
					if (x < x0 || x >= x1)
						d[x] = o[x];
				}
			}
		}
	}

	// Layers that must lie over the monster (the figures in front of the mirror)
	for (uint i = 0; i < _cine._layers.size(); ++i) {
		const CineLayer &l = _cine._layers[i];
		if (l._name != "front")
			continue;
		const int n = l._imgs.size();
		const int f = l._mode == 2 ? MIN((int)(t * l._fps), n - 1) : (int)(t * l._fps) % n;
		const HiImage *img = l._imgs[f];
		HiRes::drawScaled(_out, *img, (int)((l._x - vx) * sc), (int)((l._y - vy) * sc), (int)(img->width() * sc + 0.5), p, all);
	}

	// Parts of the original screen that must stay (the unrolled scroll and its text)
	if (!_cine._overlays.empty()) {
		const int ox = (HI_WIDTH - 960) / 2;
		for (uint i = 0; i < _cine._overlays.size(); ++i) {
			const Common::Rect &r = _cine._overlays[i];
			for (int y = r.top; y < r.bottom && y < SCREEN_HEIGHT; ++y) {
				const byte *src = (const byte *)getBasePtr(0, y);
				for (int x = r.left; x < r.right && x < SCREEN_WIDTH; ++x) {
					const uint32 c = _palArgb[src[x]];
					const Common::Rect cell(ox + x * 36 / 10, y * 36 / 10, ox + (x + 1) * 36 / 10 + 1, (y + 1) * 36 / 10 + 1);
					_out.fillRect(cell, c);
				}
			}
		}
	}

	// Subtitles in the pack font: whole words, up to two lines, centred in a dark band
	// at the bottom, about twice the size of the old single line
	if (!_cine._subtitle.empty()) {
		const HiFont *f = _art.font("b18");
		if (f) {
			const int maxW = 1180;
			const double scales[] = { 1.8, 1.5, 1.25, 1.0 };
			Common::StringArray lines;
			double k = 1.0;
			for (int si = 0; si < 4; ++si) {
				k = scales[si];
				lines.clear();
				Common::String cur;
				Common::StringTokenizer wt(_cine._subtitle, " ");
				while (!wt.empty()) {
					const Common::String w = wt.nextToken();
					const Common::String t = cur.empty() ? w : cur + " " + w;
					if (!cur.empty() && HiRes::textWidth(f, t) * k > maxW) {
						lines.push_back(cur);
						cur = w;
					} else {
						cur = t;
					}
				}
				if (!cur.empty())
					lines.push_back(cur);
				if (lines.size() <= 2)
					break;
			}
			const int lineH = (int)(f->_ch * k + 0.5);
			const int bandH = (int)lines.size() * lineH + 14;
			const int bandTop = HI_HEIGHT - 6 - bandH;
			HiRes::fillRect(_out, Common::Rect(0, bandTop, HI_WIDTH, HI_HEIGHT - 6), 0, 0, 0, 160);
			for (uint li = 0; li < lines.size(); ++li) {
				// The line is drawn white on black at the font size, then scaled up
				const int tw = HiRes::textWidth(f, lines[li]) + 4, th = f->_ch + 2;
				Graphics::ManagedSurface tmp(tw, th, _out.format);
				tmp.fillRect(Common::Rect(0, 0, tw, th), 0xFF000000);
				HiRes::drawText(tmp, f, 2, 1, lines[li], 255, 255, 255, false);
				const int dw = (int)(tw * k), dh = (int)(th * k);
				const int dx0 = (HI_WIDTH - dw) / 2, dy0 = bandTop + 7 + (int)li * lineH;
				for (int pass = 0; pass < 2; ++pass) {
					const int off = pass == 0 ? 2 : 0;	// shadow first
					const int cr = pass == 0 ? 0 : 255, cg = pass == 0 ? 0 : 244, cb = pass == 0 ? 0 : 214;
					for (int y = 0; y < dh; ++y) {
						const int oy = dy0 + y + off;
						if (oy < 0 || oy >= HI_HEIGHT)
							continue;
						const uint32 *src = (const uint32 *)tmp.getBasePtr(0, MIN((int)(y / k), th - 1));
						uint32 *d = (uint32 *)_out.getBasePtr(0, oy);
						for (int x = 0; x < dw; ++x) {
							const int ox = dx0 + x + off;
							if (ox < 0 || ox >= HI_WIDTH)
								continue;
							const int a = (src[MIN((int)(x / k), tw - 1)] >> 16) & 255;
							if (!a)
								continue;
							const uint32 c = d[ox];
							const int r = (((c >> 16) & 255) * (255 - a) + cr * a) / 255;
							const int g = (((c >> 8) & 255) * (255 - a) + cg * a) / 255;
							const int b = ((c & 255) * (255 - a) + cb * a) / 255;
							d[ox] = 0xFF000000 | (r << 16) | (g << 8) | b;
						}
					}
				}
			}
		}
	}

	// Fades of the original (the palette brightness)
	if (_cineFade < 256) {
		for (int y = 0; y < HI_HEIGHT; ++y) {
			uint32 *d = (uint32 *)_out.getBasePtr(0, y);
			for (int x = 0; x < HI_WIDTH; ++x) {
				const uint32 c = d[x];
				d[x] = 0xFF000000 | ((((c >> 16) & 255) * _cineFade >> 8) << 16) |
					((((c >> 8) & 255) * _cineFade >> 8) << 8) | ((c & 255) * _cineFade >> 8);
			}
		}
	}
}

} // End of namespace Xeen
} // End of namespace MM
