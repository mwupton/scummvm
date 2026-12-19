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
#include "graphics/paletteman.h"
#include "graphics/surface.h"
#include "mm/xeen/screen.h"
#include "mm/xeen/resources.h"
#include "mm/xeen/window.h"
#include "graphics/font.h"
#include "graphics/fontman.h"
#include "mm/xeen/xeen.h"

namespace MM {
namespace Xeen {

Screen::Screen(XeenEngine *vm) : _vm(vm) {
	_fadeIn = false;
	_hudLastUpdate = 0;
	_hudItemCharacter = nullptr;
	create(SCREEN_WIDTH, SCREEN_HEIGHT);
	_hud.create(BACKEND_WIDTH, BACKEND_HEIGHT);
	Common::fill(&_tempPalette[0], &_tempPalette[PALETTE_SIZE], 0);
	Common::fill(&_mainPalette[0], &_mainPalette[PALETTE_SIZE], 0);
}

void Screen::update() {
	_dirtyRects.merge();

	uint32 now = g_system->getMillis();
	if (now - _hudLastUpdate >= 100 || now < _hudLastUpdate) {
		_hudLastUpdate = now;
		drawHud();
		const Common::Rect leftR(0, 0, GAME_X, BACKEND_HEIGHT);
		const Common::Rect rightR(GAME_X + SCREEN_WIDTH, 0, BACKEND_WIDTH, BACKEND_HEIGHT);
		const Common::Rect topR(GAME_X, 0, GAME_X + SCREEN_WIDTH, GAME_Y);
		const Common::Rect botR(GAME_X, GAME_Y + SCREEN_HEIGHT, GAME_X + SCREEN_WIDTH, BACKEND_HEIGHT);
		const Common::Rect *rects[4] = { &leftR, &rightR, &topR, &botR };
		for (int i = 0; i < 4; ++i)
			g_system->copyRectToScreen(_hud.getBasePtr(rects[i]->left, rects[i]->top),
				_hud.pitch, rects[i]->left, rects[i]->top, rects[i]->width(), rects[i]->height());
	}

	for (Graphics::DirtyRectList::const_iterator i = _dirtyRects.begin(); i != _dirtyRects.end(); ++i) {
		const Common::Rect &r = *i;
		g_system->copyRectToScreen(getBasePtr(r.left, r.top), pitch,
			r.left + GAME_X, r.top + GAME_Y, r.width(), r.height());
	}

	updateScreen();
	_dirtyRects.clear();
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

void Screen::drawHud() {
	byte pal[PALETTE_SIZE];
	g_system->getPaletteManager()->grabPalette(pal, 0, PALETTE_COUNT);
	const byte black = nearestColor(pal, 0, 0, 0);
	_hud.clear(black);

	if (_vm->_mode == MODE_STARTUP || _vm->_gameMode == GMODE_MENU || _vm->_gameMode == GMODE_STARTUP || !_vm->_party || _vm->_party->_activeParty.empty())
		return;

	const Graphics::Font *font = FontMan.getFontByUsage(Graphics::FontManager::kConsoleFont);
	if (!font)
		return;

	const byte white = nearestColor(pal, 255, 255, 255);
	const byte grey = nearestColor(pal, 120, 120, 120);
	const byte red = nearestColor(pal, 220, 40, 40);
	const byte blue = nearestColor(pal, 60, 100, 240);
	const byte yellow = nearestColor(pal, 255, 220, 60);
	const byte green = nearestColor(pal, 60, 220, 60);
	const byte dim = nearestColor(pal, 50, 50, 50);

	Party &party = *_vm->_party;

	if (_hudItemCharacter) {
		drawItemBreakdown(pal, font);
		return;
	}

	// Left panel: party vitals, one block per party member
	const int blockH = BACKEND_HEIGHT / 6;
	for (uint i = 0; i < party._activeParty.size() && i < 6; ++i) {
		Character &c = party._activeParty[i];
		int y = i * blockH + 4;
		Common::String name = c._name.substr(0, 17);
		font->drawString(&_hud, name, 6, y, GAME_X - 12, white);

		int maxHp = MAX(c.getMaxHP(), 1), maxSp = MAX(c.getMaxSP(), 1);
		int hp = CLIP(c._currentHp, 0, maxHp), sp = CLIP(c._currentSp, 0, maxSp);

		Common::String s = Common::String::format("HP %d/%d", c._currentHp, c.getMaxHP());
		font->drawString(&_hud, s, 6, y + 12, GAME_X - 12, yellow);
		_hud.fillRect(Common::Rect(6, y + 24, GAME_X - 6, y + 31), dim);
		_hud.fillRect(Common::Rect(6, y + 24, 6 + (GAME_X - 12) * hp / maxHp, y + 31),
			hp * 4 < maxHp ? red : green);

		s = Common::String::format("SP %d/%d", c._currentSp, c.getMaxSP());
		font->drawString(&_hud, s, 6, y + 33, GAME_X - 12, blue);
		_hud.fillRect(Common::Rect(6, y + 45, GAME_X - 6, y + 52), dim);
		_hud.fillRect(Common::Rect(6, y + 45, 6 + (GAME_X - 12) * sp / maxSp, y + 52), blue);

		_hud.hLine(0, (i + 1) * blockH - 1, GAME_X - 1, grey);
	}

	// Right panel: party resources and active effects
	const int rx = GAME_X + SCREEN_WIDTH + 8;
	int y = 6;
	Common::String s = Common::String::format("Gold  %u", party._gold);
	font->drawString(&_hud, s, rx, y, 140, yellow); y += 12;
	s = Common::String::format("Gems  %u", party._gems);
	font->drawString(&_hud, s, rx, y, 140, white); y += 12;
	s = Common::String::format("Food  %u", party._food);
	font->drawString(&_hud, s, rx, y, 140, white); y += 12;
	s = Common::String::format("Day   %d", party._day);
	font->drawString(&_hud, s, rx, y, 140, white); y += 12;
	static const char *const DIRS[4] = { "North", "East", "South", "West" };
	s = Common::String::format("Map %d  (%d,%d) %s", party._mazeId, party._mazePosition.x,
		party._mazePosition.y, DIRS[(int)party._mazeDirection & 3]);
	font->drawString(&_hud, s, rx, y, 150, grey); y += 20;

	font->drawString(&_hud, "Active effects", rx, y, 140, white);
	_hud.hLine(rx, y + 11, rx + 140, grey);
	y += 16;
	struct Effect { const char *name; int value; };
	const Effect effects[] = {
		{ "Bless", party._blessed }, { "Power Shield", party._powerShield },
		{ "Holy Bonus", party._holyBonus }, { "Heroism", party._heroism },
		{ "Levitate", party._levitateCount }, { "Light", party._lightCount },
		{ "Wizard Eye", party._wizardEyeActive }, { "Clairvoyance", party._clairvoyanceActive },
		{ "Walk on Water", party._walkOnWaterActive }
	};
	bool any = false;
	for (const Effect &e : effects) {
		if (!e.value)
			continue;
		any = true;
		s = e.value > 1 ? Common::String::format("%s (%d)", e.name, e.value) : Common::String(e.name);
		font->drawString(&_hud, s, rx, y, 150, green);
		y += 12;
	}
	if (!any)
		font->drawString(&_hud, "None", rx, y, 140, grey);
}

void Screen::drawItemBreakdown(const byte *pal, const Graphics::Font *font) {
	const Character &c = *_hudItemCharacter;
	const byte white = nearestColor(pal, 255, 255, 255);
	const byte grey = nearestColor(pal, 120, 120, 120);
	const byte green = nearestColor(pal, 60, 220, 60);
	const byte red = nearestColor(pal, 220, 40, 40);
	const byte yellow = nearestColor(pal, 255, 220, 60);
	const byte cyan = nearestColor(pal, 80, 220, 230);
	const byte orange = nearestColor(pal, 255, 150, 40);

	// Left panel: modifiers provided by all equipped items, grouped by type
	int x = 4, y = 6;
	font->drawString(&_hud, "Equipment modifiers", x, y, GAME_X - 8, yellow);
	y += 14;
	static const char *const ATTR_NAMES[7] = { "Might", "Intellect", "Personality",
		"Endurance", "Speed", "Accuracy", "Luck" };
	font->drawString(&_hud, "Attribute modifiers", x, y, GAME_X - 8, cyan);
	y += 12;
	bool any = false;
	for (int a = 0; a < 7; ++a) {
		int v = c.itemScan(a);
		if (v) {
			font->drawString(&_hud, Common::String::format("%s %+d", ATTR_NAMES[a], v), x + 6, y, GAME_X - 12, v > 0 ? green : red);
			y += 12;
			any = true;
		}
	}
	if (!any) { font->drawString(&_hud, "none", x + 6, y, GAME_X - 12, grey); y += 12; }
	y += 6;
	font->drawString(&_hud, "Armor modifier", x, y, GAME_X - 8, cyan);
	y += 12;
	font->drawString(&_hud, Common::String::format("AC %+d", c.itemScan(9)), x + 6, y, GAME_X - 12, white);
	y += 18;
	font->drawString(&_hud, "Resistance modifiers", x, y, GAME_X - 8, cyan);
	y += 12;
	static const char *const RES_NAMES[6] = { "Fire", "Elec", "Cold", "Poison", "Energy", "Magic" };
	any = false;
	for (int r = 0; r < 6; ++r) {
		int v = c.itemScan(11 + r);
		if (v) {
			font->drawString(&_hud, Common::String::format("%s %+d", RES_NAMES[r], v), x + 6, y, GAME_X - 12, green);
			y += 12;
			any = true;
		}
	}
	if (!any) font->drawString(&_hud, "none", x + 6, y, GAME_X - 12, grey);

	// Right panel: damage breakdown for the equipped weapon
	const int rx = GAME_X + SCREEN_WIDTH + 4;
	y = 6;
	font->drawString(&_hud, "Weapon damage", rx, y, 150, yellow);
	y += 14;

	const XeenItem *weapon = nullptr;
	for (uint i = 0; i < c._weapons.size(); ++i) {
		const XeenItem &it = c._weapons[i];
		if (!it.empty() && it.isEquipped()) {
			weapon = &it;
			break;
		}
	}
	if (!weapon) {
		font->drawString(&_hud, "No weapon equipped", rx, y, 150, grey);
		return;
	}

	int dice = Res.WEAPON_DAMAGE_BASE[weapon->_id], die = Res.WEAPON_DAMAGE_MULTIPLIER[weapon->_id];
	font->drawString(&_hud, Res.WEAPON_NAMES[weapon->_id], rx, y, 150, white);
	y += 14;
	int minDmg = dice, maxDmg = dice * die;
	font->drawString(&_hud, Common::String::format("Base: %dd%d  (%d-%d)", dice, die, minDmg, maxDmg), rx, y, 156, white);
	y += 16;
	font->drawString(&_hud, "Modifiers", rx, y, 150, grey);
	_hud.hLine(rx, y + 11, BACKEND_WIDTH - 4, grey);
	y += 15;

	int flatBonus = 0;
	if (!weapon->isBad() && weapon->_material >= 37 && weapon->_material <= 58) {
		int dmg = Res.METAL_DAMAGE[weapon->_material - 37];
		int hit = Res.METAL_DAMAGE_PERCENT[weapon->_material - 37];
		flatBonus += dmg;
		font->drawString(&_hud, Common::String::format("%+d dmg %+d%% hit", dmg, hit), rx, y, 100, green);
		font->drawString(&_hud, "(weapon)", rx + 104, y, 50, grey);
		y += 12;
	}
	int might = c.statBonus(c.getStat(MIGHT));
	flatBonus += might;
	font->drawString(&_hud, Common::String::format("%+d dmg Might", might), rx, y, 100, might >= 0 ? green : red);
	font->drawString(&_hud, "(attrib)", rx + 104, y, 50, grey);
	y += 12;
	if (!weapon->isBad() && weapon->_material < 37 && Res.ELEMENTAL_DAMAGE[weapon->_material] > 0) {
		static const char *const ELEM[6] = { "Fire", "Elec", "Cold", "Poison", "Energy", "Magic" };
		int e = (int)weapon->getElementalCategory();
		font->drawString(&_hud, Common::String::format("+%d %s", Res.ELEMENTAL_DAMAGE[weapon->_material], ELEM[CLIP(e, 0, 5)]), rx, y, 100, orange);
		font->drawString(&_hud, "(element)", rx + 104, y, 50, grey);
		y += 12;
	}
	if (!weapon->isBad() && weapon->_material >= 59) {
		int bonus = Res.ATTRIBUTE_BONUSES[weapon->_material - 59];
		font->drawString(&_hud, Common::String::format("%+d %s", bonus, ATTR_NAMES[CLIP((int)weapon->getAttributeCategory(), 0, 6)]), rx, y, 100, cyan);
		font->drawString(&_hud, "(item)", rx + 104, y, 50, grey);
		y += 12;
	}
	if (_vm->_party->_heroism) {
		font->drawString(&_hud, Common::String::format("%+d%% hit Heroism", _vm->_party->_heroism), rx, y, 100, green);
		font->drawString(&_hud, "(spell)", rx + 104, y, 50, grey);
		y += 12;
	}
	int mult = _vm->_party->_difficulty == ADVENTURER ? 3 : 1;
	if (mult > 1) {
		font->drawString(&_hud, "x3 damage", rx, y, 100, green);
		font->drawString(&_hud, "(difficulty)", rx + 104, y, 56, grey);
		y += 12;
	}
	y += 6;
	font->drawString(&_hud, "Per hit total", rx, y, 150, yellow);
	y += 12;
	int lo = MAX(minDmg + flatBonus, 1) * mult, hi = MAX(maxDmg + flatBonus, 1) * mult;
	font->drawString(&_hud, Common::String::format("%d - %d", lo, hi), rx + 6, y, 150, white);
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
	for (int idx = 128; idx >= 0 && !_vm->shouldExit(); idx -= step) {
		int val = MAX(idx, 0);
		bool flag = !_fadeIn;
		if (!flag) {
			val = -(val - 128);
			flag = step != 0x81;
		}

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

	update();
}

void Screen::updatePalette() {
	updatePalette(_mainPalette, 0, 16);
}

void Screen::updatePalette(const byte *pal, int start, int count16) {
	g_system->getPaletteManager()->setPalette(pal, start, count16 * 16);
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
