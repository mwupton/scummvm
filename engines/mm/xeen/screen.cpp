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
#include "mm/xeen/spells.h"

namespace MM {
namespace Xeen {

Screen::Screen(XeenEngine *vm) : _vm(vm) {
	_fadeIn = false;
	_hudLastUpdate = 0;
	_hudSpellCaster = nullptr;
	_hudSpellSelected = -1;
	_hudItemCharacter = nullptr;
	_hudItemSelected = nullptr;
	_hudItemPage = 0;
	_hudTeleportActive = false;
	_hudTeleportSel = 0;
	_hudJournalActive = false;
	_hudJournalSel = 0;
	_hudJournalTab = 0;
	_hudItemCategory = 0;
	_hudCharacter = nullptr;
	_boostActive = false;
	_boostMode = 0;
	_boostValue = 0;
	Common::fill(&_boostBefore[0], &_boostBefore[6], 0);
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

	if (_hudJournalActive) {
		drawJournal(pal, font);
		return;
	}

	if (_hudTeleportActive) {
		drawTeleportList(pal, font);
		return;
	}

	if (_boostActive) {
		drawBoostPreview(pal, font);
		return;
	}

	if (_hudSpellCaster) {
		drawSpellInfo(pal, font);
		return;
	}

	if (_hudItemCharacter) {
		drawItemBreakdown(pal, font);
		if (_hudItemSelected)
			drawItemCompare(pal, font);
		return;
	}

	if (_hudCharacter && _vm->_mode == MODE_CHARACTER_INFO) {
		drawCharacterBreakdown(pal, font);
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
	y += 18;

	// Monsters being fought: the targeted one is shown with full details
	Combat &combat = *_vm->_combat;
	Map &map = *_vm->_map;
	bool header = false;
	for (int idx = 0; idx < 3; ++idx) {
		int monsterIdx = combat._attackMonsters[idx];
		if (monsterIdx < 0 || monsterIdx >= (int)map._mobData._monsters.size())
			continue;
		MazeMonster &monster = map._mobData._monsters[monsterIdx];
		if (!monster._monsterData)
			continue;
		MonsterStruct &md = *monster._monsterData;
		bool targeted = monsterIdx == combat._monster2Attack;

		if (!header) {
			font->drawString(&_hud, "Monsters", rx, y, 140, white);
			_hud.hLine(rx, y + 11, rx + 140, grey);
			y += 16;
			header = true;
		}

		font->drawString(&_hud, Common::String::format("%c%s", targeted ? '>' : ' ',
			md._name.substr(0, 17).c_str()), rx - 6, y, 160, targeted ? yellow : white);
		y += 12;
		font->drawString(&_hud, Common::String::format("HP %d/%d  AC %d", monster._hp, md._hp, md._armorClass),
			rx, y, 150, monster._hp * 4 < md._hp ? red : green);
		y += 12;
		if (targeted) {
			const int vals[] = { md._fireResistance, md._electricityResistance, md._coldResistance,
				md._poisonResistance, md._energyResistance, md._magicResistance, md._phsyicalResistance };
			font->drawString(&_hud, "Resist:", rx, y, 150, grey);
			y += 12;
			for (int r = 0; r < 7; r += 2) {
				drawElementIcon(pal, rx, y, r);
				font->drawString(&_hud, Common::String::format("%d%%", vals[r]), rx + 12, y, 58, white);
				if (r + 1 < 7) {
					drawElementIcon(pal, rx + 74, y, r + 1);
					font->drawString(&_hud, Common::String::format("%d%%", vals[r + 1]), rx + 86, y, 58, white);
				}
				y += 12;
			}
			font->drawString(&_hud, Common::String::format("Dmg %dx%d  Spd %d", md._strikes,
				md._dmgPerStrike, md._speed), rx, y, 150, grey);
			y += 12;
		}
		y += 4;
	}

	// Spell macro buttons
	Spells &spells = *_vm->_spells;
	const Common::Rect rec = MACRO_RECORD_BUTTON, cast = MACRO_CAST_BUTTON;
	const byte recCol = spells._macroRecording ? red : dim;
	_hud.fillRect(rec, recCol);
	_hud.frameRect(rec, grey);
	font->drawString(&_hud, spells._macroRecording ? "Stop recording (Shift+Z)" : "Record macro (Shift+Z)",
		rec.left + 4, rec.top + 4, rec.width() - 8, white);
	_hud.fillRect(cast, dim);
	_hud.frameRect(cast, grey);
	font->drawString(&_hud, Common::String::format("Cast macro (Z) [%d]", (int)spells._macro.size()),
		cast.left + 4, cast.top + 4, cast.width() - 8, spells._macro.empty() ? grey : white);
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
	static const char *const NAMES[6] = { "Fire", "Electrical", "Cold", "Poison", "Energy", "Magic" };
	for (int i = 0; i < 6; ++i)
		if (!strcmp(name, NAMES[i]))
			return i;
	return -1;
}

} // End of anonymous namespace

void Screen::drawElementIcon(const byte *pal, int x, int y, int elem) {
	elem = CLIP(elem, 0, 6);
	const byte *col = ELEMENT_COLORS[elem];
	const byte main = nearestColor(pal, col[0], col[1], col[2]);
	const byte accent = nearestColor(pal, col[3], col[4], col[5]);
	for (int row = 0; row < 9; ++row) {
		for (int cx = 0; cx < 9; ++cx) {
			char ch = ELEMENT_ICONS[elem][row][cx];
			if (ch != '.')
				_hud.hLine(x + cx, y + row, x + cx, ch == 'o' ? accent : main);
		}
	}
}

void Screen::drawJournal(const byte *pal, const Graphics::Font *font) {
	Party &party = *_vm->_party;
	const byte white = nearestColor(pal, 255, 255, 255);
	const byte grey = nearestColor(pal, 120, 120, 120);
	const byte yellow = nearestColor(pal, 255, 220, 60);
	const byte cyan = nearestColor(pal, 80, 220, 230);
	const byte dim = nearestColor(pal, 60, 60, 90);

	const int count = (int)party._journal.size();
	const int sel = CLIP(_hudJournalSel, 0, MAX(count - 1, 0));
	const int rx = GAME_X + SCREEN_WIDTH + 4;
	int x = 4, y = 6;

	font->drawString(&_hud, _hudJournalTab ? "Quest items" : "Clues and messages", x, y, GAME_X - 8, yellow);
	y += 14;

	if (_hudJournalTab == 0) {
		const int rows = 26;
		if (!count)
			font->drawString(&_hud, "Nothing read yet", x, y, GAME_X - 8, grey);
		int top = CLIP(sel - rows / 2, 0, MAX(count - rows, 0));
		for (int i = top; i < count && i < top + rows; ++i) {
			const JournalEntry &e = party._journal[i];
			Common::String label = e._title.empty() ? e._text : e._title;
			if (i == sel)
				_hud.fillRect(Common::Rect(x - 2, y - 1, GAME_X - 2, y + 10), dim);
			font->drawString(&_hud, label.substr(0, 25), x, y, GAME_X - 8, i == sel ? white : grey);
			y += 12;
		}

		y = 6;
		if (count) {
			const JournalEntry &e = party._journal[sel];
			font->drawString(&_hud, e._place.empty() ? Common::String::format("Map %d", e._mazeId).c_str() : e._place.substr(0, 24).c_str(),
				rx, y, 150, cyan);
			y += 12;
			if (!e._title.empty()) {
				font->drawString(&_hud, e._title.substr(0, 24), rx, y, 150, yellow);
				y += 12;
			}
			y += 4;
			Common::Array<Common::String> lines;
			font->wordWrapText(e._text, 150, lines);
			for (uint i = 0; i < lines.size() && y < BACKEND_HEIGHT - 30; ++i, y += 11)
				font->drawString(&_hud, lines[i], rx, y, 156, white);
		}
		font->drawString(&_hud, "Up/Down: browse", rx, BACKEND_HEIGHT - 36, 150, grey);
		font->drawString(&_hud, "Tab: quest items", rx, BACKEND_HEIGHT - 24, 150, grey);
		font->drawString(&_hud, "Esc or J: close", rx, BACKEND_HEIGHT - 12, 150, grey);
	} else {
		const char **names = (_vm->getGameID() == GType_Swords) ? Res.QUEST_ITEM_NAMES_SWORDS : Res.QUEST_ITEM_NAMES;
		const int total = (_vm->getGameID() == GType_Swords) ? TOTAL_QUEST_ITEMS_SWORDS : TOTAL_QUEST_ITEMS;
		bool any = false;
		for (int i = 0; i < total && y < BACKEND_HEIGHT - 12; ++i) {
			if (party._questItems[i]) {
				font->drawString(&_hud, Common::String::format("%s", names[i]).substr(0, 25), x, y, GAME_X - 8, white);
				y += 12;
				any = true;
			}
		}
		if (!any)
			font->drawString(&_hud, "None", x, y, GAME_X - 8, grey);
		font->drawString(&_hud, "Tab: clues", rx, BACKEND_HEIGHT - 24, 150, grey);
		font->drawString(&_hud, "Esc or J: close", rx, BACKEND_HEIGHT - 12, 150, grey);
	}
}

void Screen::drawTeleportList(const byte *pal, const Graphics::Font *font) {
	Party &party = *_vm->_party;
	const byte white = nearestColor(pal, 255, 255, 255);
	const byte grey = nearestColor(pal, 120, 120, 120);
	const byte yellow = nearestColor(pal, 255, 220, 60);
	const byte cyan = nearestColor(pal, 80, 220, 230);
	const byte dim = nearestColor(pal, 60, 60, 90);

	const int count = (int)party._visitedPlaces.size();
	const int sel = CLIP(_hudTeleportSel, 0, MAX(count - 1, 0));
	const int rows = 26;
	int x = 4, y = 6;
	font->drawString(&_hud, "Visited places", x, y, GAME_X - 8, yellow);
	y += 14;
	int top = CLIP(sel - rows / 2, 0, MAX(count - rows, 0));
	for (int i = top; i < count && i < top + rows; ++i) {
		const VisitedPlace &p = party._visitedPlaces[i];
		Common::String name = p._name.empty() ? Common::String::format("Map %d", p._mazeId) : p._name;
		if (i == sel)
			_hud.fillRect(Common::Rect(x - 2, y - 1, GAME_X - 2, y + 10), dim);
		font->drawString(&_hud, name.substr(0, 25), x, y, GAME_X - 8, i == sel ? white : grey);
		y += 12;
	}

	const int rx = GAME_X + SCREEN_WIDTH + 4;
	y = 6;
	font->drawString(&_hud, "Teleport", rx, y, 150, yellow);
	y += 16;
	if (count) {
		const VisitedPlace &p = party._visitedPlaces[sel];
		Common::String name = p._name.empty() ? Common::String::format("Map %d", p._mazeId) : p._name;
		font->drawString(&_hud, name.substr(0, 24), rx, y, 150, white);
		y += 14;
		font->drawString(&_hud, Common::String::format("Map %d (%s)", p._mazeId, p._ccNum ? "Darkside" : "Clouds"), rx, y, 150, cyan);
		y += 12;
		font->drawString(&_hud, Common::String::format("Entrance (%d, %d)", p._pos.x, p._pos.y), rx, y, 150, cyan);
		y += 24;
	}
	font->drawString(&_hud, "Up/Down: choose", rx, y, 150, grey); y += 12;
	font->drawString(&_hud, "PgUp/PgDn: jump", rx, y, 150, grey); y += 12;
	font->drawString(&_hud, "Enter: travel there", rx, y, 150, grey); y += 12;
	font->drawString(&_hud, "Esc or T: cancel", rx, y, 150, grey);
}

void Screen::drawCharacterBreakdown(const byte *pal, const Graphics::Font *font) {
	const Character &c = *_hudCharacter;
	const byte white = nearestColor(pal, 255, 255, 255);
	const byte grey = nearestColor(pal, 120, 120, 120);
	const byte green = nearestColor(pal, 60, 220, 60);
	const byte red = nearestColor(pal, 220, 40, 40);
	const byte yellow = nearestColor(pal, 255, 220, 60);
	const byte cyan = nearestColor(pal, 80, 220, 230);

	// Left panel: attributes. Columns are base, equipment, temporary and total
	int x = 4, y = 6;
	font->drawString(&_hud, c._name.substr(0, 18), x, y, GAME_X - 8, yellow);
	y += 14;
	font->drawString(&_hud, "Attribute", x, y, 60, grey);
	font->drawString(&_hud, "Base", 62, y, 26, white);
	font->drawString(&_hud, "Item", 90, y, 26, cyan);
	font->drawString(&_hud, "Temp", 118, y, 26, green);
	font->drawString(&_hud, "Tot", 146, y, 14, yellow);
	y += 12;
	_hud.hLine(x, y, GAME_X - 4, grey);
	y += 4;

	static const char *const ATTR_NAMES[7] = { "Might", "Intellect", "Personality",
		"Endurance", "Speed", "Accuracy", "Luck" };
	for (int a = 0; a < 7; ++a) {
		Attribute attr = (Attribute)a;
		int base = c.getStat(attr, true);
		int total = c.getStat(attr);
		int item = c.itemScan(a);
		int temp = total - base;
		// itemScan is already included in the base-only value, so split it out
		base -= item;
		const AttributePair *ap = nullptr;
		switch (a) {
		case MIGHT: ap = &c._might; break;
		case INTELLECT: ap = &c._intellect; break;
		case PERSONALITY: ap = &c._personality; break;
		case ENDURANCE: ap = &c._endurance; break;
		case SPEED: ap = &c._speed; break;
		case ACCURACY: ap = &c._accuracy; break;
		case LUCK: ap = &c._luck; break;
		}
		(void)ap;
		font->drawString(&_hud, ATTR_NAMES[a], x, y, 60, white);
		font->drawString(&_hud, Common::String::format("%d", base), 62, y, 26, white);
		font->drawString(&_hud, item ? Common::String::format("%+d", item) : Common::String("-"), 90, y, 26, item ? (item > 0 ? cyan : red) : grey);
		font->drawString(&_hud, temp ? Common::String::format("%+d", temp) : Common::String("-"), 118, y, 26, temp ? (temp > 0 ? green : red) : grey);
		font->drawString(&_hud, Common::String::format("%d", total), 146, y, 14, yellow);
		y += 12;
	}
	y += 6;
	int acBase = c.getArmorClass(true), acTot = c.getArmorClass();
	font->drawString(&_hud, "Armor Class", x, y, 60, white);
	font->drawString(&_hud, Common::String::format("%d", acBase - c.itemScan(9)), 62, y, 26, white);
	font->drawString(&_hud, Common::String::format("%+d", c.itemScan(9)), 90, y, 26, cyan);
	font->drawString(&_hud, Common::String::format("%+d", acTot - acBase), 118, y, 26, green);
	font->drawString(&_hud, Common::String::format("%d", acTot), 146, y, 14, yellow);
	y += 12;
	font->drawString(&_hud, "Level", x, y, 60, white);
	font->drawString(&_hud, Common::String::format("%d", c._level._permanent), 62, y, 26, white);
	font->drawString(&_hud, "-", 90, y, 26, grey);
	font->drawString(&_hud, c._level._temporary ? Common::String::format("%+d", c._level._temporary) : Common::String("-"), 118, y, 26, green);
	font->drawString(&_hud, Common::String::format("%d", c.getCurrentLevel()), 146, y, 14, yellow);

	// Right panel: resistances
	const int rx = GAME_X + SCREEN_WIDTH + 4;
	y = 6;
	font->drawString(&_hud, "Resistances", rx, y, 150, yellow);
	y += 14;
	font->drawString(&_hud, "Type", rx, y, 40, grey);
	font->drawString(&_hud, "Base", rx + 44, y, 26, white);
	font->drawString(&_hud, "Item", rx + 74, y, 26, cyan);
	font->drawString(&_hud, "Temp", rx + 104, y, 26, green);
	font->drawString(&_hud, "Tot", rx + 134, y, 22, yellow);
	y += 12;
	_hud.hLine(rx, y, BACKEND_WIDTH - 4, grey);
	y += 4;
	struct ResistRow { int elem; const AttributePair *ap; int itemId; };
	const ResistRow rows[] = {
		{ 0, &c._fireResistance, 11 }, { 1, &c._electricityResistance, 12 },
		{ 2, &c._coldResistance, 13 }, { 3, &c._poisonResistance, 14 },
		{ 4, &c._energyResistance, 15 }, { 5, &c._magicResistance, 16 }
	};
	for (const ResistRow &r : rows) {
		int item = c.itemScan(r.itemId);
		int base = r.ap->_permanent, temp = r.ap->_temporary;
		drawElementIcon(pal, rx + 2, y, r.elem);
		font->drawString(&_hud, Common::String::format("%d", base), rx + 44, y, 26, white);
		font->drawString(&_hud, item ? Common::String::format("%+d", item) : Common::String("-"), rx + 74, y, 26, item ? cyan : grey);
		font->drawString(&_hud, temp ? Common::String::format("%+d", temp) : Common::String("-"), rx + 104, y, 26, temp ? green : grey);
		font->drawString(&_hud, Common::String::format("%d", base + item + temp), rx + 134, y, 22, yellow);
		y += 12;
	}
	y += 8;
	font->drawString(&_hud, "Base = natural + age", rx, y, 156, grey); y += 12;
	font->drawString(&_hud, "Item = equipment bonus", rx, y, 156, cyan); y += 12;
	font->drawString(&_hud, "Temp = spells, wells, etc.", rx, y, 156, green); y += 12;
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
	SD(MS_GolemStopper, "Stop golems", SR_SINGLE, 0, 0, false),
	SD(MS_HolyWord, "Holy (undead)", SR_GROUP, 0, 0, false),
	SD(MS_Hynotize, "Hypnotize", SR_GROUP, 0, 0, false),
	SD(MS_InsectSpray, "Insects", SR_GROUP, 0, 0, false),
	SD(MS_MagicArrow, "Magic", SR_SINGLE, 0, 0, false),
	SD(MS_MassDistortion, "Halve HP", SR_GROUP, 0, 0, false),
	SD(MS_Pain, "Pain", SR_GROUP, 0, 0, false),
	SD(MS_Sleep, "Sleep", SR_GROUP, 0, 0, false),
	SD(MS_TurnUndead, "Turn undead", SR_GROUP, 0, 0, false)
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

const char *rangeShort(SpellRange r) {
	switch (r) {
	case SR_SINGLE: return "One";
	case SR_GROUP: return "Grp";
	case SR_ALL: return "All";
	default: return "-";
	}
}

Common::String damageText(const SpellDamageInfo &d, int level) {
	if (d._max == 0)
		return "effect";
	int lo = d._perLevel ? d._min * level : d._min;
	int hi = d._perLevel ? d._max * level : d._max;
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

void Screen::drawSpellInfo(const byte *pal, const Graphics::Font *font) {
	const Character &c = *_hudSpellCaster;
	Spells &spells = *_vm->_spells;
	const byte white = nearestColor(pal, 255, 255, 255);
	const byte grey = nearestColor(pal, 120, 120, 120);
	const byte yellow = nearestColor(pal, 255, 220, 60);
	const byte orange = nearestColor(pal, 255, 150, 40);
	const byte green = nearestColor(pal, 60, 220, 60);
	const int level = c.getCurrentLevel();

	// Left panel: all damaging/offensive spells the character can cast
	int x = 4, y = 6;
	font->drawString(&_hud, Common::String::format("Attack spells (Lv %d)", level), x, y, GAME_X - 8, yellow);
	y += 14;
	for (uint i = 0; i < _hudSpellIds.size() && y < BACKEND_HEIGHT - 12; ++i) {
		const SpellDamageInfo *d = findSpellDamage(_hudSpellIds[i]);
		if (!d)
			continue;
		bool sel = (int)i == _hudSpellSelected;
		Common::String name = spells._spellNames[_hudSpellIds[i]].substr(0, 12);
		font->drawString(&_hud, name, x, y, 90, sel ? yellow : white);
		font->drawString(&_hud, Common::String::format("%s %s", rangeShort(d->_range), damageText(*d, level).c_str()),
			x + 92, y, GAME_X - x - 94, sel ? yellow : orange);
		y += 11;
	}

	// Right panel: details of the selected spell
	const int rx = GAME_X + SCREEN_WIDTH + 4;
	y = 6;
	font->drawString(&_hud, "Spell details", rx, y, 150, yellow);
	y += 14;
	if (_hudSpellSelected < 0 || _hudSpellSelected >= (int)_hudSpellIds.size()) {
		font->drawString(&_hud, "Select a spell (1-0)", rx, y, 156, grey);
		return;
	}
	int spellId = _hudSpellIds[_hudSpellSelected];
	font->drawString(&_hud, spells._spellNames[spellId].substr(0, 22), rx, y, 156, white);
	y += 14;
	font->drawString(&_hud, Common::String::format("SP cost: %d", spells.calcSpellPoints(spellId, c.getSpellsExpenseFactor())), rx, y, 156, grey);
	y += 12;
	const SpellDamageInfo *d = findSpellDamage(spellId);
	if (!d) {
		font->drawString(&_hud, "Utility spell", rx, y, 156, green);
		return;
	}
	font->drawString(&_hud, "Type:", rx, y, 40, orange);
	drawElementIcon(pal, rx + 42, y, elementFromName(d->_type));
	y += 12;
	font->drawString(&_hud, Common::String::format("Range: %s", rangeName(d->_range)), rx, y, 156, white);
	y += 12;
	if (d->_max) {
		font->drawString(&_hud, Common::String::format("Damage: %s", damageText(*d, level).c_str()), rx, y, 156, yellow);
		y += 12;
		if (d->_perLevel)
			font->drawString(&_hud, Common::String::format("(%d-%d x level %d)", d->_min, d->_max, level), rx, y, 156, grey);
		else
			font->drawString(&_hud, "(fixed, not level based)", rx, y, 156, grey);
	}
}

void Screen::drawItemCompare(const byte *pal, const Graphics::Font *font) {
	const Character &c = *_hudItemCharacter;
	const XeenItem &sel = *_hudItemSelected;
	const byte white = nearestColor(pal, 255, 255, 255);
	const byte grey = nearestColor(pal, 120, 120, 120);
	const byte yellow = nearestColor(pal, 255, 220, 60);
	const byte green = nearestColor(pal, 60, 220, 60);
	const byte red = nearestColor(pal, 220, 40, 40);

	if (_hudItemCategory != CATEGORY_WEAPON && _hudItemCategory != CATEGORY_ARMOR)
		return;
	if (sel.empty())
		return;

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
	if (cur == &sel) {
		font->drawString(&_hud, "Selected item is already equipped", GAME_X + 4, GAME_Y + SCREEN_HEIGHT + 4, 312, grey);
		return;
	}

	ItemStats a = getItemStats(sel, _hudItemCategory, c);
	ItemStats b;
	if (cur)
		b = getItemStats(*cur, _hudItemCategory, c);

	const int x0 = GAME_X + 4;
	int y = GAME_Y + SCREEN_HEIGHT + 4;
	font->drawString(&_hud, cur ? "If equipped, change vs. current item:" : "If equipped (nothing in that slot now):", x0, y, 312, yellow);
	y += 13;

	struct Row { Common::String text; int delta; int elem; };
	Common::Array<Row> rows;
	auto add = [&](const Common::String &label, int delta, bool tenths = false, int elem = -1) {
		if (!delta)
			return;
		Common::String v = tenths ? Common::String::format("%+d.%d", delta / 10, ABS(delta) % 10)
			: Common::String::format("%+d", delta);
		if (tenths && delta < 0 && delta > -10)
			v = Common::String::format("-0.%d", -delta);
		Row r;
		r.text = Common::String::format("%s %s", label.c_str(), v.c_str());
		r.delta = delta;
		r.elem = elem;
		rows.push_back(r);
	};

	if (_hudItemCategory == CATEGORY_WEAPON) {
		add("Avg dmg", a._avgDmgTenths - b._avgDmgTenths, true);
		add("Hit %", a._hit - b._hit);
		for (int e = 0; e < 6; ++e)
			add("dmg", a._elemDmg[e] - b._elemDmg[e], false, e);
	} else {
		add("Armor", a._ac - b._ac);
		for (int e = 0; e < 6; ++e)
			add("res", a._res[e] - b._res[e], false, e);
	}
	for (int t = 0; t < 10; ++t)
		add(Res.ATTRIBUTE_NAMES[t], a._attr[t] - b._attr[t]);

	if (rows.empty()) {
		font->drawString(&_hud, "No change", x0, y, 312, grey);
		return;
	}
	int col = 0, y0 = y;
	for (uint i = 0; i < rows.size(); ++i) {
		int x = x0 + col * 104;
		if (rows[i].elem >= 0) {
			drawElementIcon(pal, x, y, rows[i].elem);
			font->drawString(&_hud, rows[i].text, x + 11, y, 91, rows[i].delta > 0 ? green : red);
		} else {
			font->drawString(&_hud, rows[i].text, x, y, 102, rows[i].delta > 0 ? green : red);
		}
		if (++col == 3) {
			col = 0;
			y += 11;
			if (y > BACKEND_HEIGHT - 12)
				break;
		}
	}
	(void)y0;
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
	font->drawString(&_hud, Common::String::format("Backpack page %d/%d (PgUp/PgDn)", _hudItemPage + 1, INV_PAGES), x, y, GAME_X - 8, grey);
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
	any = false;
	for (int r = 0; r < 6; ++r) {
		int v = c.itemScan(11 + r);
		if (v) {
			drawElementIcon(pal, x + 6, y, r);
			font->drawString(&_hud, Common::String::format("%+d", v), x + 20, y, GAME_X - 26, green);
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
		int e = (int)weapon->getElementalCategory();
		drawElementIcon(pal, rx, y, CLIP(e, 0, 5));
		font->drawString(&_hud, Common::String::format("+%d", Res.ELEMENTAL_DAMAGE[weapon->_material]), rx + 12, y, 88, orange);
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

/**
 * Returns the name of the stat altered by a permanent boost mode, or nullptr
 */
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

void Screen::drawBoostPreview(const byte *pal, const Graphics::Font *font) {
	Party &party = *_vm->_party;
	const byte white = nearestColor(pal, 255, 255, 255);
	const byte grey = nearestColor(pal, 120, 120, 120);
	const byte yellow = nearestColor(pal, 255, 220, 60);
	const byte green = nearestColor(pal, 60, 220, 60);

	int x = 4, y = 6;
	font->drawString(&_hud, "Permanent boost", x, y, GAME_X - 8, yellow);
	y += 13;
	if (_boostMode >= 52 && _boostMode <= 57) {
		drawElementIcon(pal, x, y, _boostMode - 52);
		font->drawString(&_hud, Common::String::format("Resist %+d", _boostValue), x + 12, y, GAME_X - 20, green);
	} else {
		font->drawString(&_hud, Common::String::format("%s %+d", permanentBoostName(_boostMode), _boostValue), x, y, GAME_X - 8, green);
	}
	y += 16;
	font->drawString(&_hud, "Name", x, y, 50, grey);
	font->drawString(&_hud, "Base", 64, y, 28, grey);
	font->drawString(&_hud, "Gain", 96, y, 28, grey);
	font->drawString(&_hud, "New", 128, y, 28, grey);
	y += 12;
	_hud.hLine(x, y, GAME_X - 4, grey);
	y += 4;

	for (uint i = 0; i < party._activeParty.size() && i < 6; ++i) {
		const Character &c = party._activeParty[i];
		int before = _boostBefore[i];
		int now = permanentValue(c, _boostMode);
		bool consumed = now != before;
		int projected = MIN(before + _boostValue, 255);
		font->drawString(&_hud, c._name.substr(0, 7), x, y, 58, white);
		font->drawString(&_hud, Common::String::format("%d", before), 64, y, 28, white);
		font->drawString(&_hud, Common::String::format("%+d", _boostValue), 96, y, 28, green);
		font->drawString(&_hud, Common::String::format("%d", consumed ? now : projected), 128, y, 28, consumed ? green : yellow);
		y += 12;
	}
	y += 8;
	font->drawString(&_hud, "Yellow = preview,", x, y, GAME_X - 8, grey); y += 11;
	font->drawString(&_hud, "green = applied", x, y, GAME_X - 8, grey);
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
