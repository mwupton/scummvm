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

#include "mm/xeen/sprites.h"
#include "mm/xeen/xeen.h"

namespace MM {
namespace Xeen {

SpriteResource::SpriteResource(const Common::Path &filename, int ccMode) {
	_data = nullptr;
	load(filename, ccMode);
}

void SpriteResource::load(const Common::Path &filename, int ccMode) {
	_filename = filename;
	File f(filename, ccMode);
	Shared::Xeen::SpriteResource::load(f);
}

void SpriteResource::draw(Window &dest, int frame, const Common::Point &destPos,
	uint flags, int scale) {
	Shared::Xeen::SpriteResource::draw(dest, frame, destPos, dest.getBounds(), flags, scale);
}

void SpriteResource::draw(int windowIndex, int frame, const Common::Point &destPos,
	uint flags, int scale) {
	Window &win = (*g_vm->_windows)[windowIndex];
	draw(win, frame, destPos, flags, scale);
}

void SpriteResource::draw(int windowIndex, int frame) {
	draw((*g_vm->_windows)[windowIndex], frame, Common::Point());
}

bool SpriteResource::measure(int frame, const Common::Point &destPos, uint flags, int scale, Common::Rect &bounds) {
	// The frame is drawn twice onto different backgrounds, so that any colour
	// that the sprite uses (including the background colour) shows up
	const uint drawFlags = flags & ~(SPRFLAG_MODE_MASK | SPRFLAG_SCENE_CLIPPED | SPRFLAG_BOTTOM_CLIPPED | SPRFLAG_RESIZE);
	Shared::Xeen::XSurface surface(SCREEN_WIDTH, SCREEN_HEIGHT);
	bounds = Common::Rect();
	bool found = false;

	for (int pass = 0; pass < 2; ++pass) {
		const byte bg = pass ? 255 : 0;
		memset(surface.getPixels(), bg, SCREEN_WIDTH * SCREEN_HEIGHT);
		Shared::Xeen::SpriteResource::draw(surface, frame, destPos, Common::Rect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT),
			drawFlags, scale);

		for (int y = 0; y < SCREEN_HEIGHT; ++y) {
			const byte *line = (const byte *)surface.getBasePtr(0, y);
			for (int x = 0; x < SCREEN_WIDTH; ++x) {
				if (line[x] == bg)
					continue;
				Common::Rect px(x, y, x + 1, y + 1);
				if (found)
					bounds.extend(px);
				else
					bounds = px;
				found = true;
			}
		}
	}
	return found;
}

} // End of namespace Xeen
} // End of namespace MM
