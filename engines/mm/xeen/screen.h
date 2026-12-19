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

#ifndef XEEN_SCREEN_H
#define XEEN_SCREEN_H

#include "common/rect.h"
#include "graphics/font.h"
#include "graphics/screen.h"
#include "mm/xeen/font.h"
#include "mm/xeen/sprites.h"
#include "mm/xeen/character.h"

namespace MM {
namespace Xeen {

#define SCREEN_WIDTH 320
#define SCREEN_HEIGHT 200
// The backend surface is 16:9. The original 320x200 game screen is centered
// within it, and the surrounding space is used for extra information panels
#define BACKEND_WIDTH 640
#define BACKEND_HEIGHT 360
#define GAME_X ((BACKEND_WIDTH - SCREEN_WIDTH) / 2)
#define GAME_Y ((BACKEND_HEIGHT - SCREEN_HEIGHT) / 2)
// On-screen spell macro buttons (backend coordinates, in the right panel)
#define MACRO_RECORD_BUTTON Common::Rect(GAME_X + SCREEN_WIDTH + 10, 308, BACKEND_WIDTH - 10, 328)
#define MACRO_CAST_BUTTON Common::Rect(GAME_X + SCREEN_WIDTH + 10, 332, BACKEND_WIDTH - 10, 352)
#define PALETTE_COUNT 256
#define PALETTE_SIZE (256 * 3)

class XeenEngine;

class Screen : public Graphics::Screen {
private:
	XeenEngine *_vm;
	byte _mainPalette[PALETTE_SIZE];
	byte _tempPalette[PALETTE_SIZE];
	XSurface _pages[2];
	XSurface _savedScreens[10];
	bool _fadeIn;

	/**
	 * Mark the entire screen for drawing
	 */
	void drawScreen();

	void fadeInner(int step);

	void updatePalette();

	void updatePalette(const byte *pal, int start, int count16);

	/**
	 * Information panel rendering in the area surrounding the game screen
	 */
	Graphics::ManagedSurface _hud;
	uint32 _hudLastUpdate;
	byte nearestColor(const byte *pal, int r, int g, int b) const;
	void drawHud();
	void drawSpellInfo(const byte *pal, const Graphics::Font *font);
public:
	/**
	 * Details for the spell casting dialog. When _hudSpellCaster is set the side
	 * panels show the damage type, range and level-scaled damage of the spells
	 */
	const Character *_hudSpellCaster;
	Common::Array<int> _hudSpellIds;
	int _hudSpellSelected;
	void drawItemBreakdown(const byte *pal, const Graphics::Font *font);
	void drawItemCompare(const byte *pal, const Graphics::Font *font);
	/**
	 * Draws a 9x9 icon for an element (0 fire, 1 electricity, 2 cold, 3 poison,
	 * 4 energy, 5 magic, 6 physical)
	 */
	void drawElementIcon(const byte *pal, int x, int y, int elem);

	void drawBoostPreview(const byte *pal, const Graphics::Font *font);
public:
	/**
	 * Returns a character's permanent value for a permanent boost give/take mode
	 */
	static int permanentValue(const Character &c, int mode);

	/**
	 * Begin showing a summary of a permanent boost for the whole party. While an event
	 * script that grants a permanent boost runs, the party's values before the boost
	 * are saved so the panels can summarize the change
	 */
	void startBoostPreview(int mode, int value);

	bool _boostActive;
	int _boostMode;
	int _boostValue;
	int _boostBefore[6];

	/**
	 * Character whose inventory is being shown in the items dialog, if any.
	 * When set, the side panels show equipped weapon damage and equipment modifiers
	 */
	const Character *_hudItemCharacter;
	/**
	 * Item currently selected in the items dialog, and its category, so it can be
	 * compared with whatever is equipped in the same slot
	 */
	const XeenItem *_hudItemSelected;
	int _hudItemPage;
	bool _hudTeleportActive;
	int _hudTeleportSel;
	bool _hudJournalActive;
	int _hudJournalSel;
	int _hudJournalTab;
	void drawJournal(const byte *pal, const Graphics::Font *font);
	void drawTeleportList(const byte *pal, const Graphics::Font *font);
	int _hudItemCategory;

	void drawCharacterBreakdown(const byte *pal, const Graphics::Font *font);
	/**
	 * Character currently shown in the character info dialog, if any.
	 * When set, the side panels show a breakdown of base/equipment/temporary values
	 */
	const Character *_hudCharacter;

	Screen(XeenEngine *vm);
	~Screen() override {
	}

	/**
	 * Base method that descendent classes can override for recording affected
	 * dirty areas of the surface
	 */
	void addDirtyRect(const Common::Rect &r) override {
		Graphics::Screen::addDirtyRect(r);
	}

	/**
	 * Copies the game screen to the 16:9 backend surface, and draws
	 * the information panels around it
	 */
	void update() override;

	/**
	 * Load a palette resource into the temporary palette
	 */
	void loadPalette(const Common::Path &name);

	/**
	 * Load a background resource into memory
	 */
	void loadBackground(const Common::Path &name);

	/**
	 * Copy a loaded background into a display page
	 */
	void loadPage(int pageNum);

	void freePages();

	/**
	 * Merge the two pages along a horizontal split point
	 */
	void horizMerge(int xp = 0);

	/**
	 * Merge the two pages along a vertical split point
	 */
	void vertMerge(int yp);

	/**
	 * Fades in the screen
	 */
	void fadeIn(int step = 4);

	/**
	 * Fades out the screen
	 */
	void fadeOut(int step = 4);

	/**
	 * Saves a copy of the current screen into a specified slot
	 */
	void saveBackground(int slot = 1);

	/**
	 * Restores a previously saved screen
	 */
	void restoreBackground(int slot = 1);

	/**
	 * Draws the scroll in the background
	 * @param rollUp		If true, rolls up the scroll. If false, unrolls.
	 * @param fadeInFlag	If true, does an initial fade in
	 * @returns		True if key or mouse pressed
	 */
	bool doScroll(bool rollUp, bool fadeInFlag);
};

} // End of namespace Xeen
} // End of namespace MM

#endif
