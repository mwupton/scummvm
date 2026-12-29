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
#include "graphics/cursorman.h"
#include "mm/xeen/font.h"
#include "mm/xeen/hires.h"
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
class Window;
struct DrawStruct;
struct MazeMonster;

/**
 * A monster of the 3D view that is drawn with redrawn art instead of the
 * original sprite. Positions are in the original 320x200 screen
 */
struct HiMonsterDraw {
	const MazeMonster *_monster;
	HiMonsterSet *_set;
	int _cx, _feetY;
	int _scale16;
	int _flip;
	int _effect;
	int _frame;
	HiMonsterDraw() : _monster(nullptr), _set(nullptr), _cx(0), _feetY(0), _scale16(16), _flip(0), _effect(0), _frame(0) {}
};

/**
 * Where a monster is in its animations
 */
struct HiMonsterAnim {
	int _lastGame;
	int _kind;
	uint32 _start;
	HiMonsterAnim() : _lastGame(0), _kind(0), _start(0) {}
};

/**
 * A monster that was just killed and plays its death animation
 */
struct HiDyingMonster {
	HiMonsterDraw _draw;
	uint32 _start;
	Common::Point _partyPos;
	int _partyDir;
};

/**
 * A button of the redrawn interface
 */
struct HiArtDraw {
	Common::Rect _foot;			// game pixels that belong to the sprite
	const HiImage *_img;
	int _ix, _iy;				// top-left of the picture, in 4x game pixels
	bool _flip;
	int _fac16;					// size of the picture, 16 = unscaled
	int _res;					// pixels of the picture for each game pixel
	Common::Rect _clip4;		// clip, in 4x game pixels
	Common::Array<uint16> _core;	// pixels that the original sprite changed
	Common::Array<byte> _coreVal;
	Common::Array<byte> _bg;	// what was under the footprint
	bool _btn;					// drawn as a dialog button
	bool _night;				// darkened: outdoor picture at night
	bool _dim;					// natural surface under a cave or dungeon roof: darker and cooler
	bool _pre;					// drawn before the party-death scene began: not part of it
	bool _full;					// opaque picture that covers the whole footprint and hides older draws
	bool _wide;					// footprint is a search area, shrunk when drawing ends
	Common::Rect _artFoot;		// footprint of the picture itself
	HiArtDraw() : _btn(false), _pre(false), _full(false), _night(false), _dim(false), _wide(false), _img(nullptr), _ix(0), _iy(0), _flip(false), _fac16(16), _res(4) {}
};

void drawNineSlice(Graphics::ManagedSurface &dst, const HiImage &img, const Common::Rect &r, int m, int shadowAlpha, const Common::Rect *clip);

struct HiTextCell {
	Common::Rect _r;				// game pixels of the character cell
	Common::Array<byte> _bg;		// what was under it
	Common::Array<uint16> _core;	// pixels the glyph changed (index in the cell)
	Common::Array<byte> _coreVal;
};

/**
 * A run of characters written on one line in one colour, redrawn with the pack font
 */
struct HiTextRun {
	Common::Array<HiTextCell> _cells;
	Common::String _text;
	byte _color;
	bool _reduced;
	int _endX;
	HiTextRun() : _color(0), _reduced(false), _endX(0) {}
};

struct HiButton {
	Common::Rect _rect;		// area that reacts to the mouse
	int _cx, _cy;			// centre, for round buttons
	int _r;					// radius, 0 for wide buttons
	int _kind;				// picture
	Common::KeyCode _key;
	uint16 _ascii;
	byte _flags;
	Common::String _label;
	Common::String _hotkey;
	bool _disabled;
	bool _active;
	HiButton() : _cx(0), _cy(0), _r(0), _kind(0), _key(Common::KEYCODE_INVALID), _ascii(0), _flags(0),
		_disabled(false), _active(false) {}
};

void installAudioHooks();

class Screen : public Graphics::Screen {
private:
	XeenEngine *_vm;
	byte _mainPalette[PALETTE_SIZE];
	byte _tempPalette[PALETTE_SIZE];
	XSurface _pages[2];
	XSurface _savedScreens[10];
	bool _fadeIn;
	bool _inFade;
	int _cineFade;		// 0-256: how bright the palette is, for the movie scenes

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
public:
	Common::Array<Common::Rect> _monRects;	// where original monsters were drawn this frame
	Common::Rect _panelRect;
	int _panelM = 56;
	bool _skinPanel = false;	// windows are drawn on the painted parchment panel
	bool inButtonPlate(int gx, int gy) const;
	bool _partyScreen;	// the party and character creation screens are drawn in the new style
	/**
	 * What the character creation dialog shows, for the redrawn screen
	 */
	struct HiCreate {
		bool _on;
		int _attr[7];
		bool _allowed[10];
		int _sel, _race, _sex, _index, _total, _swap;
		int _diceFrame[3];
		Common::Point _dicePos[3];
		Common::Point _diceSize;
		Character *_char;
		HiCreate() : _on(false), _sel(-1), _race(0), _sex(0), _index(0), _total(0), _swap(-1), _char(nullptr) {
			for (int i = 0; i < 7; ++i) _attr[i] = 0;
			for (int i = 0; i < 10; ++i) _allowed[i] = false;
			for (int i = 0; i < 3; ++i) _diceFrame[i] = 0;
		}
	} _create;
	bool createWanted();
	void renderCreate();
private:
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

	/*---- Redrawn art (1280x720 true colour) ----*/
	bool _hires;
	HiRes _art;
	Graphics::ManagedSurface _out;
	byte _curPal[PALETTE_SIZE];
	uint32 _palArgb[256];
	enum HiMode { HM_CLASSIC, HM_LEGACY, HM_HUD };
	HiMode _hiMode;
	uint32 _hiLastDraw;
	HiMode _hiLastMode;
	// Layout of the redrawn interface, from the pack
	Common::HashMap<Common::String, Common::Rect> _hiLayout;
	Common::StringArray _hiKinds;
	Common::StringArray _hiMini;
	bool _hiLayoutLoaded;
	bool _hiHudOk;
	Common::Array<HiButton> _hiButtons;
	Common::Point _mouse, _hiLastMouse;
	bool _mouseDown, _hiLastDown;
	uint32 _flashUntil[40];
	Common::Point _ovlOrigin;
	int _ovlScale = 3;
	// Repainting of a dialog's background while it is drawn
	bool _skinOn = false;
	bool _menuSeen = false;
	bool nightOutdoors() const;
	bool roofedMap() const;
	bool _artKeep = false;		// pictures are drawn over what is already in the output (menu)
	bool _btnDraw = false;
	int _hiBtnHot = -1;
	bool _hiBtnDown = false;
	Common::Array<Common::Rect> _hiBtns;	// icon buttons of the open dialogs, game pixels
	bool _skinBg[256];
	uint32 _skinMain = 0;
	Common::Rect _skinRect;
	uint32 skinColor(byte idx, int gx, int gy) const;
public:
	void buttonDraw(bool on) { _btnDraw = on; }
private:
	int _monsterScale;
	Common::Array<HiMonsterDraw> _monsterDraws, _prevMonsterDraws;
	Common::HashMap<uint32, HiMonsterAnim> _anims;
	Common::Array<HiDyingMonster> _dying;
	Common::Array<HiArtDraw *> _artDraws;
	HiArtDraw *_artCur;
	Common::HashMap<Common::String, Common::HashMap<int, Common::Point> > _artOffsets;
	Common::HashMap<Common::String, Common::String> _artRedir;
	bool artBegin(const Shared::Xeen::SpriteResource *res, const Shared::Xeen::XSurface &dest, int frame,
		const Common::Point &pos, const Common::Rect &bounds, uint flags, int scale);
	void artEnd();
	void pruneButtons();
	/**
	 * Draws the redrawn portrait of a party member, if the pack has one
	 */
	bool drawFaceArt(const Character &c, int left, int top, int size);
	const HiImage *artFrame(const Common::String &name, int frame, Common::Point &off);
public:
	/** The party-death scene keeps the last new-style screen behind the fire and draws at movie size */
	void deathBegin();
	void deathEnd() { _deathMode = false; _deathBack.free(); }
	/** Loads frames of a sprite's replacement art ahead of time, so that an animation does not stall */
	void artPreload(const Common::String &name, int first, int count) {
		Common::Point off;
		for (int i = first; i < first + count; ++i)
			artFrame(name, i, off);
	}
private:
	void clearArt();
	Common::Array<HiTextRun *> _textRuns;
	bool _txtCur = false;
	HiTextCell _txtCell;
	bool _txtReduced = false;
	void applyText(const Graphics::ManagedSurface &base, const Common::Rect &game, int ox, int oy, int scale);
public:
	/**
	 * Called by the font code around each character it writes, so that text can be
	 * redrawn with the pack font
	 */
	void textBegin(const byte *cell, bool reduced);
	void textEnd(int ch, int advance);
private:
public:
	/**
	 * Draws the redrawn sprites that are still valid over a scaled copy of the game screen.
	 * base is the 8-bit surface that was scaled, game the part of it that was drawn, and
	 * (ox, oy) where its top-left is on the output
	 */
	void applyArt(const Graphics::ManagedSurface &base, const Common::Rect &game, int ox, int oy, int scale);
private:
	void loadHiLayout();
	Common::Rect hiRect(const char *name) const;
	void buildComp();
	void updateHires();
	void renderClassic3x();
	void renderDeathScene();
	bool _deathMode = false;
	uint32 _lowCoverSince = 0;
	Graphics::ManagedSurface _deathBack;
	void renderLegacy();
	void renderHud();
	void hudView(const Common::Rect &view);
	void hudMonsters(const Common::Rect &view, uint32 now);
	void hudCharSheet(const Common::Rect &view);
	void hudJournal(const Common::Rect &view);
	void hudBigMap(const Common::Rect &view);
	void hudSpellInfo(const Common::Rect &view);
	void hudItemInfo(const Common::Rect &view);
	void hiTextDraw(int x, int y, const Common::String &s, int style);
	// While set, the text and icons of the original information panels are drawn
	// in the redrawn style, at 9/5 of their size from _hiTextOrg
	bool _hiText = false;
	Common::Array<byte> _menuBgOrig;	// the original main menu background, while the menu is shown
	bool renderMenuArt();
	Common::Point _hiTextOrg;
	Common::String spellDamageText(const Character &c, int spellId) const;
	bool spellDetails(int spellId, Common::String &type, int &elem, Common::String &range) const;
	void hudTeleport(const Common::Rect &view);
	void hudPanel(const Common::Rect &panel);
	void hudParty();
	void hudInfo();
	void hudEffects();
	void hudButtons();
	void hudOverlays(const Common::Rect &view);
	void setupHudButtons();
	void hudBar(int x, int y, int w, int fillRow, int val, int maxVal, const Common::String &text);
	void hudDot(int cx, int cy, int r, int cr, int cg, int cb);
	void hudElement(int x, int y, int elem);
	void monsterPose(const HiMonsterDraw &d, uint32 now, int &kind, int &frame);
	void drawMonster(const HiMonsterDraw &d, int kind, int frame, const Common::Rect &view, int percent, int lowerPercent);
	Common::Rect monsterRect(const HiMonsterDraw &d, const Common::Rect &view) const;
	bool legacyOverlayActive() const;
	int monsterSize(int scale16) const;
	const HiFont *hf(const char *name) { return _art.font(name); }
	Common::Point hudMouseToGame(const Common::Point &pt) const;
	/*---- Cinematic movie scenes (pack/movies, see MOVIES.md) ----*/
	struct CineLayer {
		Common::String _name;
		int _x, _y, _fps;
		int _mode;				// 0 loop, 1 talk, 2 once
		double _dx, _dy;		// drift, pixels per second
		Common::Array<const HiImage *> _imgs;
		CineLayer() : _x(0), _y(0), _fps(6), _mode(0), _dx(0), _dy(0) {}
	};
	struct CineScene {
		bool _on;
		Common::String _id;
		const HiImage *_bg;
		double _from[4], _to[4];
		double _secs;
		uint32 _t0;
		Common::Array<CineLayer> _layers;
		Common::Array<Common::Rect> _overlays;	// rectangles (game pixels) of the original screen kept on top
		Common::String _subtitle;
		const HiImage *_monImg;			// a redrawn game monster shown in the mirror (ce08)
		double _mir[4];					// where: x, y, w, h in picture pixels
		double _monDx, _monDy;
		bool _oval;					// the monster is clipped to an oval: centre x y, half width, half height
		double _ov[4];
		CineScene() : _on(false), _oval(false), _bg(nullptr), _secs(0), _t0(0), _monImg(nullptr), _monDx(0), _monDy(0) {
			for (int i = 0; i < 4; ++i) { _from[i] = _to[i] = 0; _mir[i] = 0; _ov[i] = 0; }
		}
	} _cine;
	Common::StringArray _cineLines;
	bool _cineLinesLoaded;
	void renderCine();
public:
	/**
	 * Shows the redrawn movie scene with the given id (such as "dk01") over the whole
	 * window, instead of the original picture. Returns false if the scene has no files,
	 * in which case the original movie is shown. A scene stays until the next call
	 * or cineEnd
	 */
	bool cineShow(const Common::String &id);
	void cineEnd();
	/**
	 * Shows a frame of a redrawn game monster inside the active scene's mirror rectangle
	 * (a "mirror id x y w h" line in scenes.txt). kind 0 idle, 1 attack. dx, dy move it, in game pixels
	 */
	bool cineMonster(int picture, int monsterId, int kind, int frame, int dx, int dy);
	bool cineActive() const { return _cine._on; }
	/**
	 * The subtitle text to draw over the scene ("" for none)
	 */
	void cineSubtitle(const Common::String &text) { _cine._subtitle = text; }

	/**
	 * Returns true when the game is shown in the 1280x720 true colour mode
	 */
	bool isHires() const { return _hires; }
	HiRes &hiArt() { return _art; }
	const HiImage *cursorArt(Common::Point &off) { return artFrame("mouse.icn", 0, off); }

	/**
	 * Returns true if the redrawn art is wanted by the settings
	 */
	static bool hiresWanted();

	/**
	 * Sets the 8-bit game palette (and tracks it, since the backend can't be
	 * asked for it when it is a true colour one)
	 */
	void setGamePalette(const byte *pal, int start, int count);
	void grabGamePalette(byte *pal) const;

	/**
	 * Mouse position and button, for button highlights
	 */
	void setMouse(const Common::Point &pt, int button);

	/**
	 * A key was pressed: the matching button of the interface shows it
	 */
	void noteKey(const Common::KeyState &key);

	/**
	 * Called around the drawing of the 3D view
	 */
	void beginMonsters();
	void endMonsters();

	/**
	 * Called for each monster in the draw list. If the monster is drawn with the
	 * redrawn art, returns true and the original sprite must not be drawn
	 */
	bool recordMonster(Window &win, const DrawStruct &item, const Common::Point &pt);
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
	Graphics::ManagedSurface _viewCache;	// the last view without a window over it
	bool _viewCacheOk;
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
	Common::Array<HudZone> _hiZones;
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
	bool _hudSubDialog = false;	///< a window (such as the awards list) is open over the character sheet
	int _hudCharCursor;

	/**
	 * Converts a backend mouse position to game screen coordinates for the
	 * current layout
	 */
	Common::Point mapMouse(const Common::Point &pt) const;
	Common::Point mapMouseLegacy(const Common::Point &pt) const;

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
	bool isMapActive() const { return _hudMapActive; }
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
	bool _hidPointer;
public:
	ClassicDisplay(Screen *screen, bool hidePointer = false) : _screen(screen), _hidPointer(false) {
		_screen->pushClassic();
		if (hidePointer && CursorMan.isVisible()) {
			CursorMan.showMouse(false);
			_hidPointer = true;
		}
	}
	~ClassicDisplay() {
		_screen->popClassic();
		if (_hidPointer)
			CursorMan.showMouse(true);
	}
};

/**
 * Hides the mouse pointer for as long as it exists (movies)
 */
class PointerHidden {
private:
	bool _hid;
public:
	PointerHidden() : _hid(CursorMan.isVisible()) {
		if (_hid)
			CursorMan.showMouse(false);
	}
	~PointerHidden() {
		if (_hid)
			CursorMan.showMouse(true);
	}
};

} // End of namespace Xeen
} // End of namespace MM

#endif
