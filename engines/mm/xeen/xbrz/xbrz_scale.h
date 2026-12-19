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

#ifndef XEEN_XBRZ_SCALE_H
#define XEEN_XBRZ_SCALE_H

// Small wrapper around the bundled xBRZ scaler (see xbrz/COPYING), so that
// engine code does not need to include the standard library headers it uses

namespace MM {
namespace Xeen {

/**
 * Scales an image of 0x00RRGGBB pixels by the given factor (2 - 6)
 */
void xbrzScale(int factor, const unsigned int *src, unsigned int *dest, int srcWidth, int srcHeight);

} // End of namespace Xeen
} // End of namespace MM

#endif
