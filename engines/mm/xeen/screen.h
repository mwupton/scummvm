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
#include "common/hashmap.h"
#include "common/keyboard.h"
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
// Unified 16:9 layout (backend coordinates). The 3D view is shown at double
// size in the middle, the party on the left, the logo/automap and world
// information on the right, and the action buttons along the bottom
#define HUD_LEFT_W 112
#define HUD_VIEW_X HUD_LEFT_W
#define HUD_VIEW_W 440
#define HUD_VIEW_H 280
#define HUD_RIGHT_X (HUD_VIEW_X + HUD_VIEW_W)
#define HUD_BOTTOM_Y HUD_VIEW_H
// Where the 2x view image goes, and the game area it comes from
#define HUD_VIEW_IMG_X (HUD_VIEW_X + 4)
#define HUD_VIEW_IMG_Y 22
#define HUD_VIEW_SRC Common::Rect(8, 16, 224, 136)
// The bat hanging over the top of the original view, which is shown at its
// original size rather than enlarged with the view
#define BAT_X0 62
#define BAT_X1 168
// Game dialogs are shown at their original size over the view at this offset
#define HUD_DIALOG_X (HUD_VIEW_X + 60)
#define HUD_DIALOG_Y 6
// Extra action buttons in the bottom bar
#define HUD_BUTTONS 6

// Number of text styles used for the information panels
#define TEXT_STYLES 9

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
	Graphics::ManagedSurface _hudMask;
	Graphics::ManagedSurface _frame;
	Graphics::ManagedSurface _comp;
	Graphics::ManagedSurface _baseCache;
	bool _baseCacheValid;
	bool _layoutActive;
	int _classicDepth;
	Common::Array<Common::Rect> _overlays;
	uint32 _hudLastUpdate;
	byte nearestColor(const byte *pal, int r, int g, int b) const;
	void drawHud();
	void composeFrame();
	bool layoutWanted(bool &fullScreen);

	// Palette-mapped art and text styles for the panels
	byte _artPal[PALETTE_SIZE];
	Common::HashMap<uint32, byte> _artColors;
	byte _ts[TEXT_STYLES][4];
	byte _barRed, _barBlue, _barBack, _dark, _gold;
	void refreshArtPalette();
	byte artColor(byte r, byte g, byte b);
	void drawArt(const struct HudArt &art, int x, int y, int sx = 0, int sy = 0, int w = -1, int h = -1);
	void drawStone(const Common::Rect &r);
	void drawJewels(const Common::Rect &r);
	void drawScroll(const Common::Rect &r);
	void cover(const Common::Rect &r);
	int textWidth(const Common::String &s, bool reduced = true) const;
	int drawText(int x, int y, const Common::String &s, int style, bool reduced = true, int maxX = BACKEND_WIDTH);
	void drawTextRight(int right, int y, const Common::String &s, int style, bool reduced = true);
	Common::String fitText(const Common::String &s, int width, bool reduced = true) const;
	void wrapText(const Common::String &s, int width, Common::Array<Common::String> &lines, bool reduced = true) const;
	void drawBar(const Common::Rect &r, int val, int maxVal, byte col);
	void drawViewFrame();

	/**
	 * Draws the animated border pieces at their original size at the edges
	 * of the enlarged view
	 */
	void drawBorderPieces();
	void drawBigMap();
	int _batDepth[BAT_X1 - BAT_X0];
	XSurface _viewOutline;
	bool _batDepthValid;
	void drawPartyPanel();
	void drawInfoPanel();
	void drawBottomBar();
	void infoAreas(Common::Rect &a, Common::Rect &b);
	void drawSpellInfo();
public:
	/**
	 * Details for the spell casting dialog. When _hudSpellCaster is set the side
	 * panels show the damage type, range and level-scaled damage of the spells
	 */
	const Character *_hudSpellCaster;
	Common::Array<int> _hudSpellIds;
	int _hudSpellSelected;
	void drawItemBreakdown();
	void drawItemCompare(const Common::Rect &r);
	void drawAccessoryInfo(const Common::Rect &r);
	void drawMiscInfo(const Common::Rect &r);
	Common::StringArray _spellDescs;
	/**
	 * Draws a 9x9 icon for an element (0 fire, 1 electricity, 2 cold, 3 poison,
	 * 4 energy, 5 magic, 6 physical)
	 */
	void drawElementIcon(int x, int y, int elem);

	void drawBoostPreview();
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
	bool _hudMapActive;
	int _hudJournalSel;
	int _hudJournalTab;
	void drawJournal();
	void drawTeleportList();
	int _hudItemCategory;

	void drawCharacterBreakdown();
	void drawCharacterSheet();

	/**
	 * Clickable areas of panels drawn over the view, and the point of the
	 * original screen that a click there stands for
	 */
	struct HudZone {
		Common::Rect _rect;
		Common::Point _target;
	};
	Common::Array<HudZone> _hudZones;
	void addZone(const Common::Rect &r, int targetX, int targetY);

	/**
	 * Icons of the original character screen
	 */
	SpriteResource _viewIcons;
	bool _viewIconsLoaded;
	void drawViewIcon(int frame, int x, int y);
	/**
	 * Character currently shown in the character info dialog, if any.
	 * When set, the side panels show a breakdown of base/equipment/temporary values
	 */
	const Character *_hudCharacter;

	/**
	 * Set while the character screen is drawn by the 16:9 layout instead of
	 * in its original window, with the selected cell of the keyboard cursor
	 */
	bool _hudCharSheet;
	int _hudCharCursor;

	/**
	 * Converts a backend mouse position to game screen coordinates for the
	 * current layout
	 */
	Common::Point mapMouse(const Common::Point &pt) const;

	/**
	 * Returns true while the 16:9 layout with the enlarged view is shown
	 */
	bool isLayoutActive() const { return _layoutActive; }

	/**
	 * While at least one ClassicDisplay is alive, the original 320x200 screen
	 * is shown centered instead of the 16:9 layout. Used for displays drawn
	 * for the whole original screen, such as the scroll animation and the
	 * party and character creation screens
	 */
	void pushClassic() { ++_classicDepth; }

	/**
	 * While the automap is open, the layout shows it enlarged
	 */
	void setMapActive(bool active) { _hudMapActive = active; }
	void popClassic() { if (_classicDepth > 0) --_classicDepth; }

	/**
	 * If the position is over one of the extra action buttons, returns the key
	 * that the button stands for
	 */
	bool hudButtonAt(const Common::Point &pt, Common::KeyState &key) const;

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

/**
 * Shows the original screen centered for as long as it exists
 */
class ClassicDisplay {
private:
	Screen *_screen;
public:
	ClassicDisplay(Screen *screen) : _screen(screen) { _screen->pushClassic(); }
	~ClassicDisplay() { _screen->popClassic(); }
};

} // End of namespace Xeen
} // End of namespace MM

#endif
