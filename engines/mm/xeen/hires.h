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

#ifndef XEEN_HIRES_H
#define XEEN_HIRES_H

#include "common/array.h"
#include "common/hashmap.h"
#include "common/fs.h"
#include "common/path.h"
#include "common/rect.h"
#include "common/str.h"
#include "graphics/managed_surface.h"

namespace MM {
namespace Xeen {

/**
 * Size of the true-color output used when the redrawn art is enabled
 */
#define HI_WIDTH 1280
#define HI_HEIGHT 720

/**
 * An RGBA picture loaded from the art pack. Pixels are premultiplied ARGB
 * (alpha in the top byte). Large pictures keep a chain of half-size copies
 * so that they can be scaled down smoothly
 */
struct HiImage {
	struct Level {
		int _w, _h;
		Common::Array<uint32> _px;
		Level() : _w(0), _h(0) {}
	};
	Level _lv[3];

	bool isValid() const { return _lv[0]._w > 0; }
	int width() const { return _lv[0]._w; }
	int height() const { return _lv[0]._h; }
	size_t bytes() const;
};

/**
 * A bitmap font whose glyphs (ASCII 32-126) are cut from an atlas
 */
struct HiFont {
	HiImage _atlas;
	int _cw, _ch, _ascent;
	int _adv[96];
	HiFont() : _cw(0), _ch(0), _ascent(0) { memset(_adv, 0, sizeof(_adv)); }
	bool isValid() const { return _atlas.isValid(); }
};

/**
 * How a picture is drawn by drawScaled
 */
struct HiDrawParams {
	bool _flip;
	int _mulR, _mulG, _mulB;	// 256 = unchanged
	int _add;					// 0-255 white added (scaled by alpha)
	int _fogR, _fogG, _fogB;
	int _haze;					// 0-256 mix towards the fog colour
	int _alpha;					// 0-256
	HiDrawParams() : _flip(false), _mulR(256), _mulG(256), _mulB(256), _add(0),
		_fogR(0), _fogG(0), _fogB(0), _haze(0), _alpha(256) {}
};

/**
 * The animations of one monster picture
 */
struct HiMonsterSet {
	enum Kind { IDLE = 0, ATTACK = 1, HIT = 2, DEATH = 3, KINDS = 4 };
	static const int MAX_FRAMES[KINDS];

	Common::String _dir;
	int _count[KINDS];
	HiImage *_frames[KINDS][12];
	bool _tried[KINDS][12];
	uint32 _lastUse;
	bool _usable;

	HiMonsterSet();
	~HiMonsterSet();
	void freeFrames();
	size_t bytes() const;
};

/**
 * Loads and draws the redrawn art in an external pack
 * (redraw/pack next to the game files)
 */
class HiRes {
private:
	Common::FSNode _rootNode;
	bool _packChecked;
	bool _hasPack;
	Common::HashMap<Common::String, HiMonsterSet *> _sets;
	Common::HashMap<Common::String, HiImage *> _images;
	Common::HashMap<Common::String, HiFont *> _fonts;
	uint32 _useCounter;
	size_t _monsterBytes;

	bool fileExists(const Common::String &rel) const;
	void trimMonsters(HiMonsterSet *keep);
public:
	HiRes();
	~HiRes();

	/**
	 * Returns true if the art pack (at least its monsters or HUD) was found
	 */
	bool hasPack();

	/**
	 * Loads a picture from the pack, with an optional limit on its size.
	 * Pictures are cached. Returns null if the file is missing
	 */
	const HiImage *image(const Common::String &rel, int maxSize = 0);

	/**
	 * Loads a picture without caching it
	 */
	bool load(const Common::String &rel, HiImage &out, int maxSize = 0) const;

	/**
	 * Returns a font from the pack: name is the id used in fonts.txt
	 */
	const HiFont *font(const Common::String &name);

	/**
	 * Returns the animations for a monster picture, or null if the pack has
	 * none for it. cc is 0 for XEEN.CC and 1 for DARK.CC, picture is the
	 * number of the sprite file and monsterId the index in the monster list
	 */
	HiMonsterSet *monsterSet(int cc, int picture, int monsterId);
	/** True if the picture is already in memory */
	bool isCached(const Common::String &rel) const { return _images.contains(rel); }
	/** True if the file exists in the pack */
	bool hasFile(const Common::String &rel) const { return nodeFor(rel).isReadable(); }
	/** Folder of the art pack, for log lines */
	Common::String rootPath() const { return _rootNode.getPath().toString(Common::Path::kNativeSeparator); }

	/**
	 * Returns a frame of a monster animation, loading it when first needed
	 */
	const HiImage *monsterFrame(HiMonsterSet *set, int kind, int frame);

	/**
	 * Reads a text file of the pack
	 */
	bool readLines(const Common::String &rel, Common::StringArray &lines) const;
	Common::FSNode nodeFor(const Common::String &rel) const;

	/*---- Drawing ----*/

	static uint32 pack(int a, int r, int g, int b) { return ((uint32)a << 24) | (r << 16) | (g << 8) | b; }

	/**
	 * Draws a picture at its own size
	 */
	static void blit(Graphics::ManagedSurface &dst, const HiImage &img, int x, int y);

	/**
	 * Draws part of a picture (atlas cell)
	 */
	static void blitCell(Graphics::ManagedSurface &dst, const HiImage &img, const Common::Rect &src,
		int x, int y, int alpha = 256);

	/**
	 * Draws a picture scaled to a square of the given size, using the mip level
	 * that matches best and bilinear sampling
	 */
	static void drawScaled(Graphics::ManagedSurface &dst, const HiImage &img, int left, int top,
		int size, const HiDrawParams &p, const Common::Rect &clip);

	/**
	 * Fills a rectangle with a colour and alpha (0-255)
	 */
	static void fillRect(Graphics::ManagedSurface &dst, const Common::Rect &r, int rr, int gg, int bb, int a = 255);

	/**
	 * Draws a one pixel outline
	 */
	static void frameRect(Graphics::ManagedSurface &dst, const Common::Rect &r, int rr, int gg, int bb, int a = 255, int w = 1);

	/**
	 * Text drawing with the pack fonts
	 */
	static int textWidth(const HiFont *f, const Common::String &s);
	static void drawText(Graphics::ManagedSurface &dst, const HiFont *f, int x, int y, const Common::String &s,
		int r, int g, int b, bool shadow = true, int alpha = 256);
	static void drawTextCentered(Graphics::ManagedSurface &dst, const HiFont *f, int cx, int y, const Common::String &s,
		int r, int g, int b, bool shadow = true);
	static void drawTextRight(Graphics::ManagedSurface &dst, const HiFont *f, int right, int y, const Common::String &s,
		int r, int g, int b, bool shadow = true);
	static Common::String fitText(const HiFont *f, const Common::String &s, int width);
};

} // End of namespace Xeen
} // End of namespace MM

#endif
