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
#include "common/system.h"
#include "gui/message.h"
#include "graphics/cursorman.h"
#include "graphics/paletteman.h"
#include "graphics/surface.h"
#include "mm/xeen/screen.h"
#include "mm/xeen/resources.h"
#include "mm/xeen/window.h"
#include "graphics/font.h"
#include "graphics/fontman.h"
#include "mm/xeen/xeen.h"
#include "mm/xeen/spells.h"
#include "mm/xeen/files.h"
#include "mm/xeen/hud_art.h"

namespace MM {
namespace Xeen {

namespace {

// Portrait positions in the original interface
const int FACE_X[6] = { 10, 45, 81, 117, 153, 189 };
const int FACE_Y = 150;
const int GEM_Y = 184;

// Text styles: colour indexes 1-3 of a glyph (body, shadow, outline)
enum TextStyle { TS_INK = 0, TS_HEAD, TS_OK, TS_BAD, TS_VALUE, TS_GOLD, TS_ENGRAVED, TS_DIM, TS_BLUE };

const byte STYLE_RGB[TEXT_STYLES][3][3] = {
	{ { 57, 60, 57 }, { 57, 60, 57 }, { 0, 0, 0 } },			// Ink
	{ { 90, 40, 20 }, { 150, 30, 20 }, { 0, 0, 0 } },			// Heading
	{ { 20, 100, 20 }, { 20, 100, 20 }, { 0, 0, 0 } },			// Good
	{ { 160, 30, 20 }, { 160, 30, 20 }, { 0, 0, 0 } },			// Bad
	{ { 30, 24, 20 }, { 106, 238, 82 }, { 30, 24, 20 } },		// Green value
	{ { 30, 24, 20 }, { 238, 206, 82 }, { 30, 24, 20 } },		// Gold
	{ { 28, 28, 28 }, { 28, 28, 28 }, { 215, 215, 215 } },		// Engraved
	{ { 120, 90, 70 }, { 120, 90, 70 }, { 0, 0, 0 } },			// Faded
	{ { 20, 70, 225 }, { 20, 70, 225 }, { 0, 0, 0 } }			// Blue
};
// Which glyph colour indexes are drawn for each style (bit 1-3)
const byte STYLE_MASK[TEXT_STYLES] = { 0x6, 0x6, 0x6, 0x6, 0xE, 0xE, 0xE, 0x6, 0x6 };

// Extra action buttons, in the bottom bar
struct HudButton {
	const HudArt *_icon;
	const char *_label;
	Common::KeyCode _key;
	uint16 _ascii;
	byte _flags;
};

const HudButton HUD_BUTTON_DEFS[HUD_BUTTONS] = {
	{ &ART_ICON_REC, "Record", Common::KEYCODE_z, 'Z', Common::KBD_SHIFT },
	{ &ART_ICON_CAST, "Cast", Common::KEYCODE_z, 'z', 0 },
	{ &ART_ICON_JOURNAL, "Journal", Common::KEYCODE_j, 'j', 0 },
	{ &ART_ICON_SAVE, "Save F7", Common::KEYCODE_F7, 0, 0 },
	{ &ART_ICON_LOAD, "Load F8", Common::KEYCODE_F8, 0, 0 },
	{ &ART_ICON_TELEPORT, "Teleport", Common::KEYCODE_t, 't', 0 }
};

Common::Rect hudButtonRect(int idx) {
	int bx = 342 + (idx % 3) * 98, by = HUD_BOTTOM_Y + 7 + (idx / 3) * 34;
	return Common::Rect(bx, by, bx + 94, by + 24);
}

// Live regions of the original screen that are shown in the new layout
const Common::Rect LOGO_SRC(233, 4, 315, 70);
const Common::Point LOGO_DEST(HUD_RIGHT_X + 3, 4);
const Common::Rect ICONS_SRC(233, 72, 315, 140);
const Common::Point ICONS_DEST(160, HUD_BOTTOM_Y + 6);
const Common::Rect ARROWS_SRC(233, 144, 315, 192);
const Common::Point ARROWS_DEST(248, HUD_BOTTOM_Y + 16);

Common::Rect partyRow(int i) {
	return Common::Rect(0, 3 + i * 46, HUD_LEFT_W, 3 + i * 46 + 45);
}

} // End of anonymous namespace

Screen::Screen(XeenEngine *vm) : _vm(vm) {
	_fadeIn = false;
	_inFade = false;
	_cineFade = 256;
	_cineLinesLoaded = false;
	_artCur = nullptr;
	_hudLastUpdate = 0;
	_hudSpellCaster = nullptr;
	_hudSpellSelected = -1;
	_hudItemCharacter = nullptr;
	_hudItemSelected = nullptr;
	_hudItemPage = 0;
	_hudTeleportActive = false;
	_hudTeleportSel = 0;
	_hudJournalActive = false;
	_hudMapActive = false;
	_viewCacheOk = false;
	_hudJournalSel = 0;
	_hudJournalTab = 0;
	_hudItemCategory = 0;
	_hudCharacter = nullptr;
	_hudCharSheet = false;
	_hudCharCursor = 0;
	_viewIconsLoaded = false;
	_boostActive = false;
	_boostMode = 0;
	_boostValue = 0;
	_baseCacheValid = false;
	_layoutActive = false;
	_classicDepth = 0;
	_partyScreen = false;
	_batDepthValid = false;
	_hires = hiresWanted();
	_hiMode = HM_CLASSIC;
	_hiLastMode = HM_CLASSIC;
	_hiLastDraw = 0;
	_hiLayoutLoaded = false;
	_hiHudOk = false;
	_mouseDown = false;
	_hiLastDown = false;
	_monsterScale = ConfMan.hasKey("xeen_monster_scale") ? CLIP(ConfMan.getInt("xeen_monster_scale"), 20, 150) : 66;
	Common::fill(&_flashUntil[0], &_flashUntil[40], 0);
	Common::fill(&_curPal[0], &_curPal[PALETTE_SIZE], 0);
	Common::fill(&_palArgb[0], &_palArgb[256], 0xFF000000);
	if (_hires) {
		_out.create(HI_WIDTH, HI_HEIGHT, Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24));
		_out.clear(0xFF000000);
		Shared::Xeen::g_paletteGrabber = [](byte *pal) { g_vm->_screen->grabGamePalette(pal); };
		Shared::Xeen::g_spriteArtBegin = [](const Shared::Xeen::SpriteResource *res, const Shared::Xeen::XSurface &dest,
				int frame, const Common::Point &pos, const Common::Rect &bounds, uint flags, int scale) {
			return g_vm->_screen->artBegin(res, dest, frame, pos, bounds, flags, scale);
		};
		Shared::Xeen::g_spriteArtEnd = []() { g_vm->_screen->artEnd(); };
		installAudioHooks();
	}
	Common::fill(&_boostBefore[0], &_boostBefore[6], 0);
	Common::fill(&_artPal[0], &_artPal[PALETTE_SIZE], 0);
	Common::fill(&_ts[0][0], &_ts[0][0] + sizeof(_ts), 0);
	_barRed = _barBlue = _barBack = _dark = _gold = 0;
	create(SCREEN_WIDTH, SCREEN_HEIGHT);
	_hud.create(BACKEND_WIDTH, BACKEND_HEIGHT);
	_hudMask.create(BACKEND_WIDTH, BACKEND_HEIGHT);
	_frame.create(BACKEND_WIDTH, BACKEND_HEIGHT);
	_comp.create(SCREEN_WIDTH, SCREEN_HEIGHT);
	_baseCache.create(SCREEN_WIDTH, SCREEN_HEIGHT);
	Common::fill(&_tempPalette[0], &_tempPalette[PALETTE_SIZE], 0);
	Common::fill(&_mainPalette[0], &_mainPalette[PALETTE_SIZE], 0);
	_artColors.clear();
}

bool Screen::layoutWanted(bool &fullScreen) {
	fullScreen = false;
	_overlays.clear();
	if ((_classicDepth > 0 && !_partyScreen) || _vm->_mode == MODE_STARTUP || _vm->_gameMode == GMODE_MENU || _vm->_gameMode == GMODE_STARTUP
			|| !_vm->_party || _vm->_party->_activeParty.empty() || !_vm->_windows) {
		// Menu and intro pictures must not linger into the game
		if (_vm->_mode == MODE_STARTUP || _vm->_gameMode == GMODE_MENU || _vm->_gameMode == GMODE_STARTUP)
			_menuSeen = true;
		return false;
	}
	if (_menuSeen) {
		_menuSeen = false;
		clearArt();
		// The faces were drawn while the menu was up: draw them again
		_vm->_interface->drawParty(false);
	}

	// Any open dialog window is shown at its original size over the view.
	// A window covering the whole screen means a full-screen display
	for (Window *win : _vm->_windows->getStack()) {
		if (_create._on && (win == &(*_vm->_windows)[0] || win == &(*_vm->_windows)[32]))
			continue;
		Common::Rect b = win->getBounds();
		b.clip(Common::Rect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT));
		if (b.isEmpty())
			continue;
		if (b.width() >= SCREEN_WIDTH && b.height() >= SCREEN_HEIGHT)
			fullScreen = true;
		_overlays.push_back(b);
	}
	// The yes/no and number choices are a small scroll with buttons, drawn without a window
	if (_overlays.empty() && (_vm->_mode == MODE_7 || _vm->_mode == MODE_8 || _vm->_mode == MODE_DIALOG_123))
		_overlays.push_back(Common::Rect(226, 68, _vm->_mode == MODE_DIALOG_123 ? 318 : 294, 100));
	if (_overlays.empty())
		_hiBtns.clear();
	if (_create._on)
		return true;
	// The party screens without a window show the whole original screen
	if (_partyScreen && _overlays.empty())
		return false;
	return !fullScreen;
}

bool Screen::hiresWanted() {
#ifndef USE_PNG
	// The redrawn art is PNG: a build without PNG support can only show the original screen
	warning("Xeen redrawn art: OFF, this build of ScummVM has no PNG support (configure with --enable-png --enable-zlib)");
	GUIErrorMessage("This build of ScummVM has no PNG support, so the redrawn art cannot be shown. Rebuild with --enable-png and --enable-zlib.");
	return false;
#endif
	if (ConfMan.hasKey("xeen_new_art"))
		return ConfMan.getBool("xeen_new_art");
#if defined(__arm__) || defined(__aarch64__)
	return false;
#else
	return true;
#endif
}

void Screen::setGamePalette(const byte *pal, int start, int count) {
	if (!_inFade) {
		bool lit = false;
		for (int i = 0; i < count * 3 && !lit; ++i)
			lit = pal[i] != 0;
		_cineFade = lit ? 256 : 0;
	}
	if (_hires) {
		memcpy(&_curPal[start * 3], pal, count * 3);
		for (int i = start; i < start + count && i < 256; ++i)
			_palArgb[i] = 0xFF000000 | (_curPal[i * 3] << 16) | (_curPal[i * 3 + 1] << 8) | _curPal[i * 3 + 2];
		// The mouse cursor is an 8-bit picture and needs the palette too
		CursorMan.replaceCursorPalette(_curPal, 0, 256);
		CursorMan.disableCursorPalette(false);
	} else {
		g_system->getPaletteManager()->setPalette(pal, start, count);
	}
}

void Screen::grabGamePalette(byte *pal) const {
	if (_hires)
		memcpy(pal, _curPal, PALETTE_SIZE);
	else
		g_system->getPaletteManager()->grabPalette(pal, 0, PALETTE_COUNT);
}

void Screen::update() {
	if (_hires) {
		updateHires();
		return;
	}
	_dirtyRects.merge();
	bool fullScreen;
	bool wanted = layoutWanted(fullScreen);

	if (!wanted) {
		// Original screen centered, as for the menus and full-screen displays
		if (_layoutActive || !_frame.getPixels()) {
			_frame.clear(0);
			g_system->copyRectToScreen(_frame.getPixels(), _frame.pitch, 0, 0, BACKEND_WIDTH, BACKEND_HEIGHT);
			_layoutActive = false;
			_hudLastUpdate = 0;
		}
		_overlays.clear();
		for (Graphics::DirtyRectList::const_iterator i = _dirtyRects.begin(); i != _dirtyRects.end(); ++i) {
			const Common::Rect &r = *i;
			g_system->copyRectToScreen(getBasePtr(r.left, r.top), pitch,
				r.left + GAME_X, r.top + GAME_Y, r.width(), r.height());
		}
		updateScreen();
		_dirtyRects.clear();
		return;
	}

	uint32 now = g_system->getMillis();
	if (!_layoutActive || now - _hudLastUpdate >= 100 || now < _hudLastUpdate) {
		_hudLastUpdate = now;
		_layoutActive = true;
		drawHud();
	}

	composeFrame();
	g_system->copyRectToScreen(_frame.getPixels(), _frame.pitch, 0, 0, BACKEND_WIDTH, BACKEND_HEIGHT);
	updateScreen();
	_dirtyRects.clear();
}

void Screen::buildComp() {
	// Keep a copy of the screen without dialogs, to fill in under them
	if (_overlays.empty()) {
		_baseCache.blitFrom(*this);
		_baseCacheValid = true;
	}
	_comp.blitFrom(*this);
	if (_baseCacheValid) {
		for (const Common::Rect &r : _overlays)
			_comp.blitFrom(_baseCache, r, Common::Point(r.left, r.top));
	}
}

void Screen::composeFrame() {
	buildComp();

	_frame.blitFrom(_hud);

	// The 3D view at double size, except where panels cover it
	const Common::Rect src = HUD_VIEW_SRC;
	for (int y = 0; y < src.height() * 2; ++y) {
		const byte *s = (const byte *)_comp.getBasePtr(src.left, src.top + y / 2);
		byte *d = (byte *)_frame.getBasePtr(HUD_VIEW_IMG_X, HUD_VIEW_IMG_Y + y);
		const byte *m = (const byte *)_hudMask.getBasePtr(HUD_VIEW_IMG_X, HUD_VIEW_IMG_Y + y);
		for (int x = 0; x < src.width() * 2; ++x) {
			if (!m[x])
				d[x] = s[x / 2];
		}
	}

	// Live pieces of the original interface
	Party &party = *_vm->_party;
	for (uint i = 0; i < party._activeParty.size() && i < 6; ++i) {
		const Common::Rect row = partyRow(i);
		_frame.blitFrom(_comp, Common::Rect(FACE_X[i], FACE_Y, FACE_X[i] + 32, FACE_Y + 32), Common::Point(3, row.top + 1));
		_frame.blitFrom(_comp, Common::Rect(FACE_X[i], GEM_Y, FACE_X[i] + 32, GEM_Y + 8), Common::Point(3, row.top + 36));
	}
	_frame.blitFrom(_comp, LOGO_SRC, LOGO_DEST);
	_frame.blitFrom(_comp, ICONS_SRC, ICONS_DEST);
	_frame.blitFrom(_comp, ARROWS_SRC, ARROWS_DEST);

	drawBorderPieces();

	// Open dialogs at their original size over the view. The automap is
	// enlarged instead
	const Common::Rect mapWin = _vm->_windows ? (*_vm->_windows)[5].getBounds() : Common::Rect();
	for (const Common::Rect &r : _overlays) {
		if (_hudMapActive && r == mapWin)
			continue;
		_frame.blitFrom(*this, r, Common::Point(HUD_DIALOG_X + r.left, HUD_DIALOG_Y + r.top));
	}
	if (_hudMapActive)
		drawBigMap();
}

void Screen::drawBigMap() {
	// The automap's 16x16 tiles of 10x8 pixels, each drawn 16x16, in a
	// 256x256 square centered in the view area
	const int MAP_X = 80, MAP_Y = 38, TILES = 16, TW = 10, TH = 8, SIZE = 16;
	const int grid = TILES * SIZE, border = 10;
	const int left = HUD_LEFT_W + (HUD_RIGHT_X - HUD_LEFT_W - grid) / 2;
	const int top = (HUD_VIEW_H - grid) / 2;

	const Common::Rect outer(left - border, top - border, left + grid + border, top + grid + border);
	_frame.fillRect(outer, _dark);
	for (int i = 0; i < 3; ++i) {
		const Common::Rect r(outer.left + i * 3, outer.top + i * 3, outer.right - i * 3, outer.bottom - i * 3);
		if (i != 1)
			_frame.frameRect(r, _gold);
	}

	int srcX[SIZE], srcY[SIZE];
	for (int i = 0; i < SIZE; ++i) {
		srcX[i] = i * TW / SIZE;
		srcY[i] = i * TH / SIZE;
	}
	for (int dy = 0; dy < grid; ++dy) {
		const int sy = MAP_Y + (dy / SIZE) * TH + srcY[dy % SIZE];
		const byte *src = (const byte *)getBasePtr(0, sy);
		byte *dest = (byte *)_frame.getBasePtr(left, top + dy);
		for (int dx = 0; dx < grid; ++dx)
			dest[dx] = src[MAP_X + (dx / SIZE) * TW + srcX[dx % SIZE]];
	}
}

void Screen::drawBorderPieces() {
	Interface &intf = *_vm->_interface;
	SpriteResource &sprites = intf.borderSprites();
	const Common::Rect src = HUD_VIEW_SRC;
	const int viewR = HUD_VIEW_IMG_X + src.width() * 2;

	// The bat at the top of the view. Its wings are part of the background,
	// and their lower edge is where the view's outline sprite has its
	// lowest black pixel in each column
	if (!_batDepthValid) {
		XSurface &outline = _viewOutline;
		_vm->_resources->_globalSprites.draw(outline, 0, Common::Point(0, 0), SPRFLAG_RESIZE);
		for (int x = BAT_X0; x < BAT_X1; ++x) {
			int depth = 0;
			for (int y = 0; y < 12 && y < outline.h; ++y) {
				if (x - 8 < outline.w && *(const byte *)outline.getBasePtr(x - 8, y))
					depth = y + 8 + 1;
			}
			_batDepth[x - BAT_X0] = depth;
		}
		_batDepthValid = true;
	}
	const int batX = HUD_VIEW_IMG_X + ((BAT_X0 + BAT_X1) / 2 - src.left) * 2 - (BAT_X1 - BAT_X0) / 2;
	const int batY = HUD_VIEW_IMG_Y;
	for (int x = BAT_X0; x < BAT_X1; ++x) {
		const int depth = _batDepth[x - BAT_X0];
		if (depth <= src.top - 8 + 1)
			continue;
		for (int y = 0; y < depth; ++y) {
			const int fx = batX + x - BAT_X0, fy = batY - 8 + y;
			if (fy < 0 || *(const byte *)_hudMask.getBasePtr(fx, fy))
				continue;
			// The bat's outline comes from the view outline sprite, which
			// isn't drawn into the scene in this layout
			byte c = *(const byte *)_comp.getBasePtr(x, y);
			if (y >= 8 && x - 8 < _viewOutline.w && y - 8 < _viewOutline.h) {
				const byte o = *(const byte *)_viewOutline.getBasePtr(x - 8, y - 8);
				if (o)
					c = o;
			}
			*(byte *)_frame.getBasePtr(fx, fy) = c;
		}
	}

	for (const Interface::BorderPiece &piece : intf._borderPieces) {
		if (piece._frame < 0 || piece._frame >= (int)sprites.size())
			continue;
		XSurface img;
		sprites.draw(img, piece._frame, Common::Point(0, 0), SPRFLAG_RESIZE);
		const int pw = img.w, ph = img.h;
		const int x = piece._pos.x, y = piece._pos.y;

		// Pieces keep their distance from the view edge they sit against,
		// and otherwise stay at the same relative place along it
		int dx, dy;
		if (y < src.top) {
			// On the bat
			dx = batX + x - BAT_X0;
			dy = batY - 8 + y;
		} else if (x <= src.left)
			dx = HUD_VIEW_IMG_X + (x - src.left);
		else if (x + pw >= src.right - 4)
			dx = viewR + (x - src.right);
		else
			dx = HUD_VIEW_IMG_X + (x + pw / 2 - src.left) * 2 - pw / 2;
		if (y >= src.top)
			dy = HUD_VIEW_IMG_Y + (y + ph / 2 - src.top) * 2 - ph / 2;

		for (int yp = 0; yp < ph; ++yp) {
			const int fy = dy + yp;
			if (fy < 0 || fy >= BACKEND_HEIGHT)
				continue;
			const byte *s = (const byte *)img.getBasePtr(0, yp);
			byte *d = (byte *)_frame.getBasePtr(0, fy);
			const byte *m = (const byte *)_hudMask.getBasePtr(0, fy);
			for (int xp = 0; xp < pw; ++xp) {
				const int fx = dx + xp;
				if (s[xp] && fx >= 0 && fx < BACKEND_WIDTH && !m[fx])
					d[fx] = s[xp];
			}
		}
	}
}

Common::Point Screen::mapMouse(const Common::Point &pt) const {
	if (_hires) {
		switch (_hiMode) {
		case HM_CLASSIC:
			return Common::Point((pt.x - (HI_WIDTH - SCREEN_WIDTH * 3) / 2) / 3 - (pt.x < (HI_WIDTH - SCREEN_WIDTH * 3) / 2 ? 1 : 0),
				(pt.y - (HI_HEIGHT - SCREEN_HEIGHT * 3) / 2) / 3 - (pt.y < (HI_HEIGHT - SCREEN_HEIGHT * 3) / 2 ? 1 : 0));
		case HM_LEGACY:
			return mapMouseLegacy(Common::Point(pt.x / 2, pt.y / 2));
		default:
			return hudMouseToGame(pt);
		}
	}
	return mapMouseLegacy(pt);
}

Common::Point Screen::mapMouseLegacy(const Common::Point &pt) const {
	if (!_layoutActive)
		return pt - Common::Point(GAME_X, GAME_Y);

	for (int i = (int)_overlays.size() - 1; i >= 0; --i) {
		Common::Rect r = _overlays[i];
		r.translate(HUD_DIALOG_X, HUD_DIALOG_Y);
		if (r.contains(pt))
			return pt - Common::Point(HUD_DIALOG_X, HUD_DIALOG_Y);
	}

	// Panels drawn over the view
	for (const HudZone &z : _hudZones) {
		if (z._rect.contains(pt))
			return z._target;
	}

	const Common::Rect src = HUD_VIEW_SRC;
	const Common::Rect view(HUD_VIEW_IMG_X, HUD_VIEW_IMG_Y, HUD_VIEW_IMG_X + src.width() * 2, HUD_VIEW_IMG_Y + src.height() * 2);
	if (view.contains(pt))
		return Common::Point(src.left + (pt.x - view.left) / 2, src.top + (pt.y - view.top) / 2);

	for (int i = 0; i < 6; ++i) {
		if (partyRow(i).contains(pt))
			return Common::Point(FACE_X[i] + 16, FACE_Y + 16);
	}

	const Common::Rect *srcs[3] = { &LOGO_SRC, &ICONS_SRC, &ARROWS_SRC };
	const Common::Point *dests[3] = { &LOGO_DEST, &ICONS_DEST, &ARROWS_DEST };
	for (int i = 0; i < 3; ++i) {
		Common::Rect r(dests[i]->x, dests[i]->y, dests[i]->x + srcs[i]->width(), dests[i]->y + srcs[i]->height());
		if (r.contains(pt))
			return Common::Point(srcs[i]->left + pt.x - r.left, srcs[i]->top + pt.y - r.top);
	}

	// Nothing of the original screen here
	return Common::Point(-100, -100);
}

bool Screen::hudButtonAt(const Common::Point &ptIn, Common::KeyState &key) const {
	if (_hires && _hiMode == HM_HUD) {
		if (!_overlays.empty())
			return false;
		for (const HiButton &b : _hiButtons) {
			if (b._disabled || b._key == Common::KEYCODE_INVALID)
				continue;
			bool hit = b._r ? ((ptIn.x - b._cx) * (ptIn.x - b._cx) + (ptIn.y - b._cy) * (ptIn.y - b._cy) <= b._r * b._r)
				: b._rect.contains(ptIn);
			if (hit) {
				key = Common::KeyState(b._key, b._ascii, b._flags);
				return true;
			}
		}
		return false;
	}
	const Common::Point pt = _hires ? Common::Point(ptIn.x / 2, ptIn.y / 2) : ptIn;
	if (!_layoutActive || !_overlays.empty() || (_hires && _hiMode != HM_LEGACY))
		return false;
	for (int i = 0; i < HUD_BUTTONS; ++i) {
		if (hudButtonRect(i).contains(pt)) {
			const HudButton &b = HUD_BUTTON_DEFS[i];
			key = Common::KeyState(b._key, b._ascii, b._flags);
			return true;
		}
	}
	return false;
}

byte Screen::nearestColor(const byte *pal, int r, int g, int b) const {
	int best = 0, bestDist = 0x7fffffff;
	for (int i = 0; i < PALETTE_COUNT; ++i) {
		int dr = pal[i * 3] - r, dg = pal[i * 3 + 1] - g, db = pal[i * 3 + 2] - b;
		int dist = dr * dr + dg * dg + db * db;
		if (dist < bestDist) {
			bestDist = dist;
			best = i;
		}
	}
	return best;
}

void Screen::refreshArtPalette() {
	byte pal[PALETTE_SIZE];
	grabGamePalette(pal);
	if (!memcmp(pal, _artPal, PALETTE_SIZE) && !_artColors.empty())
		return;
	memcpy(_artPal, pal, PALETTE_SIZE);
	_artColors.clear();

	for (int s = 0; s < TEXT_STYLES; ++s) {
		_ts[s][0] = 0;
		for (int c = 0; c < 3; ++c)
			_ts[s][c + 1] = artColor(STYLE_RGB[s][c][0], STYLE_RGB[s][c][1], STYLE_RGB[s][c][2]);
	}
	_barRed = artColor(200, 40, 30);
	_barBlue = artColor(40, 80, 200);
	_barBack = artColor(120, 84, 60);
	_dark = artColor(30, 24, 20);
	_gold = artColor(238, 206, 82);
}

byte Screen::artColor(byte r, byte g, byte b) {
	uint32 key = (r << 16) | (g << 8) | b;
	if (_artColors.contains(key))
		return _artColors[key];
	byte c = nearestColor(_artPal, r, g, b);
	_artColors[key] = c;
	return c;
}

void Screen::drawArt(const HudArt &art, int x, int y, int sx, int sy, int aw, int ah) {
	if (aw < 0)
		aw = art._w - sx;
	if (ah < 0)
		ah = art._h - sy;
	for (int yp = 0; yp < ah; ++yp) {
		int dy = y + yp;
		if (dy < 0 || dy >= BACKEND_HEIGHT)
			continue;
		const byte *src = art._rgb + ((sy + yp) * art._w + sx) * 3;
		byte *dest = (byte *)_hud.getBasePtr(0, dy);
		for (int xp = 0; xp < aw; ++xp, src += 3) {
			int dx = x + xp;
			if (dx >= 0 && dx < BACKEND_WIDTH)
				dest[dx] = artColor(src[0], src[1], src[2]);
		}
	}
}

void Screen::drawStone(const Common::Rect &r) {
	for (int y = r.top; y < r.bottom; y += ART_BRICK._h) {
		int hh = MIN(ART_BRICK._h, (int)r.bottom - y);
		int off = ((y / ART_BRICK._h) % 2) * 37 + (r.left * 7) % 50;
		for (int x = r.left - off; x < r.right; x += ART_BRICK._w) {
			int sx = MAX(0, r.left - x);
			int ww = MIN(ART_BRICK._w, (int)r.right - x) - sx;
			if (ww > 0)
				drawArt(ART_BRICK, x + sx, y, sx, 0, ww, hh);
		}
	}
}

void Screen::drawJewels(const Common::Rect &r) {
	const Common::Point pts[4] = {
		Common::Point(r.left, r.top), Common::Point(r.right - 16, r.top),
		Common::Point(r.left, r.bottom - 16), Common::Point(r.right - 16, r.bottom - 16)
	};
	for (const Common::Point &pt : pts) {
		// The art's last row and column are background picked up when it was
		// cut out, so they're replaced with the bracket's dark edge
		_hud.fillRect(Common::Rect(pt.x, pt.y, pt.x + 16, pt.y + 16), artColor(74, 64, 0));
		drawArt(ART_JEWEL, pt.x, pt.y, 0, 0, 15, 15);
		// Keep the enlarged view from being drawn over them
		cover(Common::Rect(pt.x, pt.y, pt.x + 16, pt.y + 16));
	}
}

void Screen::drawScroll(const Common::Rect &r) {
	const int B = 7;
	_hud.fillRect(r, artColor(213, 153, 123));
	for (int x = r.left + B; x < r.right - B; x += ART_SCR_T._w) {
		int ww = MIN(ART_SCR_T._w, (int)r.right - B - x);
		drawArt(ART_SCR_T, x, r.top, 0, 0, ww, B);
		drawArt(ART_SCR_B, x, r.bottom - B, 0, 0, ww, B);
	}
	for (int y = r.top + B; y < r.bottom - B; y += ART_SCR_L._h) {
		int hh = MIN(ART_SCR_L._h, (int)r.bottom - B - y);
		drawArt(ART_SCR_L, r.left, y, 0, 0, B, hh);
		drawArt(ART_SCR_R, r.right - B, y, 0, 0, B, hh);
	}
	drawArt(ART_SCR_TL, r.left, r.top);
	drawArt(ART_SCR_TR, r.right - B, r.top);
	drawArt(ART_SCR_BL, r.left, r.bottom - B);
	drawArt(ART_SCR_BR, r.right - B, r.bottom - B);
}

void Screen::cover(const Common::Rect &r) {
	_hudMask.fillRect(r, 1);
}

namespace {

void fontOffsets(bool reduced, int &glyphs, int &widths) {
	bool ru = g_vm->getLanguage() == Common::RU_RUS;
	glyphs = reduced ? (ru ? 0x1000 : 0x800) : 0;
	widths = reduced ? (ru ? 0x2100 : 0x1080) : (ru ? 0x2000 : 0x1000);
}

} // End of anonymous namespace

int Screen::textWidth(const Common::String &s, bool reduced) const {
	if (_hiText)
		return HiRes::textWidth(const_cast<Screen *>(this)->hf("r12"), s) * 5 / 9;
	if (!FontData::_fontData)
		return s.size() * 6;
	int glyphs, widths;
	fontOffsets(reduced, glyphs, widths);
	int total = 0;
	for (uint i = 0; i < s.size(); ++i)
		total += FontData::_fontData[widths + ((byte)s[i] & 0x7f)];
	return total;
}

int Screen::drawText(int x, int y, const Common::String &s, int style, bool reduced, int maxX) {
	if (_hiText) {
		hiTextDraw(x, y, s, style);
		return x + textWidth(s, reduced);
	}
	if (!FontData::_fontData)
		return x;
	int glyphs, widths;
	fontOffsets(reduced, glyphs, widths);
	const byte *cols = _ts[style];
	const byte mask = STYLE_MASK[style];

	for (uint i = 0; i < s.size(); ++i) {
		byte c = (byte)s[i] & 0x7f;
		int cw = FontData::_fontData[widths + c];
		if (x + cw > maxX)
			break;
		if (c != ' ') {
			const byte *src = &FontData::_fontData[glyphs + c * 16];
			int yp0 = y + ((c == 'g' || c == 'p' || c == 'q' || c == 'y') ? 1 : 0);
			for (int yp = 0; yp < FONT_HEIGHT; ++yp, src += 2) {
				uint16 line = READ_LE_UINT16(src);
				int dy = yp0 + yp;
				if (dy < 0 || dy >= BACKEND_HEIGHT)
					continue;
				byte *dest = (byte *)_hud.getBasePtr(0, dy);
				for (int xp = 0; xp < FONT_WIDTH; ++xp, line >>= 2) {
					int ci = line & 3;
					int dx = x + xp;
					if (ci && (mask & (1 << ci)) && dx >= 0 && dx < BACKEND_WIDTH)
						dest[dx] = cols[ci];
				}
			}
		}
		x += cw;
	}
	return x;
}

void Screen::drawTextRight(int right, int y, const Common::String &s, int style, bool reduced) {
	drawText(right - textWidth(s, reduced), y, s, style, reduced);
}

Common::String Screen::fitText(const Common::String &s, int width, bool reduced) const {
	Common::String r = s;
	while (!r.empty() && textWidth(r, reduced) > width)
		r.deleteLastChar();
	return r;
}

void Screen::wrapText(const Common::String &s, int width, Common::Array<Common::String> &lines, bool reduced) const {
	lines.clear();
	Common::String line, word;
	auto flushWord = [&]() {
		if (word.empty())
			return;
		Common::String test = line.empty() ? word : line + " " + word;
		if (textWidth(test, reduced) <= width || line.empty()) {
			line = test;
		} else {
			lines.push_back(line);
			line = word;
		}
		word.clear();
	};
	for (uint i = 0; i <= s.size(); ++i) {
		char c = i < s.size() ? s[i] : '\0';
		if (c == '\0' || c == ' ' || c == '\n' || c == '\r') {
			flushWord();
			if (c == '\n' && !line.empty()) {
				lines.push_back(line);
				line.clear();
			}
		} else {
			word += c;
		}
	}
	if (!line.empty())
		lines.push_back(line);
}

void Screen::drawBar(const Common::Rect &r, int val, int maxVal, byte col) {
	_hud.fillRect(r, _dark);
	Common::Rect in(r.left + 1, r.top + 1, r.right - 1, r.bottom - 1);
	_hud.fillRect(in, _barBack);
	if (maxVal > 0 && val > 0) {
		int ww = in.width() * MIN(val, maxVal) / maxVal;
		if (ww > 0)
			_hud.fillRect(Common::Rect(in.left, in.top, in.left + ww, in.bottom), col);
	}
}

void Screen::drawViewFrame() {
	const int x0 = HUD_VIEW_X, x1 = HUD_VIEW_X + HUD_VIEW_W;
	drawStone(Common::Rect(x0, 0, x1, HUD_VIEW_H));

	// Sword bar under the view, stretched from the original
	const int by = 264, half = 208, left = x0 + 12, bh = ART_SWORD._h;
	drawArt(ART_SWORD, left, by, 0, 0, 40, bh);
	for (int x = 40; x < half - 60; ++x)
		drawArt(ART_SWORD, left + x, by, 50, 0, 1, bh);
	drawArt(ART_SWORD, left + half - 60, by, 40, 0, 60, bh);
	drawArt(ART_SWORD, left + half, by, 100, 0, 60, bh);
	for (int x = 60; x < half - 40; ++x)
		drawArt(ART_SWORD, left + half + x, by, 170, 0, 1, bh);
	drawArt(ART_SWORD, left + 2 * half - 40, by, 160, 0, 40, bh);
	const Common::Rect gem(HUD_VIEW_IMG_X + 216 - 9, by + bh - ART_GEM._h, HUD_VIEW_IMG_X + 216 - 9 + ART_GEM._w, by + bh);
	drawArt(ART_GEM, gem.left, gem.top);
	cover(gem);
	// Clicking it opens the control panel, like the original gem
	addZone(gem, 115, 142);
	drawJewels(Common::Rect(x0, 0, x1, by + 14));
}

void Screen::drawHud() {
	refreshArtPalette();
	_hudMask.clear(0);
	_hudZones.clear();

	drawViewFrame();
	drawPartyPanel();
	drawInfoPanel();
	drawBottomBar();

	if (_hudJournalActive)
		drawJournal();
	else if (_hudTeleportActive)
		drawTeleportList();
	else if (_boostActive)
		drawBoostPreview();
	else if (_hudSpellCaster)
		drawSpellInfo();
	else if (_hudItemCharacter)
		drawItemBreakdown();
	else if (_hudCharacter && _hudCharSheet)
		drawCharacterSheet();
	else if (_hudCharacter)
		drawCharacterBreakdown();
}

void Screen::drawPartyPanel() {
	Party &party = *_vm->_party;
	drawStone(Common::Rect(0, 0, HUD_LEFT_W, HUD_VIEW_H));

	const Character *sel = _hudCharacter ? _hudCharacter : (_hudItemCharacter ? _hudItemCharacter : _hudSpellCaster);

	// In combat, the character whose turn it is
	Combat &combat = *_vm->_combat;
	const int hilite = _vm->_interface->getHighlightedChar();
	const int acting = (hilite >= 0 && combat._whosTurn == hilite) ? hilite : -1;
	for (uint i = 0; i < party._activeParty.size() && i < 6; ++i) {
		Character &c = party._activeParty[i];
		const Common::Rect row = partyRow(i);
		const int x0 = 37, x1 = HUD_LEFT_W - 2, y = row.top;
		drawScroll(Common::Rect(x0, y, x1, y + 45));
		if (&c == sel)
			_hud.frameRect(Common::Rect(2, y, 36, y + 34), _gold);

		if ((int)i == acting) {
			// A double gold frame around the whole row
			_hud.frameRect(Common::Rect(0, y - 2, HUD_LEFT_W, y + 47), _gold);
			_hud.frameRect(Common::Rect(1, y - 1, HUD_LEFT_W - 1, y + 46), _gold);
		}

		drawText(x0 + 5, y + 4, fitText(c._name, x1 - x0 - 24), TS_HEAD);
		drawTextRight(x1 - 5, y + 4, Common::String::format("F%d", i + 1), TS_INK);

		// Level, in blue once there is enough experience to train
		const Common::String level = Common::String::format("Lv%u", c.getCurrentLevel());
		const int levelW = textWidth(level);
		drawTextRight(x1 - 5, y + 13, level, c.experienceToNextLevel() == 0 ? TS_BLUE : TS_INK);

		// Class or condition, shortened with a full stop if it doesn't fit
		Condition cond = c.worstCondition();
		const int statusW = x1 - x0 - 15 - levelW;
		Common::String status = cond == NO_CONDITION ? Res.CLASS_NAMES[c._class] :
			(c._sex == FEMALE ? Res.CONDITION_NAMES_F[cond] : Res.CONDITION_NAMES_M[cond]);
		if (textWidth(status) > statusW)
			status = fitText(status, statusW - textWidth(".")) + ".";
		drawText(x0 + 5, y + 13, status, cond == NO_CONDITION ? TS_INK : TS_BAD);

		const int maxHp = c.getMaxHP(), maxSp = c.getMaxSP();
		drawText(x0 + 5, y + 23, "HP", TS_HEAD);
		drawTextRight(x1 - 5, y + 23, Common::String::format("%d/%d", c._currentHp, maxHp),
			c._currentHp < maxHp / 4 ? TS_BAD : TS_INK);
		drawText(x0 + 5, y + 33, "SP", TS_HEAD);
		drawTextRight(x1 - 5, y + 33, Common::String::format("%d/%d", c._currentSp, maxSp), TS_INK);
	}
}

void Screen::drawInfoPanel() {
	Party &party = *_vm->_party;
	const int x0 = HUD_RIGHT_X, x1 = BACKEND_WIDTH;
	drawStone(Common::Rect(x0, 0, x1, HUD_VIEW_H));
	drawScroll(Common::Rect(x0 + 2, 74, x1 - 2, HUD_VIEW_H - 2));
	const int x = x0 + 8, tw = x1 - x0 - 16;
	int y = 80;

	static const char *const DIRS[4] = { "North", "East", "South", "West" };
	drawText(x, y, fitText(_vm->_map->_mazeName, tw), TS_HEAD); y += 10;
	drawText(x, y, Common::String::format("%d, %d  %s", party._mazePosition.x, party._mazePosition.y,
		DIRS[(int)party._mazeDirection & 3]), TS_INK); y += 9;
	int mins = party._minutes, hour = (mins / 60) % 24;
	drawText(x, y, Common::String::format("Day %d  %d:%02d%c", party._day, hour % 12 ? hour % 12 : 12,
		mins % 60, hour < 12 ? 'a' : 'p'), TS_INK); y += 13;
	const char *labels[3] = { "Gold", "Gems", "Food" };
	const uint vals[3] = { party._gold, party._gems, party._food };
	for (int i = 0; i < 3; ++i) {
		drawText(x, y, labels[i], TS_INK);
		drawText(x + 30, y, Common::String::format("%u", vals[i]), TS_OK);
		y += 9;
	}
	// Money in the bank too while looking at a character
	if (_hudCharacter) {
		drawText(x, y, "Bank", TS_HEAD); y += 9;
		drawText(x, y, labels[0], TS_INK);
		drawText(x + 30, y, Common::String::format("%u", party._bankGold), TS_OK); y += 9;
		drawText(x, y, labels[1], TS_INK);
		drawText(x + 30, y, Common::String::format("%u", party._bankGems), TS_OK); y += 9;
	}

	// The monster being fought, if any
	Combat &combat = *_vm->_combat;
	Map &map = *_vm->_map;
	const MazeMonster *target = nullptr;
	for (int idx = 0; idx < 3 && !target; ++idx) {
		int monsterIdx = combat._attackMonsters[idx];
		if (monsterIdx < 0 || monsterIdx >= (int)map._mobData._monsters.size())
			continue;
		const MazeMonster &m = map._mobData._monsters[monsterIdx];
		if (m._monsterData && (monsterIdx == combat._monster2Attack || !target))
			target = &m;
	}
	const int targetY = 150;

	// Latest journal entry as the current lead
	y += 6;
	if (!party._journal.empty()) {
		const JournalEntry &e = party._journal.back();
		drawText(x, y, "Latest clue", TS_HEAD); y += 10;
		Common::Array<Common::String> lines;
		wrapText(e._title.empty() ? e._text : e._title + ": " + e._text, tw, lines);
		const int limit = target ? targetY - 4 : HUD_VIEW_H - 14;
		for (uint i = 0; i < lines.size() && y + 9 <= limit; ++i, y += 9)
			drawText(x, y, lines[i], TS_INK);
	}

	if (target) {
		const MonsterStruct &md = *target->_monsterData;
		y = targetY;
		drawText(x, y, "Target", TS_HEAD); y += 10;
		drawText(x, y, fitText(md._name, tw), TS_INK); y += 9;
		drawText(x, y, Common::String::format("HP %d/%d", target->_hp, md._hp), target->_hp * 4 < md._hp ? TS_BAD : TS_INK); y += 9;
		drawText(x, y, Common::String::format("AC %d  Spd %d", md._armorClass, md._speed), TS_INK); y += 9;
		drawText(x, y, Common::String::format("XP %d", md._experience), TS_INK); y += 9;

		// How it attacks: the damage it can do, the element of its damage,
		// and any condition it can inflict
		static const int ATTACK_ICON[7] = { 6, 5, 0, 1, 2, 3, 4 };
		static const char *const ATTACK_NAME[7] = { "Physical", "Magic", "Fire", "Electric", "Cold", "Poison", "Energy" };
		static const char *const SPECIAL_NAME[23] = { "", "Magic", "Fire", "Electric", "Cold", "Poison",
			"Energy", "Disease", "Insanity", "Sleep", "Curse item", "Love", "Drain SP", "Curse", "Paralyze",
			"Knock out", "Confusion", "Break weapon", "Weakness", "Eradicate", "Aging", "Death", "Stone" };
		const int attack = CLIP((int)md._attackType, 0, 6);
		// Damage of one hit before resistances and saving throws: each
		// strike rolls 1 to its damage. Several attacks a turn show as xN
		const int strikes = MAX(md._strikes, 1);
		const int maxDamage = strikes * MAX(md._dmgPerStrike, 1);
		drawText(x, y, fitText(maxDamage > strikes ? Common::String::format("Dmg %d-%d", strikes, maxDamage)
			: Common::String::format("Dmg %d", maxDamage), tw), TS_INK); y += 10;
		drawElementIcon(x, y, ATTACK_ICON[attack]);
		Common::String attackText = ATTACK_NAME[attack];
		if (md._numberOfAttacks > 1)
			attackText += Common::String::format(" x%d", md._numberOfAttacks);
		drawText(x + 12, y + 1, fitText(attackText, tw - 12), TS_INK); y += 11;
		if (md._specialAttack > SA_NONE && md._specialAttack <= SA_STONE) {
			drawText(x, y, fitText(Common::String("+ ") + SPECIAL_NAME[md._specialAttack], tw), TS_BAD);
			y += 9;
		}
		y += 2;
		const int resist[7] = { md._fireResistance, md._electricityResistance, md._coldResistance,
			md._poisonResistance, md._energyResistance, md._magicResistance, md._phsyicalResistance };
		for (int r = 0; r < 7; ++r) {
			int cx = x + (r % 2) * 38, cy = y + (r / 2) * 11;
			drawElementIcon(cx, cy, r);
			drawText(cx + 12, cy + 1, Common::String::format("%d%%", resist[r]), TS_INK);
		}
	}
}

void Screen::drawBottomBar() {
	Party &party = *_vm->_party;
	const Common::Rect bar(0, HUD_BOTTOM_Y, BACKEND_WIDTH, BACKEND_HEIGHT);
	drawStone(bar);
	drawJewels(bar);

	// Active effects
	const Common::Rect fx(4, HUD_BOTTOM_Y + 4, 152, BACKEND_HEIGHT - 4);
	drawScroll(fx);
	int x = fx.left + 6, y = fx.top + 5;
	drawText(x, y, "Active effects", TS_HEAD, false);
	y += 11;
	struct Effect { const char *name; int value; };
	const Effect effects[] = {
		{ "Light", party._lightCount }, { "Bless", party._blessed }, { "Power Shield", party._powerShield },
		{ "Holy Bonus", party._holyBonus }, { "Heroism", party._heroism },
		{ "Levitate", party._levitateCount }, { "Walk on Water", party._walkOnWaterActive },
		{ "Wizard Eye", party._wizardEyeActive }, { "Clairvoyance", party._clairvoyanceActive }
	};
	int n = 0;
	for (const Effect &e : effects) {
		if (!e.value)
			continue;
		if (n < 6) {
			drawText(x, y, e.name, TS_OK);
			if (e.value > 1)
				drawTextRight(fx.right - 6, y, Common::String::format("%d", e.value), TS_INK);
			y += 9;
		}
		++n;
	}
	if (!n)
		drawText(x, y, "None", TS_DIM);

	// Extra buttons: stone icon with an engraved label
	Spells &spells = *_vm->_spells;
	for (int i = 0; i < HUD_BUTTONS; ++i) {
		const Common::Rect r = hudButtonRect(i);
		drawArt(*HUD_BUTTON_DEFS[i]._icon, r.left, r.top);
		drawScroll(Common::Rect(r.left + 26, r.top + 3, r.right, r.bottom - 2));
		Common::String label = HUD_BUTTON_DEFS[i]._label;
		int style = TS_INK;
		if (i == 0 && spells._macroRecording) {
			label = "Stop rec";
			style = TS_BAD;
		} else if (i == 1) {
			label = Common::String::format("Cast (%d)", (int)spells._macro.size());
			if (spells._macro.empty())
				style = TS_DIM;
		}
		drawText(r.left + 33, r.top + 9, label, style);
	}
}

void Screen::infoAreas(Common::Rect &a, Common::Rect &b) {
	if (_hiText) {
		// The redrawn panel has two fixed areas side by side
		a = Common::Rect(0, 0, 214, 104);
		b = Common::Rect(218, 0, 432, 104);
		return;
	}
	// Space in the view that the open dialogs leave free
	const int left = HUD_VIEW_IMG_X, right = HUD_VIEW_IMG_X + 432, bottom = 262;
	int dlgLeft = BACKEND_WIDTH, dlgBottom = HUD_VIEW_IMG_Y + 140;
	bool any = false;
	for (const Common::Rect &r : _overlays) {
		dlgLeft = MIN(dlgLeft, HUD_DIALOG_X + r.left);
		dlgBottom = any ? MAX(dlgBottom, HUD_DIALOG_Y + (int)r.bottom) : HUD_DIALOG_Y + (int)r.bottom;
		any = true;
	}

	if (any && dlgLeft - left >= 220) {
		// Dialog on the right: two panels stacked on its left
		int right2 = dlgLeft - 4;
		a = Common::Rect(left, HUD_VIEW_IMG_Y, right2, 134);
		b = Common::Rect(left, 134, right2, bottom);
	} else {
		int top = MIN(dlgBottom, bottom - 70);
		a = Common::Rect(left, top, left + 214, bottom);
		b = Common::Rect(left + 218, top, right, bottom);
	}
	cover(a);
	cover(b);
	drawScroll(a);
	drawScroll(b);
}

namespace {

static const char *const ELEMENT_ICONS[7][9] = {
	{ "....#....", "...##....", "...###..#", "..####.##", ".#oo#####", ".#ooo####", ".#oooo###", "..#ooo##.", "...####.." },
	{ "....###..", "...###...", "..###....", ".#####oo.", "..oo###..", "....###..", "...###...", "..##o....", "..#o....." },
	{ "....#....", ".#..#..#.", "..#.#.#..", "...###...", "#########", "...###...", "..#.#.#..", ".#..#..#.", "....#...." },
	{ "....#....", "....#....", "...###...", "..#####..", ".###o###.", ".##oo###.", ".#######.", "..#####..", "...###..." },
	{ "....#....", ".#..#..#.", "..#####..", "..#ooo#..", "###ooo###", "..#ooo#..", "..#####..", ".#..#..#.", "....#...." },
	{ "....o....", "...#o#...", "...#o#...", ".###o###.", "ooooooooo", ".###o###.", "...#o#...", "...#o#...", "....o...." },
	{ ".#######.", ".#ooooo#.", ".#ooooo#.", ".#ooooo#.", ".#ooooo#.", "..#ooo#..", "..#ooo#..", "...#o#...", "....#...." }
};

// Main and accent colours for each element icon
static const byte ELEMENT_COLORS[7][6] = {
	{ 240, 90, 20, 255, 220, 60 },		// Fire
	{ 255, 230, 40, 255, 255, 255 },	// Electricity
	{ 120, 200, 255, 230, 245, 255 },	// Cold
	{ 70, 200, 60, 20, 110, 30 },		// Poison
	{ 220, 80, 220, 255, 200, 255 },	// Energy
	{ 130, 90, 240, 230, 220, 255 },	// Magic
	{ 170, 170, 170, 110, 110, 110 }	// Physical
};

/**
 * Returns the element index for a spell damage type name, or -1
 */
int elementFromName(const char *name) {
	static const char *const NAMES[7] = { "Fire", "Electrical", "Cold", "Poison", "Energy", "Magic", "Physical" };
	for (int i = 0; i < 7; ++i)
		if (!strcmp(name, NAMES[i]))
			return i;
	return -1;
}

bool iconPixel(int elem, int row, int col) {
	return row >= 0 && row < 9 && col >= 0 && col < 9 && ELEMENT_ICONS[elem][row][col] != '.';
}

} // End of anonymous namespace

void Screen::drawElementIcon(int x, int y, int elem) {
	if (_hiText) {
		hudElement(_hiTextOrg.x + x * 9 / 5, _hiTextOrg.y + y * 9 / 5, elem);
		return;
	}
	elem = CLIP(elem, 0, 6);
	const byte *col = ELEMENT_COLORS[elem];
	const byte main = artColor(col[0], col[1], col[2]);
	const byte accent = artColor(col[3], col[4], col[5]);
	// Dark outline so the icon reads on parchment
	for (int row = -1; row < 10; ++row) {
		for (int cx = -1; cx < 10; ++cx) {
			if (!iconPixel(elem, row, cx) && (iconPixel(elem, row - 1, cx) || iconPixel(elem, row + 1, cx)
					|| iconPixel(elem, row, cx - 1) || iconPixel(elem, row, cx + 1)))
				_hud.setPixel(x + cx, y + row, _dark);
		}
	}
	for (int row = 0; row < 9; ++row) {
		for (int cx = 0; cx < 9; ++cx) {
			char ch = ELEMENT_ICONS[elem][row][cx];
			if (ch != '.')
				_hud.setPixel(x + cx, y + row, ch == 'o' ? accent : main);
		}
	}
}

void Screen::drawJournal() {
	Party &party = *_vm->_party;
	const Common::Rect r(HUD_VIEW_IMG_X + 8, HUD_VIEW_IMG_Y + 6, HUD_VIEW_IMG_X + 424, 256);
	cover(r);
	drawScroll(r);
	const int count = (int)party._journal.size();
	const int sel = CLIP(_hudJournalSel, 0, MAX(count - 1, 0));
	const int lx = r.left + 10, listW = 130, tx = lx + listW + 12, tw = r.right - 10 - tx;
	int y = r.top + 8;

	drawText(lx, y, "Journal", TS_HEAD, false);
	drawText(lx + 60, y + 1, _hudJournalTab ? "Quest items" : "Clues", TS_INK);
	y += 14;
	const int listTop = y, rows = (r.bottom - 26 - listTop) / 10;

	if (_hudJournalTab == 0) {
		if (!count)
			drawText(lx, y, "Nothing read yet", TS_DIM);
		int top = CLIP(sel - rows / 2, 0, MAX(count - rows, 0));
		for (int i = top; i < count && i < top + rows; ++i, y += 10) {
			const JournalEntry &e = party._journal[i];
			Common::String label = e._title.empty() ? e._text : e._title;
			if (i == sel)
				_hud.fillRect(Common::Rect(lx - 3, y - 1, lx + listW, y + 9), artColor(197, 141, 98));
			drawText(lx, y, fitText(label, listW - 2), i == sel ? TS_HEAD : TS_INK);
		}

		if (count) {
			const JournalEntry &e = party._journal[sel];
			int ty = listTop - 14;
			drawText(tx, ty, fitText(e._title.empty() ? Common::String("Message") : e._title, tw), TS_HEAD, false);
			ty += 11;
			drawText(tx, ty, fitText(e._place.empty() ? Common::String::format("Map %d", e._mazeId) : e._place, tw), TS_DIM);
			ty += 13;
			Common::Array<Common::String> lines;
			wrapText(e._text, tw, lines);
			for (uint i = 0; i < lines.size() && ty < r.bottom - 26; ++i, ty += 10)
				drawText(tx, ty, lines[i], TS_INK);
			drawTextRight(r.right - 10, r.bottom - 16, Common::String::format("%d of %d", sel + 1, count), TS_INK);
		}
		drawText(lx, r.bottom - 16, "Up/Down  Tab: quest items  Esc: close", TS_DIM);
	} else {
		const char **names = (_vm->getGameID() == GType_Swords) ? Res.QUEST_ITEM_NAMES_SWORDS : Res.QUEST_ITEM_NAMES;
		const int total = (_vm->getGameID() == GType_Swords) ? TOTAL_QUEST_ITEMS_SWORDS : TOTAL_QUEST_ITEMS;
		int n = 0;
		const int colW = (r.right - 10 - lx) / 2;
		for (int i = 0; i < total; ++i) {
			if (!party._questItems[i])
				continue;
			int col = n / rows, row = n % rows;
			if (col < 2)
				drawText(lx + col * colW, listTop + row * 10, fitText(names[i], colW - 6), TS_INK);
			++n;
		}
		if (!n)
			drawText(lx, y, "None", TS_DIM);
		drawText(lx, r.bottom - 16, "Tab: clues  Esc: close", TS_DIM);
	}
}

void Screen::drawTeleportList() {
	Party &party = *_vm->_party;
	const Common::Rect r(HUD_VIEW_IMG_X + 8, HUD_VIEW_IMG_Y + 6, HUD_VIEW_IMG_X + 424, 256);
	cover(r);
	drawScroll(r);
	const int count = (int)party._visitedPlaces.size();
	const int sel = CLIP(_hudTeleportSel, 0, MAX(count - 1, 0));
	const int lx = r.left + 10, listW = 170, tx = lx + listW + 14, tw = r.right - 10 - tx;
	int y = r.top + 8;
	drawText(lx, y, "Visited places", TS_HEAD, false);
	y += 14;
	const int listTop = y, rows = (r.bottom - 26 - listTop) / 10;
	int top = CLIP(sel - rows / 2, 0, MAX(count - rows, 0));
	for (int i = top; i < count && i < top + rows; ++i, y += 10) {
		const VisitedPlace &p = party._visitedPlaces[i];
		Common::String name = p._name.empty() ? Common::String::format("Map %d", p._mazeId) : p._name;
		if (i == sel)
			_hud.fillRect(Common::Rect(lx - 3, y - 1, lx + listW, y + 9), artColor(197, 141, 98));
		drawText(lx, y, fitText(name, listW - 2), i == sel ? TS_HEAD : TS_INK);
	}

	int ty = listTop - 14;
	drawText(tx, ty, "Teleport", TS_HEAD, false);
	ty += 14;
	if (count) {
		const VisitedPlace &p = party._visitedPlaces[sel];
		Common::String name = p._name.empty() ? Common::String::format("Map %d", p._mazeId) : p._name;
		Common::Array<Common::String> lines;
		wrapText(name, tw, lines);
		for (uint i = 0; i < lines.size(); ++i, ty += 10)
			drawText(tx, ty, lines[i], TS_HEAD);
		ty += 4;
		drawText(tx, ty, p._ccNum ? "Darkside" : "Clouds", TS_INK); ty += 10;
		drawText(tx, ty, Common::String::format("Map %d", p._mazeId), TS_INK); ty += 10;
		drawText(tx, ty, Common::String::format("Entrance %d, %d", p._pos.x, p._pos.y), TS_INK); ty += 16;
	}
	drawText(tx, ty, "Up/Down: choose", TS_DIM); ty += 10;
	drawText(tx, ty, "PgUp/PgDn: jump", TS_DIM); ty += 10;
	drawText(tx, ty, "Enter: travel", TS_DIM); ty += 10;
	drawText(tx, ty, "Esc or T: cancel", TS_DIM);
}

void Screen::addZone(const Common::Rect &r, int targetX, int targetY) {
	HudZone z;
	z._rect = r;
	z._target = Common::Point(targetX, targetY);
	_hudZones.push_back(z);
}

void Screen::drawViewIcon(int frame, int x, int y) {
	if (!_viewIconsLoaded) {
		_viewIcons.load("view.icn");
		_viewIconsLoaded = true;
	}
	_viewIcons.draw(&_hud, frame, Common::Point(x, y));
}

void Screen::drawCharacterSheet() {
	const Character &c = *_hudCharacter;
	const Common::Rect r(HUD_VIEW_IMG_X + 8, HUD_VIEW_IMG_Y + 2, HUD_VIEW_IMG_X + 424, 258);
	cover(r);
	drawScroll(r);
	const int lx = r.left + 10;
	const byte hilite = artColor(197, 141, 98);

	// Points of the original screen's buttons, which clicks here stand for,
	// indexed by cursor cell. See CharacterInfo::addButtons
	static const int CELL_X[4] = { 22, 73, 124, 189 };
	static const int CELL_Y[5] = { 34, 57, 80, 103, 126 };
	auto cellZone = [&](const Common::Rect &zr, int cell) {
		if (cell == _hudCharCursor)
			_hud.fillRect(zr, hilite);
		addZone(zr, CELL_X[cell / 5], CELL_Y[cell % 5]);
	};

	// Heading
	int y = r.top + 7;
	drawText(lx, y, Common::String::format("%s : %s %s %s", c._name.c_str(), Res.SEX_NAMES[c._sex],
		Res.RACE_NAMES[c._race], Res.CLASS_NAMES[c._class]), TS_HEAD, false);
	drawTextRight(r.right - 10, y, Common::String::format("Level %u", c.getCurrentLevel()),
		c.experienceToNextLevel() == 0 ? TS_BLUE : TS_INK, false);

	// Attributes, with the original icons. A click shows the original
	// explanation of the attribute
	y = r.top + 21;
	const int cols[4] = { lx + 108, lx + 138, lx + 168, lx + 200 };
	static const char *const heads[4] = { "Base", "Item", "Temp", "Total" };
	drawText(lx + 30, y, "Attribute", TS_HEAD);
	for (int k = 0; k < 4; ++k)
		drawText(cols[k], y, heads[k], TS_HEAD);
	y += 10;

	static const char *const ATTR_NAMES[7] = { "Might", "Intellect", "Personality",
		"Endurance", "Speed", "Accuracy", "Luck" };
	// Icon frame and cursor cell of each attribute
	static const int ATTR_ICON[7] = { 0, 2, 4, 6, 8, 10, 12 };
	static const int ATTR_CELL[7] = { 0, 1, 2, 3, 4, 5, 6 };
	for (int i = 0; i < 7; ++i) {
		cellZone(Common::Rect(lx - 3, y, cols[3] + 26, y + 20), ATTR_CELL[i]);
		drawViewIcon(ATTR_ICON[i], lx, y);
		Attribute attr = (Attribute)i;
		int base = c.getStat(attr, true), total = c.getStat(attr), item = c.itemScan(i);
		base -= item;
		const int temp = total - base - item;
		const int ty = y + 6;
		drawText(lx + 30, ty, ATTR_NAMES[i], TS_INK);
		drawText(cols[0], ty, Common::String::format("%d", base), TS_INK);
		drawText(cols[1], ty, item ? Common::String::format("%+d", item) : Common::String("-"), item ? (item > 0 ? TS_OK : TS_BAD) : TS_INK);
		drawText(cols[2], ty, temp ? Common::String::format("%+d", temp) : Common::String("-"), temp ? (temp > 0 ? TS_OK : TS_BAD) : TS_INK);
		drawText(cols[3], ty, Common::String::format("%d", total), TS_HEAD);
		y += 20;
	}

	// Resistances
	const int rx = lx + 240, rw = r.right - 10 - rx;
	const int rcols[4] = { rx + 54, rx + 80, rx + 106, rx + 133 };
	y = r.top + 21;
	drawText(rx, y, "Resist", TS_HEAD);
	for (int k = 0; k < 4; ++k)
		drawText(rcols[k], y, k == 3 ? "Tot" : heads[k], TS_HEAD);
	y += 11;
	struct ResistRow { const char *name; const AttributePair *ap; int itemId; };
	const ResistRow rrows[] = {
		{ "Fire", &c._fireResistance, 11 }, { "Elec", &c._electricityResistance, 12 },
		{ "Cold", &c._coldResistance, 13 }, { "Poison", &c._poisonResistance, 14 },
		{ "Energy", &c._energyResistance, 15 }, { "Magic", &c._magicResistance, 16 }
	};
	for (int i = 0; i < 6; ++i) {
		const ResistRow &rr = rrows[i];
		int item = c.itemScan(rr.itemId), base = rr.ap->_permanent, temp = rr.ap->_temporary;
		drawElementIcon(rx, y - 1, i);
		drawText(rx + 13, y, rr.name, TS_INK);
		drawText(rcols[0], y, Common::String::format("%d", base), TS_INK);
		drawText(rcols[1], y, item ? Common::String::format("%+d", item) : Common::String("-"), item ? TS_OK : TS_INK);
		drawText(rcols[2], y, temp ? Common::String::format("%+d", temp) : Common::String("-"), temp ? TS_OK : TS_INK);
		drawText(rcols[3], y, Common::String::format("%d", base + item + temp), TS_HEAD);
		y += 11;
	}

	// Armor class, in the same columns. A click shows the original explanation
	{
		const int acBase = c.getArmorClass(true), acTot = c.getArmorClass(), acItem = c.itemScan(9);
		const int acTemp = acTot - acBase;
		y += 2;
		cellZone(Common::Rect(rx - 3, y - 2, r.right - 8, y + 9), 9);
		drawText(rx, y, "Armor", TS_INK);
		drawText(rcols[0], y, Common::String::format("%d", acBase - acItem), TS_INK);
		drawText(rcols[1], y, acItem ? Common::String::format("%+d", acItem) : Common::String("-"), acItem > 0 ? TS_OK : (acItem < 0 ? TS_BAD : TS_INK));
		drawText(rcols[2], y, acTemp ? Common::String::format("%+d", acTemp) : Common::String("-"), acTemp > 0 ? TS_OK : (acTemp < 0 ? TS_BAD : TS_INK));
		drawText(rcols[3], y, Common::String::format("%d", acTot), TS_HEAD);
		y += 11;
	}

	// Every condition the character has, as several can apply at once
	y += 4;
	const int condTop = y;
	drawText(rx, y, "Condition", TS_HEAD);
	y += 10;
	const char *const *condNames = c._sex == FEMALE ? Res.CONDITION_NAMES_F : Res.CONDITION_NAMES_M;
	int n = 0;
	for (int i = 0; i < NO_CONDITION; ++i) {
		if (!c._conditions[i])
			continue;
		const int cx = rx + (n % 2) * (rw / 2), cy = y + (n / 2) * 9;
		if (cy < 196)
			drawText(cx, cy, fitText(condNames[i], rw / 2 - 4), TS_BAD);
		++n;
	}
	if (!n)
		drawText(rx, y, condNames[NO_CONDITION], TS_OK);
	const int condBottom = MAX(y + 9, y + ((n + 1) / 2) * 9);
	cellZone(Common::Rect(rx - 3, condTop - 1, r.right - 8, MIN(condBottom, 197)), 19);
	if (_hudCharCursor == 19) {
		// Redraw over the highlight
		drawText(rx, condTop, "Condition", TS_HEAD);
		n = 0;
		for (int i = 0; i < NO_CONDITION; ++i) {
			if (!c._conditions[i])
				continue;
			const int cx = rx + (n % 2) * (rw / 2), cy = y + (n / 2) * 9;
			if (cy < 196)
				drawText(cx, cy, fitText(condNames[i], rw / 2 - 4), TS_BAD);
			++n;
		}
		if (!n)
			drawText(rx, y, condNames[NO_CONDITION], TS_OK);
	}

	// Experience, age, skills and awards
	y = 196;
	const int cw = (r.right - 10 - lx) / 4;
	struct InfoCell { int icon, cell; const char *label; Common::String value, sub; };
	const uint next = c.nextExperienceLevel();
	const int age = c.getAge(), baseAge = c.getAge(true);
	InfoCell cells[4] = {
		{ 30, 15, "Experience", Common::String::format("%u", c.getCurrentExperience()),
			c.experienceToNextLevel() ? Common::String::format("Next %u", next) : Common::String("Can train") },
		{ 14, 7, "Age", Common::String::format("%d", age),
			age != baseAge ? Common::String::format("Base %d", baseAge) : Common::String() },
		{ 26, 13, "Skills", Common::String::format("%d", c.getNumSkills()), Common::String() },
		{ 28, 14, "Awards", Common::String::format("%d", c.getNumAwards()), Common::String() }
	};
	for (int i = 0; i < 4; ++i) {
		const int cx = lx + i * cw;
		cellZone(Common::Rect(cx - 3, y - 1, cx + cw - 4, y + 22), cells[i].cell);
		drawViewIcon(cells[i].icon, cx, y);
		drawText(cx + 28, y + 1, cells[i].label, TS_HEAD);
		drawText(cx + 28, y + 11, cells[i].value, TS_INK);
		if (!cells[i].sub.empty())
			drawText(cx + 28 + textWidth(cells[i].value) + 6, y + 11, cells[i].sub,
				i == 0 && !c.experienceToNextLevel() ? TS_BLUE : TS_DIM);
	}

	// Buttons
	y = 225;
	struct SheetButton { int icon; const char *label; int tx, ty; };
	static const SheetButton BUTTONS[4] = {
		{ 40, "Items", 297, 21 }, { 42, "Quick ref", 297, 53 },
		{ 44, "Exchange", 297, 85 }, { 46, "Exit", 297, 117 }
	};
	for (int i = 0; i < 4; ++i) {
		const int bx = lx + i * cw;
		addZone(Common::Rect(bx - 3, y - 1, bx + cw - 4, y + 22), BUTTONS[i].tx, BUTTONS[i].ty);
		drawViewIcon(BUTTONS[i].icon, bx, y);
		drawText(bx + 28, y + 6, BUTTONS[i].label, TS_HEAD, false);
	}
}

void Screen::drawCharacterBreakdown() {
	const Character &c = *_hudCharacter;
	Common::Rect a, b;
	infoAreas(a, b);

	// Attributes: base, equipment, temporary and total
	int x = a.left + 8, y = a.top + 6;
	const int cols[4] = { a.left + 96, a.left + 124, a.left + 154, a.left + 186 };
	drawText(x, y, "Attribute", TS_HEAD);
	const char *heads[4] = { "Base", "Item", "Temp", "Tot" };
	for (int k = 0; k < 4; ++k)
		drawText(cols[k], y, heads[k], TS_HEAD);
	y += 10;

	static const char *const ATTR_NAMES[7] = { "Might", "Intellect", "Personality",
		"Endurance", "Speed", "Accuracy", "Luck" };
	auto row = [&](const char *name, int base, int item, int temp, int total) {
		drawText(x, y, name, TS_INK);
		drawText(cols[0], y, Common::String::format("%d", base), TS_INK);
		drawText(cols[1], y, item ? Common::String::format("%+d", item) : Common::String("-"), item ? (item > 0 ? TS_OK : TS_BAD) : TS_INK);
		drawText(cols[2], y, temp ? Common::String::format("%+d", temp) : Common::String("-"), temp ? (temp > 0 ? TS_OK : TS_BAD) : TS_INK);
		drawText(cols[3], y, Common::String::format("%d", total), TS_HEAD);
		y += 10;
	};
	for (int i = 0; i < 7; ++i) {
		Attribute attr = (Attribute)i;
		int base = c.getStat(attr, true), total = c.getStat(attr), item = c.itemScan(i);
		row(ATTR_NAMES[i], base - item, item, total - base, total);
	}
	int acBase = c.getArmorClass(true), acTot = c.getArmorClass();
	row("Armor class", acBase - c.itemScan(9), c.itemScan(9), acTot - acBase, acTot);

	// Resistances
	x = b.left + 8;
	y = b.top + 6;
	const int rcols[4] = { b.left + 76, b.left + 104, b.left + 134, b.left + 166 };
	drawText(x, y, "Resist", TS_HEAD);
	for (int k = 0; k < 4; ++k)
		drawText(rcols[k], y, heads[k], TS_HEAD);
	y += 11;
	struct ResistRow { const char *name; const AttributePair *ap; int itemId; };
	const ResistRow rows[] = {
		{ "Fire", &c._fireResistance, 11 }, { "Elec", &c._electricityResistance, 12 },
		{ "Cold", &c._coldResistance, 13 }, { "Poison", &c._poisonResistance, 14 },
		{ "Energy", &c._energyResistance, 15 }, { "Magic", &c._magicResistance, 16 }
	};
	for (int i = 0; i < 6; ++i) {
		const ResistRow &r = rows[i];
		int item = c.itemScan(r.itemId), base = r.ap->_permanent, temp = r.ap->_temporary;
		drawElementIcon(x, y - 1, i);
		drawText(x + 13, y, r.name, TS_INK);
		drawText(rcols[0], y, Common::String::format("%d", base), TS_INK);
		drawText(rcols[1], y, item ? Common::String::format("%+d", item) : Common::String("-"), item ? TS_OK : TS_INK);
		drawText(rcols[2], y, temp ? Common::String::format("%+d", temp) : Common::String("-"), temp ? TS_OK : TS_INK);
		drawText(rcols[3], y, Common::String::format("%d", base + item + temp), TS_HEAD);
		y += 11;
	}
	drawText(x, y + 2, "Item = equipment, Temp = spells", TS_DIM);
}

namespace {

enum SpellRange { SR_NONE, SR_SINGLE, SR_GROUP, SR_ALL };

struct SpellDamageInfo {
	int _spellId;
	const char *_type;
	SpellRange _range;
	int _min, _max;		// Damage per level multiplier range (if _perLevel) or fixed range
	bool _perLevel;		// Damage is multiplied by the caster's level
};

#define SD(id, type, range, mn, mx, lvl) { id, type, range, mn, mx, lvl }
const SpellDamageInfo SPELL_DAMAGE[] = {
	SD(MS_AcidSpray, "Poison", SR_ALL, 15, 15, false),
	SD(MS_ColdRay, "Cold", SR_ALL, 2, 4, true),
	SD(MS_DancingSword, "Physical", SR_GROUP, 6, 14, true),
	SD(MS_DeadlySwarm, "Physical", SR_GROUP, 40, 40, false),
	SD(MS_ElementalStorm, "Random elem", SR_ALL, 150, 150, false),
	SD(MS_EnergyBlast, "Energy", SR_SINGLE, 2, 2, true),
	SD(MS_FantasticFreeze, "Cold", SR_GROUP, 40, 40, false),
	SD(MS_FieryFlail, "Fire", SR_SINGLE, 100, 100, false),
	SD(MS_Fireball, "Fire", SR_GROUP, 3, 7, true),
	SD(MS_FlyingFist, "Physical", SR_SINGLE, 6, 6, false),
	SD(MS_FrostBite, "Cold", SR_SINGLE, 35, 35, false),
	SD(MS_Implosion, "Energy", SR_SINGLE, 1000, 1000, false),
	SD(MS_Incinerate, "Fire", SR_SINGLE, 250, 250, false),
	SD(MS_Inferno, "Fire", SR_GROUP, 250, 250, false),
	SD(MS_LightningBolt, "Electrical", SR_GROUP, 4, 6, true),
	SD(MS_MegaVolts, "Electrical", SR_GROUP, 150, 150, false),
	SD(MS_MoonRay, "Energy", SR_ALL, 30, 30, false),
	SD(MS_PoisonVolley, "Poison", SR_ALL, 10, 10, false),
	SD(MS_PrismaticLight, "Random elem", SR_ALL, 80, 80, false),
	SD(MS_Shrapmetal, "Physical", SR_GROUP, 2, 2, true),
	SD(MS_Sparks, "Electrical", SR_GROUP, 2, 2, true),
	SD(MS_StarBurst, "Fire", SR_ALL, 500, 500, false),
	SD(MS_SunRay, "Energy", SR_ALL, 200, 200, false),
	SD(MS_ToxicCloud, "Poison", SR_GROUP, 10, 10, false),
	// Non-damaging offensive spells
	SD(MS_BeastMaster, "Control beasts", SR_GROUP, 0, 0, false),
	SD(MS_DragonSleep, "Sleep dragons", SR_SINGLE, 0, 0, false),
	SD(MS_FingerOfDeath, "Instant kill", SR_GROUP, 0, 0, false),
	SD(MS_GolemStopper, "Golems only", SR_SINGLE, 0, 0, false),
	SD(MS_HolyWord, "Holy (undead)", SR_GROUP, 0, 0, false),
	SD(MS_Hynotize, "Hypnotize", SR_GROUP, 0, 0, false),
	SD(MS_InsectSpray, "Insects only", SR_GROUP, 0, 0, false),
	SD(MS_MagicArrow, "Magic", SR_SINGLE, 0, 0, false),
	SD(MS_MassDistortion, "Halve HP", SR_GROUP, 0, 0, false),
	SD(MS_Pain, "Physical", SR_GROUP, 0, 0, false),
	SD(MS_Sleep, "Sleep", SR_GROUP, 0, 0, false),
	SD(MS_TurnUndead, "Undead only", SR_GROUP, 0, 0, false),
	// Healing
	SD(MS_CureWounds, "Healing", SR_SINGLE, 0, 0, false),
	SD(MS_FirstAid, "Healing", SR_SINGLE, 0, 0, false),
	SD(MS_NaturesCure, "Healing", SR_SINGLE, 0, 0, false),
	SD(MS_PowerCure, "Healing", SR_SINGLE, 0, 0, false)
};
#undef SD

const SpellDamageInfo *findSpellDamage(int spellId) {
	for (uint i = 0; i < ARRAYSIZE(SPELL_DAMAGE); ++i)
		if (SPELL_DAMAGE[i]._spellId == spellId)
			return &SPELL_DAMAGE[i];
	return nullptr;
}

const char *rangeName(SpellRange r) {
	switch (r) {
	case SR_SINGLE: return "Single target";
	case SR_GROUP: return "Monster group";
	case SR_ALL: return "All monsters";
	default: return "-";
	}
}

Common::String damageText(const Spells &spells, const Character &c, int spellId) {
	int lo, hi;
	bool healing;
	if (!spells.getSpellPowerRange(c, spellId, lo, hi, healing))
		return "effect";
	return lo == hi ? Common::String::format("%d", lo) : Common::String::format("%d-%d", lo, hi);
}

struct ItemStats {
	int _avgDmgTenths = 0;		// Average physical damage per hit, in tenths
	int _hit = 0;				// Hit chance bonus (%)
	int _elemDmg[6] = {};		// Elemental damage by category
	int _ac = 0;
	int _res[6] = {};
	int _attr[10] = {};
};

int armorSlot(uint id) {
	if (id <= 7) return 3;
	if (id == 8) return 2;
	if (id == 9) return 5;
	if (id == 10) return 9;
	if (id <= 12) return 10;
	return 6;
}

ItemStats getItemStats(const XeenItem &item, int category, const Character &c) {
	ItemStats st;
	if (item.isBad())
		return st;

	if (category == CATEGORY_WEAPON) {
		int dice = Res.WEAPON_DAMAGE_BASE[item._id], die = Res.WEAPON_DAMAGE_MULTIPLIER[item._id];
		int flat = c.statBonus(c.getStat(MIGHT));
		if (item._material >= 37 && item._material <= 58) {
			flat += Res.METAL_DAMAGE[item._material - 37];
			st._hit = Res.METAL_DAMAGE_PERCENT[item._material - 37];
		}
		st._avgDmgTenths = dice * (die + 1) * 5 + flat * 10;
		if (item._material < 37 && Res.ELEMENTAL_DAMAGE[item._material] > 0)
			st._elemDmg[item.getElementalCategory()] = Res.ELEMENTAL_DAMAGE[item._material];
	} else if (category == CATEGORY_ARMOR) {
		st._ac = Res.ARMOR_STRENGTHS[item._id];
		if (item._material >= 37 && item._material <= 58)
			st._ac += Res.METAL_LAC[item._material - 37];
		if (item._material < 36 && Res.ELEMENTAL_RESISTANCES[item._material] > 0) {
			int e = ELEM_FIRE;
			while (e < ELEM_MAGIC && Res.ELEMENTAL_CATEGORIES[e] < item._material)
				++e;
			st._res[e] = Res.ELEMENTAL_RESISTANCES[item._material];
		}
	}
	if (item._material >= 59 && item._material <= 130)
		st._attr[item.getAttributeCategory()] += Res.ATTRIBUTE_BONUSES[item._material - 59];
	return st;
}

} // End of anonymous namespace

void Screen::drawSpellInfo() {
	const Character &c = *_hudSpellCaster;
	Spells &spells = *_vm->_spells;
	const int level = c.getCurrentLevel();
	Common::Rect a, b;
	infoAreas(a, b);

	// All attack spells the character knows
	int x = a.left + 8, y = a.top + 6;
	drawText(x, y, Common::String::format("Damage and healing (level %d)", level), TS_HEAD);
	y += 11;
	Common::Array<int> attack;
	for (uint i = 0; i < _hudSpellIds.size(); ++i) {
		int lo, hi;
		bool healing;
		if (spells.getSpellPowerRange(c, _hudSpellIds[i], lo, hi, healing))
			attack.push_back(i);
	}
	const int rows = MAX((a.bottom - 6 - y) / 9, 1);
	const int colW = (a.width() - 16) / (attack.size() > (uint)rows ? 2 : 1);
	for (uint n = 0; n < attack.size() && (int)n < rows * 2; ++n) {
		int i = attack[n];
		bool sel = i == _hudSpellSelected;
		int cx = x + (n / rows) * colW, cy = y + (n % rows) * 9;
		Common::String dmg = damageText(spells, c, _hudSpellIds[i]);
		int dw = textWidth(dmg);
		drawText(cx, cy, fitText(spells._spellNames[_hudSpellIds[i]], colW - dw - 8), sel ? TS_HEAD : TS_INK);
		drawTextRight(cx + colW - 6, cy, dmg, sel ? TS_HEAD : TS_OK);
	}
	if (attack.empty())
		drawText(x, y, "None", TS_DIM);

	// Details of the selected spell
	x = b.left + 8;
	y = b.top + 6;
	drawText(x, y, "Spell details", TS_HEAD);
	y += 11;
	if (_hudSpellSelected < 0 || _hudSpellSelected >= (int)_hudSpellIds.size()) {
		drawText(x, y, "Select a spell", TS_DIM);
		return;
	}
	int spellId = _hudSpellIds[_hudSpellSelected];
	drawText(x, y, fitText(spells._spellNames[spellId], b.width() - 16), TS_INK, false);
	y += 11;
	drawText(x, y, Common::String::format("SP cost %d", spells.calcSpellPoints(spellId, level)), TS_INK);
	y += 10;
	const SpellDamageInfo *d = findSpellDamage(spellId);
	if (!d) {
		drawText(x, y, "Utility spell", TS_OK);
		return;
	}
	int elem = elementFromName(d->_type);
	if (elem >= 0) {
		drawElementIcon(x, y - 1, elem);
		drawText(x + 13, y, d->_type, TS_INK);
	} else {
		drawText(x, y, d->_type, TS_INK);
	}
	y += 10;
	drawText(x, y, rangeName(d->_range), TS_INK);
	y += 10;
	int lo, hi;
	bool healing;
	if (spells.getSpellPowerRange(c, spellId, lo, hi, healing)) {
		drawText(x, y, Common::String::format("%s %s", healing ? "Heals" : "Damage",
			damageText(spells, c, spellId).c_str()), TS_HEAD);
		y += 10;
		drawText(x, y, Common::String::format("Bonus +%d percent", spells.getSpellPowerBonus(c)), TS_DIM);
	}
}

Common::String Screen::spellDamageText(const Character &c, int spellId) const {
	return damageText(*_vm->_spells, c, spellId);
}

bool Screen::spellDetails(int spellId, Common::String &type, int &elem, Common::String &range) const {
	const SpellDamageInfo *d = findSpellDamage(spellId);
	if (!d)
		return false;
	type = d->_type;
	elem = elementFromName(d->_type);
	range = rangeName(d->_range);
	return true;
}

void Screen::drawItemCompare(const Common::Rect &r) {
	const Character &c = *_hudItemCharacter;
	const XeenItem &sel = *_hudItemSelected;
	int x = r.left + 8, y = r.top + 6;

	// Find what is currently equipped in the same slot
	const XeenItem *cur = nullptr;
	if (_hudItemCategory == CATEGORY_WEAPON) {
		for (uint i = 0; i < c._weapons.size(); ++i)
			if (!c._weapons[i].empty() && c._weapons[i].isEquipped()) { cur = &c._weapons[i]; break; }
	} else {
		int slot = armorSlot(sel._id);
		for (uint i = 0; i < c._armor.size(); ++i)
			if (!c._armor[i].empty() && c._armor[i]._frame == slot) { cur = &c._armor[i]; break; }
	}
	drawText(x, y, "If equipped", TS_HEAD);
	y += 11;
	if (cur == &sel) {
		drawText(x, y, "Already equipped", TS_DIM);
		return;
	}
	drawText(x, y, cur ? "Change vs. current item" : "Nothing in that slot now", TS_DIM);
	y += 11;

	ItemStats a = getItemStats(sel, _hudItemCategory, c);
	ItemStats b;
	if (cur)
		b = getItemStats(*cur, _hudItemCategory, c);

	struct Row { Common::String text; int delta; int elem; };
	Common::Array<Row> rows;
	auto add = [&](const Common::String &label, int delta, bool tenths, int elem) {
		if (!delta)
			return;
		Common::String v = tenths ? Common::String::format("%+d.%d", delta / 10, ABS(delta) % 10)
			: Common::String::format("%+d", delta);
		if (tenths && delta < 0 && delta > -10)
			v = Common::String::format("-0.%d", -delta);
		Row row;
		row.text = label.empty() ? v : Common::String::format("%s %s", label.c_str(), v.c_str());
		row.delta = delta;
		row.elem = elem;
		rows.push_back(row);
	};
	if (_hudItemCategory == CATEGORY_WEAPON) {
		add("Avg dmg", a._avgDmgTenths - b._avgDmgTenths, true, -1);
		add("Hit %", a._hit - b._hit, false, -1);
		for (int e = 0; e < 6; ++e)
			add("dmg", a._elemDmg[e] - b._elemDmg[e], false, e);
	} else {
		add("Armor", a._ac - b._ac, false, -1);
		for (int e = 0; e < 6; ++e)
			add("", a._res[e] - b._res[e], false, e);
	}
	for (int t = 0; t < 10; ++t)
		add(Res.ATTRIBUTE_NAMES[t], a._attr[t] - b._attr[t], false, -1);

	if (rows.empty()) {
		drawText(x, y, "No change", TS_INK);
		return;
	}
	const int colW = (r.width() - 16) / 2;
	const int maxRows = MAX((r.bottom - 6 - y) / 10, 1);
	for (uint i = 0; i < rows.size() && (int)i < maxRows * 2; ++i) {
		int cx = x + (i / maxRows) * colW, cy = y + (i % maxRows) * 10;
		int style = rows[i].delta > 0 ? TS_OK : TS_BAD;
		if (rows[i].elem >= 0) {
			drawElementIcon(cx, cy - 1, rows[i].elem);
			drawText(cx + 12, cy, fitText(rows[i].text, colW - 14), style);
		} else {
			drawText(cx, cy, fitText(rows[i].text, colW - 2), style);
		}
	}
}

void Screen::drawItemBreakdown() {
	const Character &c = *_hudItemCharacter;
	Common::Rect a, b;
	infoAreas(a, b);

	// Equipment: armor pieces, totals and modifiers
	int x = a.left + 8, y = a.top + 6;
	drawText(x, y, "Equipment", TS_HEAD);
	drawTextRight(a.right - 8, y, Common::String::format("Page %d/%d", _hudItemPage + 1, INV_PAGES), TS_OK);
	y += 11;
	int n = 0;
	for (uint i = 0; i < c._armor.size() && n < 4; ++i) {
		const XeenItem &it = c._armor[i];
		if (it.empty() || !it.isEquipped())
			continue;
		int ac = getItemStats(it, CATEGORY_ARMOR, c)._ac;
		drawText(x, y, fitText(Res.ARMOR_NAMES[it._id], a.width() - 50), TS_INK);
		drawTextRight(a.right - 8, y, Common::String::format("%+d", ac), TS_OK);
		y += 9;
		++n;
	}
	int acBase = c.getArmorClass(true), items = c.itemScan(9);
	drawText(x, y, "Armor class", TS_INK);
	drawTextRight(a.right - 8, y, Common::String::format("%d + %d = %d", acBase - items, items, acBase), TS_HEAD);
	y += 11;

	static const char *const ATTR_NAMES[7] = { "Might", "Intellect", "Personality",
		"Endurance", "Speed", "Accuracy", "Luck" };
	Common::String attrs;
	for (int i = 0; i < 7; ++i) {
		int v = c.itemScan(i);
		if (v)
			attrs += Common::String::format("%s%s %+d", attrs.empty() ? "" : ", ", ATTR_NAMES[i], v);
	}
	if (!attrs.empty()) {
		drawText(x, y, fitText(attrs, a.width() - 16), TS_OK);
		y += 10;
	}
	drawText(x, y, "Resistances", TS_HEAD);
	y += 10;
	for (int r = 0; r < 6; ++r) {
		int v = c.itemScan(11 + r);
		int cx = x + (r % 3) * 66, cy = y + (r / 3) * 10;
		drawElementIcon(cx, cy - 1, r);
		drawText(cx + 12, cy, v ? Common::String::format("%+d", v) : Common::String("-"), v ? TS_OK : TS_INK);
	}

	// Compare the selected item, or show the equipped weapon's damage
	if (_hudItemSelected && !_hudItemSelected->empty()) {
		if (_hudItemCategory == CATEGORY_WEAPON || _hudItemCategory == CATEGORY_ARMOR) {
			drawItemCompare(b);
			return;
		} else if (_hudItemCategory == CATEGORY_ACCESSORY) {
			drawAccessoryInfo(b);
			return;
		} else if (_hudItemCategory == CATEGORY_MISC) {
			drawMiscInfo(b);
			return;
		}
	}

	x = b.left + 8;
	y = b.top + 6;
	drawText(x, y, "Weapon", TS_HEAD);
	y += 11;
	const XeenItem *weapon = nullptr;
	for (uint i = 0; i < c._weapons.size(); ++i) {
		const XeenItem &it = c._weapons[i];
		if (!it.empty() && it.isEquipped()) {
			weapon = &it;
			break;
		}
	}
	if (!weapon) {
		drawText(x, y, "No weapon equipped", TS_DIM);
		return;
	}
	int dice = Res.WEAPON_DAMAGE_BASE[weapon->_id], die = Res.WEAPON_DAMAGE_MULTIPLIER[weapon->_id];
	int minDmg = dice, maxDmg = dice * die;
	Common::String base = Common::String::format("%dd%d (%d-%d)", dice, die, minDmg, maxDmg);
	drawText(x, y, fitText(Res.WEAPON_NAMES[weapon->_id], b.width() - textWidth(base) - 20), TS_INK);
	drawTextRight(b.right - 8, y, base, TS_INK);
	y += 11;

	auto mod = [&](const Common::String &text, const char *why, int style, int elem) {
		int tx = x;
		if (elem >= 0) {
			drawElementIcon(x, y - 1, elem);
			tx += 12;
		}
		drawText(tx, y, text, style);
		drawTextRight(b.right - 8, y, why, TS_DIM);
		y += 9;
	};
	int flatBonus = 0;
	if (!weapon->isBad() && weapon->_material >= 37 && weapon->_material <= 58) {
		int dmg = Res.METAL_DAMAGE[weapon->_material - 37];
		int hit = Res.METAL_DAMAGE_PERCENT[weapon->_material - 37];
		flatBonus += dmg;
		mod(Common::String::format("%+d dmg %+d%% hit", dmg, hit), "weapon", TS_OK, -1);
	}
	int might = c.statBonus(c.getStat(MIGHT));
	flatBonus += might;
	mod(Common::String::format("%+d dmg Might", might), "attrib", might >= 0 ? TS_OK : TS_BAD, -1);
	if (!weapon->isBad() && weapon->_material < 37 && Res.ELEMENTAL_DAMAGE[weapon->_material] > 0)
		mod(Common::String::format("+%d", Res.ELEMENTAL_DAMAGE[weapon->_material]), "element", TS_OK,
			CLIP((int)weapon->getElementalCategory(), 0, 5));
	if (!weapon->isBad() && weapon->_material >= 59)
		mod(Common::String::format("%+d %s", Res.ATTRIBUTE_BONUSES[weapon->_material - 59],
			ATTR_NAMES[CLIP((int)weapon->getAttributeCategory(), 0, 6)]), "item", TS_OK, -1);
	if (_vm->_party->_heroism)
		mod(Common::String::format("%+d%% hit Heroism", _vm->_party->_heroism), "spell", TS_OK, -1);
	int mult = _vm->_party->_difficulty == ADVENTURER ? 3 : 1;
	if (mult > 1)
		mod("x3 damage", "difficulty", TS_OK, -1);
	y += 2;
	int lo = MAX(minDmg + flatBonus, 1) * mult, hi = MAX(maxDmg + flatBonus, 1) * mult;
	drawText(x, y, "Per hit", TS_HEAD);
	drawTextRight(b.right - 8, y, Common::String::format("%d - %d", lo, hi), TS_HEAD);
}

void Screen::drawAccessoryInfo(const Common::Rect &r) {
	const XeenItem &item = *_hudItemSelected;
	int x = r.left + 8, y = r.top + 6;
	Common::String name = Res.ACCESSORY_NAMES[MIN((int)item._id, 10)];
	if (!name.empty())
		name.setChar(toupper(name[0]), 0);
	drawText(x, y, fitText(name, r.width() - 16), TS_HEAD);
	y += 11;
	if (item.isBad()) {
		drawText(x, y, item._state._broken ? "Broken: no effect" : "Cursed: no effect", TS_BAD);
		return;
	}

	// An accessory either resists an element or raises an attribute
	bool any = false;
	if (item._material < 36 && Res.ELEMENTAL_RESISTANCES[item._material] > 0) {
		int e = ELEM_FIRE;
		while (e < ELEM_MAGIC && Res.ELEMENTAL_CATEGORIES[e] < item._material)
			++e;
		drawElementIcon(x, y - 1, e);
		drawText(x + 12, y, Common::String::format("%s resistance", Res.ELEMENTAL_NAMES[e]), TS_INK);
		drawTextRight(r.right - 8, y, Common::String::format("%+d", Res.ELEMENTAL_RESISTANCES[item._material]), TS_OK);
		any = true;
	} else if (item._material >= 59 && item._material <= 130) {
		drawText(x, y, Res.ATTRIBUTE_NAMES[item.getAttributeCategory()], TS_INK);
		drawTextRight(r.right - 8, y, Common::String::format("%+d", Res.ATTRIBUTE_BONUSES[item._material - 59]), TS_OK);
		any = true;
	}
	if (!any)
		drawText(x, y, "No magical bonus", TS_DIM);
	y += 11;
	drawText(x, y, item.isEquipped() ? "Equipped" : "Applies while equipped", TS_DIM);
}

void Screen::drawMiscInfo(const Common::Rect &r) {
	const Character &c = *_hudItemCharacter;
	const XeenItem &item = *_hudItemSelected;
	Spells &spells = *_vm->_spells;
	int x = r.left + 8, y = r.top + 6;
	if (item.isBad()) {
		drawText(x, y, item._state._broken ? "Broken: no effect" : "Cursed: no effect", TS_BAD);
		return;
	}
	if (!item._id || item._id >= 74) {
		drawText(x, y, "No magical power", TS_DIM);
		return;
	}

	// Using the item casts a spell, at the level of the character using it
	const int spellId = Res.MISC_SPELL_INDEX[item._id];
	drawText(x, y, fitText(Common::String::format("Casts %s", spells._spellNames[spellId].c_str()), r.width() - 90), TS_HEAD);
	drawTextRight(r.right - 8, y, Common::String::format("%d charge%s", item._state._counter,
		item._state._counter == 1 ? "" : "s"), item._state._counter ? TS_OK : TS_BAD);
	y += 11;
	int lo, hi;
	bool healing;
	if (spells.getSpellPowerRange(c, spellId, lo, hi, healing)) {
		drawText(x, y, Common::String::format("%s %s", healing ? "Heals" : "Damage",
			lo == hi ? Common::String::format("%d", lo).c_str() : Common::String::format("%d - %d", lo, hi).c_str()),
			healing ? TS_OK : TS_HEAD);
		drawTextRight(r.right - 8, y, Common::String::format("at level %d", c.getCurrentLevel()), TS_DIM);
		y += 11;
	}

	// The spell's description, as the guilds show it
	if (_spellDescs.empty()) {
		File f("spldesc.bin");
		while (f.pos() < f.size())
			_spellDescs.push_back(f.readString());
	}
	if (spellId < (int)_spellDescs.size()) {
		Common::String desc;
		for (const char *p = _spellDescs[spellId].c_str(); *p; ++p) {
			if ((byte)*p >= ' ')
				desc += *p;
			else if (!desc.empty() && desc.lastChar() != ' ')
				desc += ' ';
		}
		Common::Array<Common::String> lines;
		wrapText(desc, r.width() - 16, lines);
		for (uint i = 0; i < lines.size() && y + 9 <= r.bottom - 4; ++i, y += 9)
			drawText(x, y, lines[i], TS_INK);
	}
}

static const char *permanentBoostName(int mode) {
	static const char *const NAMES[] = { "Might", "Intellect", "Personality", "Endurance",
		"Speed", "Accuracy", "Luck", "Fire resist", "Electricity resist", "Cold resist",
		"Poison resist", "Energy resist", "Magic resist" };
	if (mode >= 45 && mode <= 57)
		return NAMES[mode - 45];
	if (mode == 64)
		return "Level";
	return nullptr;
}

int Screen::permanentValue(const Character &c, int mode) {
	switch (mode) {
	case 45: return c._might._permanent;
	case 46: return c._intellect._permanent;
	case 47: return c._personality._permanent;
	case 48: return c._endurance._permanent;
	case 49: return c._speed._permanent;
	case 50: return c._accuracy._permanent;
	case 51: return c._luck._permanent;
	case 52: return c._fireResistance._permanent;
	case 53: return c._electricityResistance._permanent;
	case 54: return c._coldResistance._permanent;
	case 55: return c._poisonResistance._permanent;
	case 56: return c._energyResistance._permanent;
	case 57: return c._magicResistance._permanent;
	case 64: return c._level._permanent;
	default: return 0;
	}
}

void Screen::startBoostPreview(int mode, int value) {
	_boostActive = true;
	_boostMode = mode;
	_boostValue = value;
	Party &party = *_vm->_party;
	for (uint i = 0; i < 6; ++i)
		_boostBefore[i] = i < party._activeParty.size() ? permanentValue(party._activeParty[i], mode) : 0;
}

void Screen::drawBoostPreview() {
	Party &party = *_vm->_party;
	Common::Rect a, b;
	infoAreas(a, b);

	int x = a.left + 8, y = a.top + 6;
	drawText(x, y, "Permanent boost", TS_HEAD);
	y += 11;
	if (_boostMode >= 52 && _boostMode <= 57) {
		drawElementIcon(x, y - 1, _boostMode - 52);
		drawText(x + 13, y, Common::String::format("Resist %+d", _boostValue), TS_OK);
	} else {
		drawText(x, y, Common::String::format("%s %+d", permanentBoostName(_boostMode), _boostValue), TS_OK);
	}
	y += 12;
	drawText(x, y, "Yellow = preview", TS_DIM); y += 9;
	drawText(x, y, "Green = applied", TS_DIM);

	x = b.left + 8;
	y = b.top + 6;
	const int cols[3] = { b.left + 90, b.left + 125, b.left + 160 };
	drawText(x, y, "Name", TS_HEAD);
	drawText(cols[0], y, "Base", TS_HEAD);
	drawText(cols[1], y, "Gain", TS_HEAD);
	drawText(cols[2], y, "New", TS_HEAD);
	y += 10;
	for (uint i = 0; i < party._activeParty.size() && i < 6; ++i) {
		const Character &c = party._activeParty[i];
		int before = _boostBefore[i];
		int now = permanentValue(c, _boostMode);
		bool consumed = now != before;
		int projected = MIN(before + _boostValue, 255);
		drawText(x, y, fitText(c._name, cols[0] - x - 4), TS_INK);
		drawText(cols[0], y, Common::String::format("%d", before), TS_INK);
		drawText(cols[1], y, Common::String::format("%+d", _boostValue), TS_OK);
		drawText(cols[2], y, Common::String::format("%d", consumed ? now : projected), consumed ? TS_OK : TS_GOLD);
		y += 10;
	}
}


void Screen::loadPalette(const Common::Path &name) {
	File f(name);
	for (int i = 0; i < PALETTE_SIZE; ++i)
		_tempPalette[i] = f.readByte() << 2;
}

void Screen::loadBackground(const Common::Path &name) {
	File f(name);

	assert(f.size() == (SCREEN_WIDTH * SCREEN_HEIGHT));
	f.read((byte *)getPixels(), SCREEN_WIDTH * SCREEN_HEIGHT);
	addDirtyRect(Common::Rect(0, 0, this->w, this->h));

	// The redrawn main menu replaces this background
	_menuBgOrig.clear();
	if (_hires && name.baseName().equalsIgnoreCase("world.raw")) {
		_menuBgOrig.resize(SCREEN_WIDTH * SCREEN_HEIGHT);
		memcpy(&_menuBgOrig[0], getPixels(), SCREEN_WIDTH * SCREEN_HEIGHT);
	}
}

void Screen::loadPage(int pageNum) {
	assert(pageNum == 0 || pageNum == 1);
	if (_pages[0].empty()) {
		_pages[0].create(SCREEN_WIDTH, SCREEN_HEIGHT);
		_pages[1].create(SCREEN_WIDTH, SCREEN_HEIGHT);
	}

	_pages[pageNum].blitFrom(*this);
}

void Screen::freePages() {
	_pages[0].free();
	_pages[1].free();
}

void Screen::horizMerge(int xp) {
	if (_pages[0].empty())
		return;

	for (int y = 0; y < SCREEN_HEIGHT; ++y) {
		byte *destP = (byte *)getBasePtr(0, y);
		const byte *srcP = (const byte *)_pages[0].getBasePtr(xp, y);
		Common::copy(srcP, srcP + SCREEN_WIDTH - xp, destP);

		if (xp != 0) {
			destP = (byte *)getBasePtr(SCREEN_WIDTH - xp, y);
			srcP = (const byte *)_pages[1].getBasePtr(0, y);
			Common::copy(srcP, srcP + xp, destP);
		}
	}

	markAllDirty();
}

void Screen::vertMerge(int yp) {
	if (_pages[0].empty())
		return;

	for (int y = 0; y < SCREEN_HEIGHT - yp; ++y) {
		const byte *srcP = (const byte *)_pages[0].getBasePtr(0, yp + y);
		byte *destP = (byte *)getBasePtr(0, y);
		Common::copy(srcP, srcP + SCREEN_WIDTH, destP);
	}

	for (int y = 0; y < yp; ++y) {
		const byte *srcP = (const byte *)_pages[1].getBasePtr(0, y);
		byte *destP = (byte *)getBasePtr(0, SCREEN_HEIGHT - yp + y);
		Common::copy(srcP, srcP + SCREEN_WIDTH, destP);
	}

	markAllDirty();
}

void Screen::drawScreen() {
	addDirtyRect(Common::Rect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT));
}

void Screen::fadeIn(int step) {
	_fadeIn = true;
	fadeInner(step);
}

void Screen::fadeOut(int step) {
	_fadeIn = false;
	fadeInner(step);
}

void Screen::fadeInner(int step) {
	_inFade = true;
	for (int idx = 128; idx >= 0 && !_vm->shouldExit(); idx -= step) {
		int val = MAX(idx, 0);
		bool flag = !_fadeIn;
		if (!flag) {
			val = -(val - 128);
			flag = step != 0x81;
		}
		_cineFade = CLIP(val * 2, 0, 256);

		if (!flag) {
			step = 0x80;
		} else {
			// Create a scaled palette from the temporary one
			for (int i = 0; i < PALETTE_SIZE; ++i) {
				_mainPalette[i] = (_tempPalette[i] * val * 2) >> 8;
			}

			updatePalette();
		}

		_vm->_events->pollEventsAndWait();
	}

	_inFade = false;
	update();
}

void Screen::updatePalette() {
	updatePalette(_mainPalette, 0, 16);
}

void Screen::updatePalette(const byte *pal, int start, int count16) {
	setGamePalette(pal, start, count16 * 16);
}

void Screen::saveBackground(int slot) {
	assert(slot > 0 && slot < 10);
	_savedScreens[slot - 1].copyFrom(*this);
}

void Screen::restoreBackground(int slot) {
	assert(slot > 0 && slot < 10);

	blitFrom(_savedScreens[slot - 1]);
}

bool Screen::doScroll(bool rollUp, bool fadeInFlag) {
	// The scroll is drawn over the whole original screen
	ClassicDisplay classic(this);
	Screen &screen = *_vm->_screen;
	EventsManager &events = *_vm->_events;
	const int SCROLL_L[8] = { 29, 23, 15, -5, -11, -23, -49, -71 };
	const int SCROLL_R[8] = { 165, 171, 198, 218, 228, 245, 264, 281 };

	if (_vm->_files->_ccNum) {
		if (fadeInFlag)
			screen.fadeIn(2);
		return _vm->shouldExit();
	}

	screen.saveBackground();

	// Load hand sprites
	SpriteResource *hand[16];
	for (int i = 0; i < 16; ++i) {
		Common::Path name(Common::String::format("hand%02d.vga", i));
		hand[i] = new SpriteResource(name);
	}

	// Load marb sprites
	SpriteResource *marb[5];
	for (int i = 0; i < 4; ++i) {
		Common::Path name(Common::String::format("marb%02d.vga", i + 1));
		marb[i] = new SpriteResource(name);
	}

	if (rollUp) {
		for (int i = 22, ctr = 7; i > 0 && !events.isKeyMousePressed()
			&& !_vm->shouldExit(); --i) {
			events.updateGameCounter();
			screen.restoreBackground();

			if (i > 14) {
				hand[14]->draw(0, 0, Common::Point(SCROLL_L[ctr], 0), SPRFLAG_800);
				hand[15]->draw(0, 0, Common::Point(SCROLL_R[ctr], 0), SPRFLAG_800);
				--ctr;
			} else if (i != 0) {
				hand[i - 1]->draw(0, 0);
			}

			if (i <= 20)
				marb[(i - 1) / 5]->draw(0, (i - 1) % 5);
			screen.update();

			while (!_vm->shouldExit() && events.timeElapsed() == 0)
				events.pollEventsAndWait();

			if (i == 0 && fadeInFlag)
				screen.fadeIn(2);
		}
	} else {
		for (int i = 0, ctr = 0; i < 22 && !events.isKeyMousePressed()
			&& !_vm->shouldExit(); ++i) {
			events.updateGameCounter();
			screen.restoreBackground();

			if (i < 14) {
				hand[i]->draw(0, 0);
			} else {
				hand[14]->draw(0, 0, Common::Point(SCROLL_L[ctr], 0), SPRFLAG_800);
				hand[15]->draw(0, 0, Common::Point(SCROLL_R[ctr], 0), SPRFLAG_800);
				++ctr;
			}

			if (i < 20) {
				marb[i / 5]->draw(0, i % 5);
			}
			screen.update();

			while (!_vm->shouldExit() && events.timeElapsed() == 0)
				events.pollEventsAndWait();

			if (i == 0 && fadeInFlag)
				screen.fadeIn(2);
		}
	}

	if (rollUp) {
		hand[0]->draw(0, 0);
		marb[0]->draw(0, 0);
	} else {
		screen.restoreBackground();
	}
	screen.update();

	// Free resources
	for (int i = 0; i < 4; ++i)
		delete marb[i];
	for (int i = 0; i < 16; ++i)
		delete hand[i];

	return _vm->shouldExit() || events.isKeyMousePressed();
}

} // End of namespace Xeen
} // End of namespace MM
