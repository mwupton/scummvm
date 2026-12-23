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

// The true colour 1280x720 display: composes the game screen, the redrawn
// monsters and the redrawn interface from the art pack

#include "common/config-manager.h"
#include "common/system.h"
#include "common/tokenizer.h"
#include "mm/xeen/screen.h"
#include "mm/xeen/resources.h"
#include "mm/xeen/window.h"
#include "mm/xeen/xeen.h"
#include "mm/xeen/spells.h"
#include "mm/xeen/locations.h"

namespace MM {
namespace Xeen {

namespace {

const int FACE_X[6] = { 10, 45, 81, 117, 153, 189 };
const int FACE_Y = 150;

// Source of the logo in the original screen, which a click on the logo area stands for
const Common::Rect LOGO_SRC_AREA(233, 4, 315, 70);

// Kinds of round buttons, as in the pack's layout.txt
enum { K_CAST, K_BASH, K_SHOOT, K_REST, K_MAP, K_TIME, K_BOOK, K_X, K_HELP, K_FIGHT, K_BLOCK, K_RUN,
	K_USE, K_QUICK, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_TURN_L, K_TURN_R };

struct RoundDef {
	const char *_slot;
	int _kind;
	Common::KeyCode _key;
	uint16 _ascii;
	const char *_label;
};

const RoundDef STANDARD_BUTTONS[] = {
	{ "act0", K_CAST, Common::KEYCODE_c, 'c', "Cast" },
	{ "act1", K_BASH, Common::KEYCODE_b, 'b', "Bash" },
	{ "act2", K_SHOOT, Common::KEYCODE_f, 'f', "Shoot" },
	{ "act3", K_REST, Common::KEYCODE_r, 'r', "Rest" },
	{ "act4", K_X, Common::KEYCODE_p, 'p', "Dismiss" },
	{ "act5", K_MAP, Common::KEYCODE_m, 'm', "Map" },
	{ "act6", K_TIME, Common::KEYCODE_v, 'v', "Quests" },
	{ "act7", K_BOOK, Common::KEYCODE_i, 'i', "Info" },
	{ "act8", K_HELP, Common::KEYCODE_h, 'h', "Help" }
};

const RoundDef COMBAT_BUTTONS[] = {
	{ "act0", K_FIGHT, Common::KEYCODE_a, 'a', "Attack" },
	{ "act1", K_CAST, Common::KEYCODE_c, 'c', "Cast" },
	{ "act2", K_BLOCK, Common::KEYCODE_b, 'b', "Block" },
	{ "act3", K_QUICK, Common::KEYCODE_f, 'f', "Quick" },
	{ "act4", K_RUN, Common::KEYCODE_r, 'r', "Run" },
	{ "act5", K_USE, Common::KEYCODE_u, 'u', "Use" },
	{ "act6", K_TIME, Common::KEYCODE_o, 'o', "Options" },
	{ "act7", K_BOOK, Common::KEYCODE_i, 'i', "Info" }
};

const RoundDef MOVE_BUTTONS[] = {
	{ "b_up", K_UP, Common::KEYCODE_w, 'w', nullptr },
	{ "b_down", K_DOWN, Common::KEYCODE_s, 's', nullptr },
	{ "b_left", K_LEFT, Common::KEYCODE_a, 'a', nullptr },
	{ "b_right", K_RIGHT, Common::KEYCODE_d, 'd', nullptr },
	{ "b_turn_l", K_TURN_L, Common::KEYCODE_q, 'q', nullptr },
	{ "b_turn_r", K_TURN_R, Common::KEYCODE_e, 'e', nullptr }
};

struct WideDef {
	const char *_label;
	const char *_hotkey;
	Common::KeyCode _key;
	uint16 _ascii;
	byte _flags;
};

const WideDef WIDE_BUTTONS[6] = {
	{ "Record", "Shift+Z", Common::KEYCODE_z, 'Z', Common::KBD_SHIFT },
	{ "Cast", "Z", Common::KEYCODE_z, 'z', 0 },
	{ "Journal", "J", Common::KEYCODE_j, 'j', 0 },
	{ "Save", "F7", Common::KEYCODE_F7, 0, 0 },
	{ "Load", "F8", Common::KEYCODE_F8, 0, 0 },
	{ "Teleport", "T", Common::KEYCODE_t, 't', 0 }
};

const int GOLD_R = 255, GOLD_G = 226, GOLD_B = 140;
const int TXT_R = 238, TXT_G = 226, TXT_B = 200;
const int DIM_R = 160, DIM_G = 160, DIM_B = 175;

// SCALE_TABLE of the sprite drawer: the share of lines and columns kept at each scale
int scaleSixteenths(int scale) {
	static const uint16 TABLE[16] = {
		0xFFFF, 0xFFEF, 0xEFEF, 0xEFEE, 0xEEEE, 0xEEAE, 0xAEAE, 0xAEAA,
		0xAAAA, 0xAA8A, 0x8A8A, 0x8A88, 0x8888, 0x8880, 0x8080, 0x8000
	};
	uint16 v = TABLE[scale & 15];
	int n = 0;
	for (; v; v >>= 1)
		n += v & 1;
	return n;
}

inline uint32 monsterKey(const MazeMonster *m) {
	return (uint32)((uintptr)m >> 3);
}

} // End of anonymous namespace

/*------------------------------------------------------------------------*/

void Screen::loadHiLayout() {
	if (_hiLayoutLoaded)
		return;
	_hiLayoutLoaded = true;
	_hiHudOk = false;
	if (!_art.hasPack()) {
		warning("Xeen redrawn art: OFF, no art pack found (looked next to the game files for redraw/pack, pack and redraw, and in xeen_art_path)");
		return;
	}

	Common::StringArray lines;
	if (!_art.readLines("ui/layout.txt", lines)) {
		warning("Xeen redrawn art: new interface OFF, cannot read ui/layout.txt in %s", _art.rootPath().c_str());
		return;
	}
	for (const Common::String &line : lines) {
		if (line.empty() || line[0] == '#')
			continue;
		Common::StringTokenizer tok(line, " ");
		Common::StringArray parts;
		while (!tok.empty())
			parts.push_back(tok.nextToken());
		if (parts[0] == "kinds") {
			_hiKinds.clear();
			for (uint i = 1; i < parts.size(); ++i)
				_hiKinds.push_back(parts[i]);
		} else if (parts[0] == "mini") {
			_hiMini.clear();
			for (uint i = 1; i < parts.size(); ++i)
				_hiMini.push_back(parts[i]);
		} else if (parts.size() >= 5) {
			int a = atoi(parts[1].c_str()), b = atoi(parts[2].c_str());
			int c = atoi(parts[3].c_str()), d = atoi(parts[4].c_str());
			if (parts[0].hasPrefix("act") || parts[0].hasPrefix("b_"))
				_hiLayout[parts[0]] = Common::Rect(a, b, a + c, b + 1);	// centre and radius
			else
				_hiLayout[parts[0]] = Common::Rect(a, b, a + c, b + d);
		}
	}

	_hiHudOk = true;
	static const char *const NEEDED_KEYS[] = { "view", "party0", "info" };
	for (const char *k : NEEDED_KEYS)
		if (!_hiLayout.contains(k)) {
			warning("Xeen redrawn art: new interface OFF, ui/layout.txt has no '%s' entry", k);
			_hiHudOk = false;
		}
	static const char *const NEEDED_IMAGES[] = { "ui/hud_bg.png", "ui/buttons.png", "ui/wide.png" };
	for (const char *f : NEEDED_IMAGES)
		if (!_art.image(f)) {
			warning("Xeen redrawn art: new interface OFF, cannot load %s", f);
			_hiHudOk = false;
		}
	static const char *const NEEDED_FONTS[] = { "b13", "r11", "b15", "b11" };
	for (const char *f : NEEDED_FONTS)
		if (!_art.font(f)) {
			warning("Xeen redrawn art: new interface OFF, cannot load font %s (ui/fonts.txt, ui/font_%s.png)", f, f);
			_hiHudOk = false;
		}
	if (_hiHudOk)
		warning("Xeen redrawn art: ON, pack %s", _art.rootPath().c_str());
}

Common::Rect Screen::hiRect(const char *name) const {
	if (_hiLayout.contains(name))
		return _hiLayout[name];
	return Common::Rect();
}

bool Screen::legacyOverlayActive() const {
	return _boostActive
		|| (_hudCharacter && !(_hudCharSheet && _hiHudOk));
}

void Screen::setMouse(const Common::Point &pt, int button) {
	_mouse = pt;
	if (button >= 0)
		_mouseDown = button != 0;
}

void Screen::noteKey(const Common::KeyState &key) {
	if (!_hires)
		return;
	const uint32 now = g_system->getMillis();
	const byte mask = Common::KBD_SHIFT | Common::KBD_CTRL;
	for (uint i = 0; i < _hiButtons.size() && i < 40; ++i) {
		const HiButton &b = _hiButtons[i];
		if (b._key == key.keycode && (b._flags & mask) == (key.flags & mask))
			_flashUntil[i] = now + 250;
	}
}

/*------------------------------------------------------------------------*/

void Screen::updateHires() {
	_dirtyRects.merge();
	if (_cine._on) {
		const uint32 t = g_system->getMillis();
		if (t - _hiLastDraw >= 25 || t < _hiLastDraw) {
			_hiLastDraw = t;
			_hiMode = HM_CLASSIC;
			_hiLastMode = HM_CLASSIC;
			renderCine();
			g_system->copyRectToScreen(_out.getPixels(), _out.pitch, 0, 0, HI_WIDTH, HI_HEIGHT);
			updateScreen();
		}
		_dirtyRects.clear();
		return;
	}
	bool fullScreen;
	const bool wanted = layoutWanted(fullScreen);
	const uint32 now = g_system->getMillis();

	HiMode mode = HM_CLASSIC;
	if (wanted) {
		loadHiLayout();
		mode = (_hiHudOk && !legacyOverlayActive()) ? HM_HUD : HM_LEGACY;
		if (mode == HM_HUD && !_hudSpellCaster && !_hudItemCharacter && _vm->_mode == MODE_COMBAT) {
			// The list of monsters of the original combat screen sits in the right
			// hand panel: the redrawn interface has its own target panel instead
			for (int i = (int)_overlays.size() - 1; i >= 0; --i) {
				if (_overlays[i].left >= 220)
					_overlays.remove_at(i);
			}
		}
	}
	if (mode != HM_CLASSIC)
		_menuBgOrig.clear();
	const bool changed = mode != _hiMode || mode != _hiLastMode;
	_hiMode = mode;

	if (mode != HM_CLASSIC && !changed && now >= _hiLastDraw) {
		// Only compose again when something shows a change: the game screen, the
		// mouse, an animation, or after a while (the clock and so on)
		bool animated = _create._on || !_monsterDraws.empty() || !_dying.empty() || !_dirtyRects.empty()
			|| _mouse != _hiLastMouse || _mouseDown != _hiLastDown;
		for (int i = 0; i < 40 && !animated; ++i)
			animated = now < _flashUntil[i];
		const uint32 wait = animated ? 33 : 250;
		if (now - _hiLastDraw < wait) {
			_dirtyRects.clear();
			return;
		}
	}
	_hiLastMouse = _mouse;
	_hiLastDown = _mouseDown;
	_hiLastDraw = now;
	_hiLastMode = mode;

	// Palette lookup of the current game screen
	for (int i = 0; i < 256; ++i)
		_palArgb[i] = 0xFF000000 | (_curPal[i * 3] << 16) | (_curPal[i * 3 + 1] << 8) | _curPal[i * 3 + 2];

	switch (mode) {
	case HM_CLASSIC:
		if (_layoutActive)
			_hudLastUpdate = 0;
		_layoutActive = false;
		if (_menuSeen && _classicDepth == 0 && _vm->_mode != MODE_STARTUP && _vm->_gameMode != GMODE_MENU
				&& _vm->_gameMode != GMODE_STARTUP) {
			// The game has just started: the original stone frame must not show
			// before the new interface is ready
			_out.fillRect(Common::Rect(0, 0, HI_WIDTH, HI_HEIGHT), 0xFF000000);
			g_system->copyRectToScreen(_out.getPixels(), _out.pitch, 0, 0, HI_WIDTH, HI_HEIGHT);
			updateScreen();
			_dirtyRects.clear();
			return;
		}
		renderClassic3x();
		break;
	case HM_LEGACY:
		renderLegacy();
		break;
	default:
		_layoutActive = true;
		_hudLastUpdate = 0;
		if (_create._on)
			renderCreate();
		else
			renderHud();
		break;
	}

	g_system->copyRectToScreen(_out.getPixels(), _out.pitch, 0, 0, HI_WIDTH, HI_HEIGHT);
	updateScreen();
	_dirtyRects.clear();
}

bool Screen::renderMenuArt() {
	if (_menuBgOrig.empty())
		return false;
	const HiImage *menuBg = _art.image("screens/menu_background.png");
	const HiImage *title = _art.image("screens/title_world_of_xeen.png");
	if (!menuBg)
		return false;

	// Pixels that the menu drew over the original background
	int changed = 0;
	for (int y = 0; y < SCREEN_HEIGHT; ++y) {
		const byte *src = (const byte *)getBasePtr(0, y);
		const byte *org = &_menuBgOrig[y * SCREEN_WIDTH];
		for (int x = 0; x < SCREEN_WIDTH; ++x)
			changed += src[x] != org[x];
	}
	const bool menu = changed > 4000;
	const HiImage *art = (menu || !title) ? menuBg : title;

	// The 1280x800 picture, fitted to the height of the output
	_out.fillRect(Common::Rect(0, 0, HI_WIDTH, HI_HEIGHT), 0xFF000000);
	const int w = HI_HEIGHT * 16 / 10, x0 = (HI_WIDTH - w) / 2;
	HiDrawParams p;
	HiRes::drawScaled(_out, *art, x0, 0, w, p, Common::Rect(0, 0, HI_WIDTH, HI_HEIGHT));

	if (menu) {
		// The menu's own pixels, at the size and place the mouse expects
		const int cx = (HI_WIDTH - SCREEN_WIDTH * 3) / 2, cy = (HI_HEIGHT - SCREEN_HEIGHT * 3) / 2;
		for (int y = 24; y < SCREEN_HEIGHT; ++y) {
			const byte *src = (const byte *)getBasePtr(0, y);
			const byte *org = &_menuBgOrig[y * SCREEN_WIDTH];
			for (int x = 40; x < 280; ++x) {
				if (src[x] == org[x])
					continue;
				const uint32 c = _palArgb[src[x]];
				for (int sy = 0; sy < 3; ++sy) {
					uint32 *d = (uint32 *)_out.getBasePtr(cx + x * 3, cy + y * 3 + sy);
					d[0] = d[1] = d[2] = c;
				}
			}
		}
		// Redrawn button pictures go over the new background
		_artKeep = true;
		applyArt(*this, Common::Rect(40, 24, 280, SCREEN_HEIGHT), cx + 40 * 3, cy + 24 * 3, 3);
		_artKeep = false;
	}
	return true;
}

void Screen::deathBegin() {
	_deathBack.copyFrom(_out);
	_deathMode = _deathBack.w == HI_WIDTH && _deathBack.h == HI_HEIGHT;
	for (uint i = 0; i < _artDraws.size(); ++i)
		_artDraws[i]->_pre = true;
}

void Screen::renderDeathScene() {
	// The scene is drawn at 4x in a 1280x800 picture and shrunk to 3.6x (full height), over the screen that was showing
	Graphics::ManagedSurface real;
	real.copyFrom(_deathBack);
	Graphics::ManagedSurface tmp;
	tmp.create(HI_WIDTH, 800, _out.format);
	const int wx0 = (HI_WIDTH - 1152) / 2;
	for (int y = 0; y < 800; ++y) {
		const uint32 *src = (const uint32 *)_deathBack.getBasePtr(0, y * 9 / 10);
		uint32 *dst = (uint32 *)tmp.getBasePtr(0, y);
		for (int x = 0; x < HI_WIDTH; ++x)
			dst[x] = src[wx0 + x * 9 / 10];
	}
	Graphics::ManagedSurface keep;
	keep.copyFrom(_out);
	_out.free();
	_out.copyFrom(tmp);
	const bool oldKeep = _artKeep;
	_artKeep = true;
	applyArt(*this, Common::Rect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT), 0, 0, 4);
	_artKeep = oldKeep;
	for (int y = 0; y < HI_HEIGHT; ++y) {
		const int sy = y * 10 / 9, sy1 = MIN(sy + 1, 799);
		const uint32 *r0 = (const uint32 *)_out.getBasePtr(0, sy), *r1 = (const uint32 *)_out.getBasePtr(0, sy1);
		uint32 *dst = (uint32 *)real.getBasePtr(wx0, y);
		for (int x = 0; x < 1152; ++x) {
			const int sx = x * 10 / 9, sx1 = MIN(sx + 1, HI_WIDTH - 1);
			const uint32 p[4] = { r0[sx], r0[sx1], r1[sx], r1[sx1] };
			uint32 c = 0xFF000000;
			for (int sh = 0; sh <= 16; sh += 8)
				c |= (((p[0] >> sh & 0xFF) + (p[1] >> sh & 0xFF) + (p[2] >> sh & 0xFF) + (p[3] >> sh & 0xFF)) / 4) << sh;
			dst[x] = c;
		}
	}
	_out.free();
	_out.copyFrom(real);
}

void Screen::renderClassic3x() {
	if (_deathMode) {
		renderDeathScene();
		return;
	}
	if (renderMenuArt())
		return;
	_out.fillRect(Common::Rect(0, 0, HI_WIDTH, HI_HEIGHT), 0xFF000000);
	const int x0 = (HI_WIDTH - SCREEN_WIDTH * 3) / 2, y0 = (HI_HEIGHT - SCREEN_HEIGHT * 3) / 2;
	for (int y = 0; y < SCREEN_HEIGHT; ++y) {
		const byte *src = (const byte *)getBasePtr(0, y);
		uint32 *d0 = (uint32 *)_out.getBasePtr(x0, y0 + y * 3);
		for (int x = 0; x < SCREEN_WIDTH; ++x) {
			const uint32 c = _palArgb[src[x]];
			d0[x * 3] = d0[x * 3 + 1] = d0[x * 3 + 2] = c;
		}
		uint32 *d1 = (uint32 *)_out.getBasePtr(x0, y0 + y * 3 + 1);
		uint32 *d2 = (uint32 *)_out.getBasePtr(x0, y0 + y * 3 + 2);
		memcpy(d1, d0, SCREEN_WIDTH * 3 * 4);
		memcpy(d2, d0, SCREEN_WIDTH * 3 * 4);
	}
	applyArt(*this, Common::Rect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT), x0, y0, 3);
}

void Screen::renderLegacy() {
	const uint32 now = g_system->getMillis();
	if (!_layoutActive || now - _hudLastUpdate >= 100 || now < _hudLastUpdate) {
		_hudLastUpdate = now;
		_layoutActive = true;
		drawHud();
	}
	composeFrame();

	// The 640x360 interface at double size
	for (int y = 0; y < BACKEND_HEIGHT; ++y) {
		const byte *src = (const byte *)_frame.getBasePtr(0, y);
		uint32 *d0 = (uint32 *)_out.getBasePtr(0, y * 2);
		for (int x = 0; x < BACKEND_WIDTH; ++x)
			d0[x * 2] = d0[x * 2 + 1] = _palArgb[src[x]];
		memcpy(_out.getBasePtr(0, y * 2 + 1), d0, HI_WIDTH * 4);
	}
}

/*------------------------------------------------------------------------*/

int Screen::monsterSize(int scale16) const {
	return _monsterScale * 720 / 100 * scale16 / 16;
}

void Screen::beginMonsters() {
	if (!_hires)
		return;
	_prevMonsterDraws = _monsterDraws;
	_monsterDraws.clear();
}

void Screen::endMonsters() {
	if (!_hires)
		return;
	const uint32 now = g_system->getMillis();
	for (const HiMonsterDraw &prev : _prevMonsterDraws) {
		if (!prev._monster || prev._monster->_hp > 0)
			continue;
		bool still = false;
		for (const HiMonsterDraw &d : _monsterDraws)
			still |= d._monster == prev._monster;
		for (const HiDyingMonster &dy : _dying)
			still |= dy._draw._monster == prev._monster;
		if (still || !prev._set || prev._set->_count[HiMonsterSet::DEATH] == 0)
			continue;

		HiDyingMonster dying;
		dying._draw = prev;
		dying._start = now;
		dying._partyPos = _vm->_party->_mazePosition;
		dying._partyDir = (int)_vm->_party->_mazeDirection;
		_dying.push_back(dying);
	}
	_prevMonsterDraws.clear();
}

bool Screen::recordMonster(Window &win, const DrawStruct &item, const Common::Point &pt) {
	if (!_hires || !item._monster || !item._monster->_monsterData || !_art.hasPack())
		return false;
	// Without the redrawn interface the original screen is shown as it was
	const MazeMonster &m = *item._monster;
	const MonsterStruct &md = *m._monsterData;
	const int cc = (m._spriteId == 91 && _vm->getGameID() == GType_WorldOfXeen) ? 0 : _vm->_map->sideMonsters();
	HiMonsterSet *set = _art.monsterSet(cc, md._imageNumber, m._spriteId);
	if (!set)
		return false;

	// Where the original sprite stands: the first idle frame at the same place
	// and scale gives a position that doesn't jump between animation frames
	Common::Rect box;
	SpriteResource *sprites = m._sprites ? m._sprites : item._sprites;
	if (!sprites || !sprites->measure(0, pt, item._flags, item._scale, box)) {
		if (!item._sprites || !item._sprites->measure(item._frame, pt, item._flags, item._scale, box))
			return true;
	}

	HiMonsterDraw d;
	d._monster = &m;
	d._set = set;
	d._cx = (box.left + box.right) / 2;
	d._feetY = box.bottom;
	d._scale16 = scaleSixteenths(item._scale);
	d._flip = (item._flags & SPRFLAG_HORIZ_FLIPPED) ? 1 : 0;
	d._effect = m._effect2 ? ((item._flags & SPRFLAG_MODE_MASK) >> 8) | ((m._effect3 & 7) << 4) : 0;
	d._frame = item._frame;
	_monsterDraws.push_back(d);
	return true;
}

void Screen::monsterPose(const HiMonsterDraw &d, uint32 now, int &kind, int &frame) {
	HiMonsterAnim &st = _anims[monsterKey(d._monster)];
	const int g = d._monster->_frame;
	const HiMonsterSet &set = *d._set;

	if (g != st._lastGame) {
		if (g >= 8 && g <= 10 && (st._lastGame < 8 || st._lastGame == 11)) {
			st._kind = HiMonsterSet::ATTACK;
			st._start = now;
		} else if (g == 11) {
			st._kind = HiMonsterSet::HIT;
			st._start = now;
		}
		st._lastGame = g;
	}

	kind = HiMonsterSet::IDLE;
	frame = 0;
	if (st._kind == HiMonsterSet::ATTACK || st._kind == HiMonsterSet::HIT) {
		const int n = set._count[st._kind];
		const int idx = n ? (int)((now - st._start) / 70) : 0;
		if (n && idx < n) {
			kind = st._kind;
			frame = idx;
			return;
		}
		if (n && st._kind == HiMonsterSet::HIT && g == 11) {
			// Stays hurt while the game still shows the hit
			kind = st._kind;
			frame = n - 1;
			return;
		}
		st._kind = HiMonsterSet::IDLE;
	}

	const int n = MAX(set._count[HiMonsterSet::IDLE], 1);
	const uint32 phase = (monsterKey(d._monster) * 37) % 1000;
	frame = ((now + phase) / 90) % n;
}

Common::Rect Screen::monsterRect(const HiMonsterDraw &d, const Common::Rect &view) const {
	const int size = monsterSize(d._scale16);
	const int cx = view.left + (d._cx - HUD_VIEW_SRC.left) * 4;
	const int feet = MIN(view.top + (d._feetY - HUD_VIEW_SRC.top) * 4, view.bottom - 12);
	return Common::Rect(cx - size * 3 / 10, feet - size * 680 / 720 + size / 8, cx + size * 3 / 10, feet);
}

void Screen::drawMonster(const HiMonsterDraw &d, int kind, int frame, const Common::Rect &view, int percent, int lowerPercent) {
	const HiImage *img = _art.monsterFrame(d._set, kind, frame);
	if (!img)
		return;
	const int size = monsterSize(d._scale16) * percent / 100;
	if (size < 4)
		return;
	const int cx = view.left + (d._cx - HUD_VIEW_SRC.left) * 4;
	const int feet = MIN(view.top + (d._feetY - HUD_VIEW_SRC.top) * 4, view.bottom - 12) + size * lowerPercent / 100;
	const int left = cx - size / 2;
	const int top = feet - size * 680 / 720;

	HiDrawParams p;
	p._flip = d._flip != 0;

	// Indoors the light is warm
	if (!_vm->_map->_isOutdoors) {
		p._mulG = 224;
		p._mulB = 190;
	}
	// Night outdoors
	if (nightOutdoors()) {
		p._mulR = 97;
		p._mulG = 115;
		p._mulB = 174;
	}

	// Farther monsters fade towards the colour of their surroundings
	p._haze = (16 - d._scale16) * 8;
	if (p._haze) {
		int sr = 0, sg = 0, sb = 0, n = 0;
		const int px[6] = { left + size / 4, left + size * 3 / 4, cx, left + size / 4, left + size * 3 / 4, cx };
		const int py[6] = { feet - 2, feet - 2, feet + 6, feet - size / 2, feet - size / 2, feet - size * 3 / 4 };
		for (int i = 0; i < 6; ++i) {
			if (!view.contains(px[i], py[i]))
				continue;
			const uint32 c = *(const uint32 *)_out.getBasePtr(px[i], py[i]);
			sr += (c >> 16) & 255;
			sg += (c >> 8) & 255;
			sb += c & 255;
			++n;
		}
		if (n) {
			p._fogR = sr / n;
			p._fogG = sg / n;
			p._fogB = sb / n;
		} else {
			p._haze = 0;
		}
	}

	// The original effects: flashing, ghostly (see-through) and so on
	if (d._effect) {
		const int mode = d._effect & 15, level = (d._effect >> 4) & 7;
		switch (mode) {
		case 1:
		case 6:
			p._add = 30 + level * 12;
			break;
		case 3:
		case 4:
		case 5:
			p._alpha = 120 + level * 20;
			break;
		default:
			break;
		}
	}

	HiRes::drawScaled(_out, *img, left, top, size, p, view);
}

void Screen::hudMonsters(const Common::Rect &view, uint32 now) {
	// Inside a shop, bank or temple the last 3D view is only a leftover
	if (_vm->_locations->isActive())
		return;

	// Monsters that are dying first: they lie on the floor
	for (int i = (int)_dying.size() - 1; i >= 0; --i) {
		HiDyingMonster &dy = _dying[i];
		const int n = dy._draw._set->_count[HiMonsterSet::DEATH];
		const int idx = (int)((now - dy._start) / 80);
		if (idx >= n || dy._partyPos != _vm->_party->_mazePosition || dy._partyDir != (int)_vm->_party->_mazeDirection) {
			_dying.remove_at(i);
			continue;
		}
		drawMonster(dy._draw, HiMonsterSet::DEATH, idx, view, 100, 0);
	}

	// Three monsters on the nearest square are drawn smaller, the one in the middle
	// a little lower and in front, so that they don't hide each other
	Combat &combat = *_vm->_combat;
	const MazeMonster *base = _vm->_map->_mobData._monsters.empty() ? nullptr : &_vm->_map->_mobData._monsters[0];
	Common::Array<int> front;
	for (uint i = 0; i < _monsterDraws.size() && base; ++i) {
		const int idx = (int)(_monsterDraws[i]._monster - base);
		for (int k = 0; k < 3; ++k) {
			if (combat._attackMonsters[k] == idx)
				front.push_back(i);
		}
	}
	int middle = -1;
	if (front.size() == 3) {
		middle = front[0];
		for (int i : front) {
			if (_monsterDraws[i]._cx > _monsterDraws[middle]._cx)
				middle = i;
		}
		// The one between the other two
		int lo = front[0], hi = front[0];
		for (int i : front) {
			if (_monsterDraws[i]._cx < _monsterDraws[lo]._cx)
				lo = i;
			if (_monsterDraws[i]._cx > _monsterDraws[hi]._cx)
				hi = i;
		}
		for (int i : front) {
			if (i != lo && i != hi)
				middle = i;
		}
	}

	for (int pass = 0; pass < 2; ++pass) {
		for (uint i = 0; i < _monsterDraws.size(); ++i) {
			const bool isMiddle = (int)i == middle;
			if (isMiddle != (pass == 1))
				continue;
			const HiMonsterDraw &d = _monsterDraws[i];
			int kind, frame;
			monsterPose(d, now, kind, frame);
			bool inFront = false;
			for (int f : front)
				inFront |= f == (int)i;
			const bool crowded = middle >= 0 && inFront;
			drawMonster(d, kind, frame, view, crowded ? 76 : 100, isMiddle ? 4 : 0);
		}
	}
}

/*------------------------------------------------------------------------*/

void Screen::hudView(const Common::Rect &view) {
	const Common::Rect src = HUD_VIEW_SRC;
	const int w = src.width();
	uint32 row[256];
	// Pictures without new art are dimmed at night like the rest of the scenery
	uint32 pal[256];
	const bool night = nightOutdoors();
	for (int i = 0; i < 256; ++i) {
		const uint32 c = _palArgb[i];
		pal[i] = night ? (0xFF000000 | ((((c >> 16) & 0xFF) * 97 >> 8) << 16) | ((((c >> 8) & 0xFF) * 115 >> 8) << 8) | (((c & 0xFF) * 174) >> 8)) : c;
	}
	// While the redrawn pictures of a new view are still loading, the original pixels must not show:
	// keep the view dark (for a few seconds at most, in case a view has no redrawn art at all)
	{
		int covered = 0;
		for (uint i = 0; i < _artDraws.size(); ++i) {
			const Common::Rect r = _artDraws[i]->_foot.findIntersectingRect(src);
			if (!r.isEmpty())
				covered += r.width() * r.height();
		}
		const uint32 nowMs = g_system->getMillis();
		if (covered * 4 >= src.width() * src.height()) {
			_lowCoverSince = 0;
		} else {
			if (!_lowCoverSince)
				_lowCoverSince = nowMs;
			if (nowMs - _lowCoverSince < 8000) {
				HiRes::fillRect(_out, view, 0, 0, 0);
				return;
			}
		}
	}
	for (int y = 0; y < view.height(); ++y) {
		const byte *s = (const byte *)_comp.getBasePtr(src.left, src.top + y / 4);
		if (y % 4 == 0) {
			for (int x = 0; x < w; ++x)
				row[x] = pal[s[x]];
		}
		uint32 *d = (uint32 *)_out.getBasePtr(view.left, view.top + y);
		if (y % 4 == 0) {
			for (int x = 0; x < w; ++x)
				d[x * 4] = d[x * 4 + 1] = d[x * 4 + 2] = d[x * 4 + 3] = row[x];
		} else {
			memcpy(d, _out.getBasePtr(view.left, view.top + (y & ~3)), w * 4 * 4);
		}
	}
	applyArt(_comp, src, view.left, view.top, 4);
	// The frame's corner jewels sit in the bottom rows of the original view: continue the picture over them
	for (int side = 0; side < 2; ++side) {
		const int x0 = side ? view.right - 6 * 4 : view.left;
		for (int y = view.bottom - 12; y < view.bottom; ++y) {
			uint32 *d = (uint32 *)_out.getBasePtr(x0, y);
			const uint32 *u = (const uint32 *)_out.getBasePtr(x0, view.bottom - 13);
			memcpy(d, u, 6 * 4 * 4);
		}
	}
}

// A picture drawn in nine parts: corners 1:1, edges and middle stretched. Premultiplied over what is there,
// or as a black silhouette with the given alpha (shadow)
void drawNineSlice(Graphics::ManagedSurface &dst, const HiImage &img, const Common::Rect &r, int m, int shadowAlpha, const Common::Rect *clip) {
	const HiImage::Level &lv = img._lv[0];
	const int w = r.width(), h = r.height();
	if (w < 2 || h < 2 || !lv._w)
		return;
	const int mx = MIN(m, w / 2), my = MIN(m, h / 2);
	// Source column and row of an output pixel
	int y0 = 0, y1 = h, x0 = 0, x1 = w;
	if (clip) {
		y0 = MAX(0, clip->top - r.top);
		y1 = MIN(h, clip->bottom - r.top);
		x0 = MAX(0, clip->left - r.left);
		x1 = MIN(w, clip->right - r.left);
	}
	for (int y = y0; y < y1; ++y) {
		const int dy = r.top + y;
		if (dy < 0 || dy >= dst.h)
			continue;
		int sy;
		if (y < my)
			sy = y * m / my;
		else if (y >= h - my)
			sy = lv._h - m + (y - (h - my)) * m / my;
		else
			sy = m + (y - my) * (lv._h - 2 * m) / MAX(1, h - 2 * my);
		const uint32 *srow = &lv._px[(size_t)CLIP(sy, 0, lv._h - 1) * lv._w];
		uint32 *d = (uint32 *)dst.getBasePtr(0, dy);
		for (int x = x0; x < x1; ++x) {
			const int dx = r.left + x;
			if (dx < 0 || dx >= dst.w)
				continue;
			int sx;
			if (x < mx)
				sx = x * m / mx;
			else if (x >= w - mx)
				sx = lv._w - m + (x - (w - mx)) * m / mx;
			else
				sx = m + (x - mx) * (lv._w - 2 * m) / MAX(1, w - 2 * mx);
			const uint32 v = srow[CLIP(sx, 0, lv._w - 1)];
			uint32 a = v >> 24;
			if (!a)
				continue;
			const uint32 o = d[dx];
			if (shadowAlpha) {
				a = a * shadowAlpha >> 8;
				d[dx] = 0xFF000000 | ((((o >> 16) & 255) * (255 - a) / 255) << 16) | ((((o >> 8) & 255) * (255 - a) / 255) << 8) | (((o & 255) * (255 - a) / 255));
			} else {
				const uint32 ia = 255 - a;
				const uint32 rr = ((v >> 16) & 255) + ((o >> 16) & 255) * ia / 255;
				const uint32 gg = ((v >> 8) & 255) + ((o >> 8) & 255) * ia / 255;
				const uint32 bb = (v & 255) + (o & 255) * ia / 255;
				d[dx] = 0xFF000000 | (MIN(rr, 255u) << 16) | (MIN(gg, 255u) << 8) | MIN(bb, 255u);
			}
		}
	}
}

void Screen::hudOverlays(const Common::Rect &view) {
	if (_overlays.empty())
		return;
	Common::Rect box = _overlays[0];
	for (const Common::Rect &r : _overlays)
		box.extend(r);
	// Screens with an information panel under the windows leave room for it
	const bool infoBelow = _hudSpellCaster != nullptr || _hudItemCharacter != nullptr;
	const int availH = view.height() - (infoBelow ? 216 : 0);
	int scale = 3;
	while (scale > 2 && (box.width() * scale > view.width() - 64 || box.height() * scale > availH - 48))
		--scale;
	_ovlScale = scale;
	int ox = view.left + view.width() / 2 - (box.left + box.right) * scale / 2;
	int oy = infoBelow ? view.top + 8 - box.top * scale : view.top + view.height() / 2 - (box.top + box.bottom) * scale / 2;
	ox = CLIP(ox, 4, HI_WIDTH - 4 - box.right * scale);
	oy = CLIP(oy, 4 - box.top * scale, HI_HEIGHT - 4 - box.bottom * scale);
	_ovlOrigin = Common::Point(ox, oy);

	// All the panels first, so that a window beside another never covers its buttons.
	// The windows of one dialog (awards list and its buttons) share a single panel
	Common::Array<Common::Rect> panelSrc;
	if (_hudSubDialog)
		panelSrc.push_back(box);
	else
		panelSrc = _overlays;
	if (const HiImage *parch0 = _art.image("ui/window_parchment.png")) {
		for (const Common::Rect &r : panelSrc) {
			const Common::Rect dest(ox + r.left * scale, oy + r.top * scale, ox + r.right * scale, oy + r.bottom * scale);
			const Common::Rect panel(dest.left - 24, dest.top - 24, dest.right + 24, dest.bottom + 24);
			const int m = MIN(56, MIN(panel.width(), panel.height()) / 2);
			for (int k = 0; k < 4; ++k) {
				const Common::Rect sh(panel.left + 3 + (k & 1) * 6, panel.top + 3 + (k >> 1) * 6, panel.right + 3 + (k & 1) * 6, panel.bottom + 3 + (k >> 1) * 6);
				drawNineSlice(_out, *parch0, sh, m, 29 * 256 / 100, nullptr);
			}
		}
		for (const Common::Rect &r : panelSrc) {
			const Common::Rect dest(ox + r.left * scale, oy + r.top * scale, ox + r.right * scale, oy + r.bottom * scale);
			const Common::Rect panel(dest.left - 24, dest.top - 24, dest.right + 24, dest.bottom + 24);
			drawNineSlice(_out, *parch0, panel, MIN(56, MIN(panel.width(), panel.height()) / 2), 0, nullptr);
		}
	}
	for (const Common::Rect &r : _overlays) {
		const Common::Rect dest(ox + r.left * scale, oy + r.top * scale, ox + r.right * scale, oy + r.bottom * scale);
		const HiImage *parch = _art.image("ui/window_parchment.png");
		if (parch) {
			const Common::Rect pd = _hudSubDialog ? Common::Rect(ox + box.left * scale, oy + box.top * scale, ox + box.right * scale, oy + box.bottom * scale) : dest;
			_panelRect = Common::Rect(pd.left - 24, pd.top - 24, pd.right + 24, pd.bottom + 24);
			_panelM = MIN(56, MIN(_panelRect.width(), _panelRect.height()) / 2);
		} else {
			HiRes::fillRect(_out, Common::Rect(dest.left + 6, dest.top + 8, dest.right + 6, dest.bottom + 8), 0, 0, 0, 120);
		}
		_skinPanel = parch != nullptr;
		// The window's background is repainted as the parchment of the character sheet.
		// It is the colours that fill most of the window
		int hist[256];
		memset(hist, 0, sizeof(hist));
		for (int y = 0; y < r.height(); ++y) {
			const byte *s = (const byte *)getBasePtr(r.left, r.top + y);
			for (int x = 0; x < r.width(); ++x)
				++hist[s[x]];
		}
		int mainIdx = 0;
		for (int i = 1; i < 256; ++i)
			if (hist[i] > hist[mainIdx])
				mainIdx = i;
		_skinMain = _palArgb[mainIdx];
		_skinRect = r;
		for (int i = 0; i < 256; ++i) {
			const uint32 c = _palArgb[i];
			const int cr = (c >> 16) & 0xFF, cg = (c >> 8) & 0xFF, cb = c & 0xFF;
			const int mr = (_skinMain >> 16) & 0xFF, mg = (_skinMain >> 8) & 0xFF, mb = _skinMain & 0xFF;
			_skinBg[i] = hist[i] > r.width() * r.height() / 50 && ABS(cr - mr) + ABS(cg - mg) + ABS(cb - mb) < 150 && cr > 100;
		}
		pruneButtons();
		_hiBtnHot = -1;
		_hiBtnDown = false;
		{
			const Common::Point mp = g_system->getEventManager()->getMousePos();
			const Common::Point mg((mp.x - dest.left) / scale + r.left, (mp.y - dest.top) / scale + r.top);
			_hiBtnDown = (g_system->getEventManager()->getButtonState() & 1) != 0;
			if (dest.contains(mp))
				for (uint i = 0; i < _hiBtns.size(); ++i)
					if (_hiBtns[i].contains(mg))
						_hiBtnHot = i;
		}
		_skinOn = true;
		for (int y = 0; y < r.height(); ++y) {
			const byte *s = (const byte *)getBasePtr(r.left, r.top + y);
			for (int sy = 0; sy < scale; ++sy) {
				uint32 *d = (uint32 *)_out.getBasePtr(dest.left, dest.top + y * scale + sy);
				for (int x = 0; x < r.width(); ++x) {
					if (_skinPanel && (x < 9 || y < 14 || x >= r.width() - 9 || y >= r.height() - 12))
						continue;	// the old frame of the window
					if (_skinPanel && _skinBg[s[x]] && !(!_partyScreen && inButtonPlate(r.left + x, r.top + y)))
						continue;	// the parchment shows through
					const uint32 c = skinColor(s[x], r.left + x, r.top + y);
					for (int sx = 0; sx < scale; ++sx)
						d[x * scale + sx] = c;
				}
			}
		}
		applyArt(*this, r, dest.left, dest.top, scale);
		_skinOn = false;
		for (uint i = 0; i < _hiBtns.size(); ++i) {
			if (r.findIntersectingRect(_hiBtns[i]).isEmpty())
				continue;
			const Common::Rect &b = _hiBtns[i];
			const Common::Rect bd(ox + (b.left - 2) * scale, oy + (b.top - 2) * scale, ox + (b.right + 2) * scale, oy + (b.bottom + 2) * scale);
			const bool hot = _hiBtnHot == (int)i;
			if (hot || !_partyScreen)
				HiRes::frameRect(_out, bd, hot ? 255 : GOLD_R, hot ? 236 : GOLD_G, hot ? 170 : GOLD_B, 255, hot ? 3 : 2);
		}
		if (!_skinPanel)
			HiRes::frameRect(_out, dest.findIntersectingRect(Common::Rect(0, 0, HI_WIDTH, HI_HEIGHT)), GOLD_R, GOLD_G, GOLD_B, 255, 2);
	}
}

bool Screen::inButtonPlate(int gx, int gy) const {
	for (uint i = 0; i < _hiBtns.size(); ++i) {
		const Common::Rect &b = _hiBtns[i];
		if (gx >= b.left - 2 && gx < b.right + 2 && gy >= b.top - 2 && gy < b.bottom + 2)
			return true;
	}
	return false;
}

uint32 Screen::skinColor(byte idx, int gx, int gy) const {
	const uint32 c = _palArgb[idx];
	if (!_skinOn || !_skinBg[idx])
		return c;
	// Inside a button: a dark steel plate
	for (uint i = 0; i < _hiBtns.size(); ++i) {
		const Common::Rect &b = _hiBtns[i];
		if (gx >= b.left - 2 && gx < b.right + 2 && gy >= b.top - 2 && gy < b.bottom + 2) {
			const int t = (gy - b.top + 2) * 30 / (b.height() + 4);
			int base = 62 - t;
			if (_hiBtnHot == (int)i)
				base += _hiBtnDown ? -14 : 22;
			return 0xFF000000 | (CLIP(base - 14, 0, 255) << 16) | (CLIP(base - 8, 0, 255) << 8) | CLIP(base + 6, 0, 255);
		}
	}
	const int t = (gy - _skinRect.top) * 40 / MAX<int>(1, _skinRect.height());
	const int dr = (int)((c >> 16) & 0xFF) - (int)((_skinMain >> 16) & 0xFF);
	const int dg = (int)((c >> 8) & 0xFF) - (int)((_skinMain >> 8) & 0xFF);
	const int db = (int)(c & 0xFF) - (int)(_skinMain & 0xFF);
	return 0xFF000000 | (CLIP(220 - t + dr / 3, 0, 255) << 16) | (CLIP(188 - t + dg / 3, 0, 255) << 8) | CLIP(132 - t + db / 3, 0, 255);
}

Common::Point Screen::hudMouseToGame(const Common::Point &pt) const {
	if (_create._on) {
		for (int i = (int)_overlays.size() - 1; i >= 0; --i) {
			const Common::Rect &r = _overlays[i];
			const int sc = _ovlScale;
			const Common::Rect dest(_ovlOrigin.x + r.left * sc, _ovlOrigin.y + r.top * sc, _ovlOrigin.x + r.right * sc, _ovlOrigin.y + r.bottom * sc);
			if (dest.contains(pt))
				return Common::Point((pt.x - _ovlOrigin.x) / sc, (pt.y - _ovlOrigin.y) / sc);
		}
		for (const HudZone &z : _hiZones) {
			if (z._rect.contains(pt))
				return z._target;
		}
		return Common::Point(-1, -1);
	}
	if (_hudCharacter && _hudCharSheet && !_hudSubDialog && !_hudItemCharacter && !_hudSpellCaster) {
		for (const HudZone &z : _hiZones) {
			if (z._rect.contains(pt))
				return z._target;
		}
	}
	for (int i = (int)_overlays.size() - 1; i >= 0; --i) {
		const Common::Rect &r = _overlays[i];
		const int sc = _ovlScale;
		const Common::Rect dest(_ovlOrigin.x + r.left * sc, _ovlOrigin.y + r.top * sc,
			_ovlOrigin.x + r.right * sc, _ovlOrigin.y + r.bottom * sc);
		if (dest.contains(pt))
			return Common::Point((pt.x - _ovlOrigin.x) / sc, (pt.y - _ovlOrigin.y) / sc);
	}

	const Common::Rect view = hiRect("view");

	// In combat, clicking a monster picks it from the original list of targets
	if (_vm->_mode == MODE_COMBAT && view.contains(pt)) {
		Combat &combat = *_vm->_combat;
		const Common::Array<MazeMonster> &monsters = _vm->_map->_mobData._monsters;
		for (int i = (int)_monsterDraws.size() - 1; i >= 0; --i) {
			if (!monsterRect(_monsterDraws[i], view).contains(pt))
				continue;
			const int idx = (int)(_monsterDraws[i]._monster - &monsters[0]);
			for (int k = 0; k < 3; ++k) {
				if (combat._attackMonsters[k] == idx)
					return Common::Point(270, 32 + 10 * k);
			}
		}
	}
	if (view.contains(pt))
		return Common::Point(HUD_VIEW_SRC.left + (pt.x - view.left) / 4, HUD_VIEW_SRC.top + (pt.y - view.top) / 4);

	if (_vm->_party) {
		for (uint i = 0; i < _vm->_party->_activeParty.size() && i < 6; ++i) {
			if (hiRect(Common::String::format("party%d", i).c_str()).contains(pt))
				return Common::Point(FACE_X[i] + 16, FACE_Y + 16);
		}
	}
	if (hiRect("logo").contains(pt))
		return Common::Point((LOGO_SRC_AREA.left + LOGO_SRC_AREA.right) / 2, (LOGO_SRC_AREA.top + LOGO_SRC_AREA.bottom) / 2);
	return Common::Point(-100, -100);
}

/*------------------------------------------------------------------------*/

void Screen::hudBar(int x, int y, int w, int fillRow, int val, int maxVal, const Common::String &text) {
	const HiImage *bars = _art.image("ui/bars.png");
	if (!bars)
		return;
	// 3-slice: caps of 6 pixels, the middle stretched
	auto slice = [&](int srcY, int h, int dx, int width, int capW) {
		const int mid = 32 - 2 * capW;
		HiRes::blitCell(_out, *bars, Common::Rect(0, srcY, capW, srcY + h), dx, y + (srcY ? 2 : 0));
		for (int xx = 0; xx < width - 2 * capW; ++xx)
			HiRes::blitCell(_out, *bars, Common::Rect(capW + (xx % mid), srcY, capW + (xx % mid) + 1, srcY + h), dx + capW + xx, y + (srcY ? 2 : 0));
		HiRes::blitCell(_out, *bars, Common::Rect(32 - capW, srcY, 32, srcY + h), dx + width - capW, y + (srcY ? 2 : 0));
	};
	slice(0, 13, x, w, 6);
	if (maxVal > 0 && val > 0) {
		const int fw = MAX(8, (w - 4) * MIN(val, maxVal) / maxVal);
		slice(13 + fillRow * 9, 9, x + 2, fw, 4);
	}
	if (!text.empty())
		HiRes::drawTextCentered(_out, hf("b11"), x + w / 2, y - 1, text, 255, 255, 255);
}

void Screen::hudDot(int cx, int cy, int r, int cr, int cg, int cb) {
	for (int y = -r - 1; y <= r + 1; ++y) {
		for (int x = -r - 1; x <= r + 1; ++x) {
			const float dist = sqrtf((float)(x * x + y * y));
			const float cov = CLIP(r + 0.5f - dist, 0.0f, 1.0f);
			if (cov <= 0)
				continue;
			// Lighter towards the top left
			const float shade = 1.0f + 0.35f * CLIP(-(x + y) / (float)(2 * r), -1.0f, 1.0f);
			HiRes::fillRect(_out, Common::Rect(cx + x, cy + y, cx + x + 1, cy + y + 1),
				CLIP((int)(cr * shade), 0, 255), CLIP((int)(cg * shade), 0, 255), CLIP((int)(cb * shade), 0, 255), (int)(cov * 255));
		}
	}
}

void Screen::hudElement(int x, int y, int elem) {
	// Element order of the game: fire, electricity, cold, poison, energy, magic, physical
	static const char *const NAMES[7] = { "flame", "bolt", "frost", "acid", "energy", "magic", "phys" };
	const HiImage *mini = _art.image("ui/mini.png");
	if (!mini)
		return;
	for (uint i = 0; i < _hiMini.size(); ++i) {
		if (_hiMini[i] == NAMES[CLIP(elem, 0, 6)]) {
			HiRes::blitCell(_out, *mini, Common::Rect(i * 16, 0, i * 16 + 16, 16), x, y);
			return;
		}
	}
}

bool Screen::drawFaceArt(const Character &c, int left, int top, int size) {
	if (!_art.hasPack() || !c._faceSprites)
		return false;
	int frame = Res.FACE_CONDITION_FRAMES[const_cast<Character &>(c).worstCondition()];
	Common::String name = c._faceSprites->filename().baseName();
	name.toLowercase();
	Common::Point off;
	const HiImage *img = artFrame(name, frame, off);
	if (!img && frame > 4) {
		// Not in the person's own file: the shared dead, stone and eradicated faces
		frame -= 5;
		name = "dse.fac";
		img = artFrame(name, frame, off);
	}
	if (!img)
		return false;
	HiRes::drawScaled(_out, *img, left, top, size, HiDrawParams(), Common::Rect(0, 0, _out.w, _out.h));
	return true;
}

void Screen::hudParty() {
	Party &party = *_vm->_party;
	const HiFont *fName = hf("b13"), *fSmall = hf("r11"), *fKey = hf("r10");
	Combat &combat = *_vm->_combat;
	const int hilite = _vm->_interface->getHighlightedChar();
	const int acting = (hilite >= 0 && combat._whosTurn == hilite) ? hilite : -1;

	for (uint i = 0; i < party._activeParty.size() && i < 6; ++i) {
		Character &c = party._activeParty[i];
		const Common::Rect row = hiRect(Common::String::format("party%d", i).c_str());
		if (row.isEmpty())
			continue;

		// Face from the original screen, enlarged. Redrawn portraits take its place later
		const int px = row.left + 7, py = row.top + 7;
		for (int y = 0; y < 32; ++y) {
			const byte *s = (const byte *)_comp.getBasePtr(FACE_X[i], FACE_Y + y);
			for (int sy = 0; sy < 2; ++sy) {
				uint32 *d = (uint32 *)_out.getBasePtr(px, py + y * 2 + sy);
				for (int x = 0; x < 32; ++x)
					d[x * 2] = d[x * 2 + 1] = _palArgb[s[x]];
			}
		}
		if (!drawFaceArt(c, px, py, 64))
			applyArt(_comp, Common::Rect(FACE_X[i], FACE_Y, FACE_X[i] + 32, FACE_Y + 32), px, py, 2);

		if ((int)i == acting) {
			HiRes::frameRect(_out, Common::Rect(row.left - 1, row.top - 1, row.right + 1, row.bottom + 1), 255, 236, 150, 255, 3);
		}

		const int tx = row.left + 78;
		HiRes::drawText(_out, fName, tx, row.top + 5, HiRes::fitText(fName, c._name, row.width() - 78 - 26), GOLD_R, GOLD_G, GOLD_B);
		HiRes::drawTextRight(_out, fKey, row.right - 8, row.top + 8, Common::String::format("F%d", i + 1), DIM_R, DIM_G, DIM_B);

		Condition cond = c.worstCondition();
		Common::String status = cond == NO_CONDITION ? Res.CLASS_NAMES[c._class] :
			(c._sex == FEMALE ? Res.CONDITION_NAMES_F[cond] : Res.CONDITION_NAMES_M[cond]);
		const Common::String level = Common::String::format("Lv %u", c.getCurrentLevel());
		const int levelW = HiRes::textWidth(fSmall, level);
		HiRes::drawText(_out, fSmall, tx, row.top + 23, HiRes::fitText(fSmall, status, row.width() - 78 - levelW - 14),
			cond == NO_CONDITION ? 200 : 255, cond == NO_CONDITION ? 190 : 120, cond == NO_CONDITION ? 165 : 110);
		const bool canTrain = c.experienceToNextLevel() == 0;
		HiRes::drawTextRight(_out, fSmall, row.right - 8, row.top + 23, level, canTrain ? 130 : 200, canTrain ? 190 : 190, canTrain ? 255 : 165);

		const int maxHp = c.getMaxHP(), maxSp = c.getMaxSP();
		const int barW = row.width() - 78 - 8;
		hudBar(tx, row.top + 40, barW, 0, c._currentHp, maxHp, Common::String::format("%d/%d", c._currentHp, maxHp));
		hudBar(tx, row.top + 58, barW, 1, c._currentSp, maxSp, Common::String::format("%d/%d", c._currentSp, maxSp));
	}
}

void Screen::hudInfo() {
	Party &party = *_vm->_party;
	const Common::Rect r = hiRect("info");
	const HiFont *f15 = hf("b15"), *f13 = hf("b13"), *f12 = hf("r12"), *f11 = hf("r11");
	const int x = r.left + 12, right = r.right - 12, tw = r.width() - 24;
	int y = r.top + 10;

	static const char *const DIRS[4] = { "North", "East", "South", "West" };
	HiRes::drawText(_out, f15, x, y, HiRes::fitText(f15, _vm->_map->_mazeName, tw), GOLD_R, GOLD_G, GOLD_B);
	y += 24;
	HiRes::drawText(_out, f12, x, y, Common::String::format("%d, %d  %s", party._mazePosition.x, party._mazePosition.y,
		DIRS[(int)party._mazeDirection & 3]), TXT_R, TXT_G, TXT_B);
	y += 17;
	const int mins = party._minutes, hour = (mins / 60) % 24;
	HiRes::drawText(_out, f11, x, y, Common::String::format("Day %d   %d:%02d %s", party._day, hour % 12 ? hour % 12 : 12,
		mins % 60, hour < 12 ? "am" : "pm"), DIM_R, DIM_G, DIM_B);
	y += 20;

	auto divider = [&](int yy) {
		HiRes::fillRect(_out, Common::Rect(x - 2, yy, right + 2, yy + 1), 120, 84, 34, 255);
	};
	divider(y);
	y += 10;

	const HiImage *mini = _art.image("ui/mini.png");
	const char *labels[3] = { "Gold", "Gems", "Food" };
	const uint vals[3] = { party._gold, party._gems, party._food };
	for (int i = 0; i < 3; ++i) {
		if (mini)
			HiRes::blitCell(_out, *mini, Common::Rect(i * 16, 0, i * 16 + 16, 16), x, y);
		HiRes::drawText(_out, f12, x + 24, y + 1, labels[i], 200, 190, 170);
		HiRes::drawTextRight(_out, f13, right, y, Common::String::format("%u", vals[i]), GOLD_R, GOLD_G, GOLD_B);
		y += 22;
	}
	y += 2;
	divider(y);
	y += 8;

	// The monster being fought, if any
	Combat &combat = *_vm->_combat;
	Map &map = *_vm->_map;
	const MazeMonster *target = nullptr;
	for (int idx = 0; idx < 3 && !target; ++idx) {
		const int monsterIdx = combat._attackMonsters[idx];
		if (monsterIdx < 0 || monsterIdx >= (int)map._mobData._monsters.size())
			continue;
		const MazeMonster &m = map._mobData._monsters[monsterIdx];
		if (m._monsterData && (monsterIdx == combat._monster2Attack || !target))
			target = &m;
	}
	const int targetTop = r.top + 226;

	// Latest journal entry as the current lead
	if (!party._journal.empty()) {
		const JournalEntry &e = party._journal.back();
		HiRes::drawText(_out, f13, x, y, "Latest clue", GOLD_R, GOLD_G, GOLD_B);
		y += 19;
		Common::Array<Common::String> lines;
		// Word wrap with the pack font
		const Common::String text = e._title.empty() ? e._text : e._title + ": " + e._text;
		Common::String cur, word;
		for (uint i = 0; i <= text.size(); ++i) {
			const char ch = i < text.size() ? text[i] : ' ';
			if (ch == ' ' || ch == '\n') {
				if (!word.empty()) {
					const Common::String test = cur.empty() ? word : cur + " " + word;
					if (HiRes::textWidth(f11, test) > tw && !cur.empty()) {
						lines.push_back(cur);
						cur = word;
					} else {
						cur = test;
					}
					word.clear();
				}
			} else {
				word += ch;
			}
		}
		if (!cur.empty())
			lines.push_back(cur);
		const int limit = target ? targetTop - 6 : r.bottom - 14;
		for (uint i = 0; i < lines.size() && y + 14 <= limit; ++i, y += 14)
			HiRes::drawText(_out, f11, x, y, lines[i], TXT_R, TXT_G, TXT_B);
	}

	if (target) {
		const MonsterStruct &md = *target->_monsterData;
		y = targetTop;
		divider(y - 4);
		HiRes::drawText(_out, f13, x, y, "Target", GOLD_R, GOLD_G, GOLD_B);
		y += 18;
		const bool hurt = target->_hp * 4 < md._hp;
		HiRes::drawText(_out, f13, x, y, HiRes::fitText(f13, md._name, tw - 70), hurt ? 255 : 160, hurt ? 150 : 230, hurt ? 130 : 140);
		HiRes::drawTextRight(_out, f11, right, y + 2, Common::String::format("AC %d", md._armorClass), TXT_R, TXT_G, TXT_B);
		y += 19;
		hudBar(x, y, tw, 2, target->_hp, md._hp, Common::String::format("%d / %d", target->_hp, md._hp));
		y += 18;
		HiRes::drawText(_out, f11, x, y, Common::String::format("Speed %d   XP %d", md._speed, md._experience), DIM_R, DIM_G, DIM_B);
		y += 16;

		static const int ATTACK_ICON[7] = { 6, 5, 0, 1, 2, 3, 4 };
		static const char *const ATTACK_NAME[7] = { "Physical", "Magic", "Fire", "Electric", "Cold", "Poison", "Energy" };
		static const char *const SPECIAL_NAME[23] = { "", "Magic", "Fire", "Electric", "Cold", "Poison",
			"Energy", "Disease", "Insanity", "Sleep", "Curse item", "Love", "Drain SP", "Curse", "Paralyze",
			"Knock out", "Confusion", "Break weapon", "Weakness", "Eradicate", "Aging", "Death", "Stone" };
		const int attack = CLIP((int)md._attackType, 0, 6);
		const int strikes = MAX(md._strikes, 1);
		const int maxDamage = strikes * MAX(md._dmgPerStrike, 1);
		hudElement(x, y - 1, ATTACK_ICON[attack]);
		Common::String attackText = Common::String::format("%s %s", ATTACK_NAME[attack],
			maxDamage > strikes ? Common::String::format("%d-%d", strikes, maxDamage).c_str() : Common::String::format("%d", maxDamage).c_str());
		if (md._numberOfAttacks > 1)
			attackText += Common::String::format(" x%d", md._numberOfAttacks);
		HiRes::drawText(_out, f11, x + 22, y, HiRes::fitText(f11, attackText, tw - 22), TXT_R, TXT_G, TXT_B);
		y += 16;
		if (md._specialAttack > SA_NONE && md._specialAttack <= SA_STONE) {
			HiRes::drawText(_out, f11, x, y, HiRes::fitText(f11, Common::String("+ ") + SPECIAL_NAME[md._specialAttack], tw), 255, 140, 120);
			y += 16;
		}
		y += 2;
		const int resist[7] = { md._fireResistance, md._electricityResistance, md._coldResistance,
			md._poisonResistance, md._energyResistance, md._magicResistance, md._phsyicalResistance };
		for (int i = 0; i < 7; ++i) {
			const int cx = x + (i % 2) * (tw / 2), cy = y + (i / 2) * 19;
			if (cy + 16 > r.bottom - 6)
				break;
			hudElement(cx, cy, i);
			HiRes::drawText(_out, f11, cx + 22, cy + 1, Common::String::format("%d%%", resist[i]), TXT_R, TXT_G, TXT_B);
		}
	}
}

void Screen::hudEffects() {
	Party &party = *_vm->_party;
	const Common::Rect r = hiRect("effects");
	const HiFont *f15 = hf("b15"), *f13 = hf("b13"), *f11 = hf("r11");
	HiRes::drawText(_out, f15, r.left + 14, r.top + 10, "Active effects", GOLD_R, GOLD_G, GOLD_B);

	struct Effect { const char *_name; int _value; int _cr, _cg, _cb; };
	const Effect effects[] = {
		{ "Light", party._lightCount, 255, 230, 120 }, { "Bless", party._blessed, 240, 200, 100 },
		{ "Power Shield", party._powerShield, 255, 130, 100 }, { "Holy Bonus", party._holyBonus, 255, 245, 200 },
		{ "Heroism", party._heroism, 230, 120, 120 }, { "Levitate", party._levitateCount, 170, 220, 255 },
		{ "Walk on Water", party._walkOnWaterActive, 90, 170, 255 }, { "Wizard Eye", party._wizardEyeActive, 190, 140, 255 },
		{ "Clairvoyance", party._clairvoyanceActive, 140, 230, 200 }
	};
	int y = r.top + 42, n = 0;
	for (const Effect &e : effects) {
		if (!e._value)
			continue;
		if (n < 6) {
			hudDot(r.left + 24, y + 8, 6, e._cr, e._cg, e._cb);
			HiRes::drawText(_out, f13, r.left + 40, y, e._name, TXT_R, TXT_G, TXT_B);
			if (e._value > 1)
				HiRes::drawTextRight(_out, f11, r.right - 14, y + 2, Common::String::format("%d", e._value), DIM_R, DIM_G, DIM_B);
			y += 25;
		}
		++n;
	}
	if (!n)
		HiRes::drawText(_out, f13, r.left + 24, y, "None", DIM_R, DIM_G, DIM_B);
}

void Screen::setupHudButtons() {
	_hiButtons.clear();
	const bool combat = _vm->_mode == MODE_COMBAT;
	const bool playing = _vm->_mode == MODE_INTERACTIVE || combat;
	const bool blocked = !_overlays.empty() || !playing;

	auto addRound = [&](const RoundDef &def, bool enabled) {
		const Common::Rect s = hiRect(def._slot);
		HiButton b;
		b._cx = s.left;
		b._cy = s.top;
		b._r = s.width();
		b._rect = Common::Rect(b._cx - b._r, b._cy - b._r, b._cx + b._r + 1, b._cy + b._r + 1);
		b._kind = def._kind;
		b._key = def._key;
		b._ascii = def._ascii;
		b._label = def._label ? def._label : "";
		b._disabled = !enabled || blocked;
		_hiButtons.push_back(b);
	};

	if (combat) {
		for (const RoundDef &d : COMBAT_BUTTONS)
			addRound(d, true);
	} else {
		for (const RoundDef &d : STANDARD_BUTTONS)
			addRound(d, true);
	}
	for (const RoundDef &d : MOVE_BUTTONS)
		addRound(d, !combat);

	Spells &spells = *_vm->_spells;
	for (int i = 0; i < 6; ++i) {
		HiButton b;
		b._rect = hiRect(Common::String::format("wide%d", i).c_str());
		b._kind = -1 - i;
		b._key = WIDE_BUTTONS[i]._key;
		b._ascii = WIDE_BUTTONS[i]._ascii;
		b._flags = WIDE_BUTTONS[i]._flags;
		b._label = WIDE_BUTTONS[i]._label;
		b._hotkey = WIDE_BUTTONS[i]._hotkey;
		b._disabled = blocked || combat;
		if (i == 0 && spells._macroRecording) {
			b._label = "Stop rec";
			b._active = true;
		} else if (i == 1) {
			b._label = Common::String::format("Cast (%d)", (int)spells._macro.size());
			if (spells._macro.empty())
				b._disabled = true;
		}
		_hiButtons.push_back(b);
	}
}

void Screen::hudButtons() {
	setupHudButtons();
	const HiImage *round = _art.image("ui/buttons.png");
	const HiImage *wide = _art.image("ui/wide.png");
	const HiImage *wideIcons = _art.image("ui/wide_icons.png");
	const HiFont *f11 = hf("r11"), *f13 = hf("b13");
	const uint32 now = g_system->getMillis();

	for (uint i = 0; i < _hiButtons.size(); ++i) {
		const HiButton &b = _hiButtons[i];
		const bool over = !b._disabled && (b._r ? ((_mouse.x - b._cx) * (_mouse.x - b._cx) + (_mouse.y - b._cy) * (_mouse.y - b._cy) <= b._r * b._r)
			: b._rect.contains(_mouse));
		int state = 0;
		if (b._disabled)
			state = 4;
		else if (over && _mouseDown)
			state = 2;
		else if (i < 40 && now < _flashUntil[i])
			state = 3;
		else if (b._active)
			state = 3;
		else if (over)
			state = 1;

		if (b._r) {
			if (round && b._kind >= 0)
				HiRes::blitCell(_out, *round, Common::Rect(b._kind * 64, state * 64, b._kind * 64 + 64, state * 64 + 64), b._cx - 32, b._cy - 32);
			if (!b._label.empty())
				HiRes::drawTextCentered(_out, f11, b._cx, b._cy + b._r + 3, b._label, state == 4 ? 110 : 200, state == 4 ? 105 : 190, state == 4 ? 100 : 170);
		} else if (wide) {
			HiRes::blitCell(_out, *wide, Common::Rect(0, state * 64, 216, state * 64 + 64), b._rect.left - 4, b._rect.top - 4);
			const int idx = -1 - b._kind;
			if (wideIcons && idx >= 0)
				HiRes::blitCell(_out, *wideIcons, Common::Rect(idx * 20, 0, idx * 20 + 20, 20), b._rect.left + 10,
					b._rect.top + (b._rect.height() - 20) / 2 + (state == 2 ? 1 : 0), state == 4 ? 110 : 256);
			const int ty = b._rect.top + (b._rect.height() - 15) / 2 + (state == 2 ? 1 : 0);
			const int tc = state == 4 ? 120 : 1;
			HiRes::drawText(_out, f13, b._rect.left + 38, ty, b._label, tc == 1 ? TXT_R : tc, tc == 1 ? TXT_G : tc, tc == 1 ? TXT_B : tc);
			HiRes::drawTextRight(_out, f11, b._rect.right - 12, ty + 2, b._hotkey, state == 4 ? 100 : 222, state == 4 ? 90 : 178, state == 4 ? 70 : 92);
		}
	}
}

void Screen::renderHud() {
	const uint32 now = g_system->getMillis();
	const HiImage *bg = _art.image("ui/hud_bg.png");
	HiRes::blit(_out, *bg, 0, 0);

	buildComp();
	const Common::Rect view = hiRect("view");
	if (_partyScreen) {
		// The party screens stand on a dark panel instead of the world
		for (int y = view.top; y < view.bottom; ++y) {
			const int t = (y - view.top) * 256 / view.height();
			HiRes::fillRect(_out, Common::Rect(view.left, y, view.right, y + 1), 40 - t * 22 / 256, 46 - t * 26 / 256, 66 - t * 34 / 256);
		}
	} else {
		hudView(view);
		hudMonsters(view, now);
	}

	// Under a window the last picture of the world stays, a little darker
	const bool covered = !_overlays.empty() || _hudMapActive || _hudJournalActive || _hudTeleportActive || (_hudCharacter && _hudCharSheet);
	{
		if (!covered && !_vm->_locations->isActive()) {
			if (_viewCache.w != view.width() || _viewCache.h != view.height())
				_viewCache.create(view.width(), view.height(), Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24));
			for (int y = 0; y < view.height(); ++y)
				memcpy(_viewCache.getBasePtr(0, y), _out.getBasePtr(view.left, view.top + y), view.width() * 4);
			_viewCacheOk = true;
		} else if (covered && _viewCacheOk && !_vm->_locations->isActive() && _viewCache.w == view.width() && _viewCache.h == view.height()) {
			for (int y = 0; y < view.height(); ++y) {
				const uint32 *s = (const uint32 *)_viewCache.getBasePtr(0, y);
				uint32 *d = (uint32 *)_out.getBasePtr(view.left, view.top + y);
				for (int x = 0; x < view.width(); ++x) {
					const uint32 c = s[x];
					d[x] = 0xFF000000 | ((((c >> 16) & 0xFF) * 166 >> 8) << 16) | ((((c >> 8) & 0xFF) * 166 >> 8) << 8) | (((c & 0xFF) * 166) >> 8);
				}
			}
		}
	}

	// Compass
	if (const HiImage *pill = covered ? nullptr : _art.image("ui/compass.png")) {
		const Common::Rect cr = hiRect("compass");
		HiRes::blit(_out, *pill, cr.left, cr.top);
		static const char *const NAMES[4] = { "N", "E", "S", "W" };
		const int d = (int)_vm->_party->_mazeDirection & 3;
		HiRes::drawTextCentered(_out, hf("b15"), cr.left + cr.width() / 2, cr.top + 3, NAMES[d], 255, 236, 170);
		HiRes::drawTextCentered(_out, hf("r12"), cr.left + 28, cr.top + 5, NAMES[(d + 3) & 3], 190, 180, 160);
		HiRes::drawTextCentered(_out, hf("r12"), cr.right - 28, cr.top + 5, NAMES[(d + 1) & 3], 190, 180, 160);
	}

	_hiZones.clear();
	if (_hudMapActive)
		hudBigMap(view);
	else if (_hudJournalActive)
		hudJournal(view);
	else if (_hudTeleportActive)
		hudTeleport(view);
	else if (_hudCharacter && _hudCharSheet && !_hudSubDialog && !_hudItemCharacter && !_hudSpellCaster)
		hudCharSheet(view);
	else {
		hudOverlays(view);
		if (_hudSpellCaster)
			hudSpellInfo(view);
		else if (_hudItemCharacter)
			hudItemInfo(view);
	}

	hudParty();
	hudInfo();
	hudEffects();
	hudButtons();
}

/*------------------------------------------------------------------------*/


namespace {
const int INK_R = 58, INK_G = 34, INK_B = 16;
const int HEAD_R = 120, HEAD_G = 52, HEAD_B = 28;
const int OK_R = 30, OK_G = 108, OK_B = 44;
const int BAD_R = 168, BAD_G = 34, BAD_B = 30;
const int BLUE_R = 40, BLUE_G = 70, BLUE_B = 170;
}

void Screen::hudPanel(const Common::Rect &P) {
	if (const HiImage *parch = _art.image("ui/window_parchment.png")) {
		const bool big = P.width() > 800;
		const Common::Rect panel(P.left - (big ? 12 : 16), P.top - (big ? 8 : 16), P.right + (big ? 12 : 16), P.bottom + (big ? 8 : 16));
		const int m = MIN(56, MIN(panel.width(), panel.height()) / 2);
		for (int k = 0; k < 4; ++k) {
			const Common::Rect sh(panel.left + 3 + (k & 1) * 6, panel.top + 3 + (k >> 1) * 6, panel.right + 3 + (k & 1) * 6, panel.bottom + 3 + (k >> 1) * 6);
			drawNineSlice(_out, *parch, sh, m, 29 * 256 / 100, nullptr);
		}
		drawNineSlice(_out, *parch, panel, m, 0, nullptr);
		return;
	}
	HiRes::fillRect(_out, Common::Rect(P.left + 6, P.top + 8, P.right + 6, P.bottom + 8), 0, 0, 0, 110);
	for (int y = 0; y < P.height(); ++y) {
		const int t = y * 40 / P.height();
		HiRes::fillRect(_out, Common::Rect(P.left, P.top + y, P.right, P.top + y + 1), 220 - t, 188 - t, 132 - t);
	}
	HiRes::frameRect(_out, P, 96, 64, 28, 255, 3);
	HiRes::frameRect(_out, Common::Rect(P.left + 5, P.top + 5, P.right - 5, P.bottom - 5), 200, 150, 60, 255, 1);
}

static void hiWrap(const HiFont *f, const Common::String &text, int width, Common::StringArray &lines) {
	Common::String line, word;
	auto flush = [&]() {
		if (line.empty()) { line = word; }
		else if (HiRes::textWidth(f, line + " " + word) <= width) { line += " " + word; }
		else { lines.push_back(line); line = word; }
		word.clear();
	};
	for (uint i = 0; i <= text.size(); ++i) {
		const char ch = i < text.size() ? text[i] : ' ';
		if (ch == ' ' || ch == '\n' || ch == '\r') {
			if (!word.empty())
				flush();
			if (ch == '\n') { lines.push_back(line); line.clear(); }
		} else {
			word += ch;
		}
	}
	if (!line.empty())
		lines.push_back(line);
}

void Screen::hudBigMap(const Common::Rect &view) {
	// The automap's tiles are drawn by the game in a 16x16 grid of 10x8 pixel cells.
	// Show that area at 3x, with the redrawn tiles over it
	const Common::Rect src(80, 38, 240, 166);
	const int scale = 3;
	const int w = src.width() * scale, h = src.height() * scale;
	const int left = view.left + (view.width() - w) / 2, top = view.top + (view.height() - h) / 2;
	const Common::Rect outer(left - 14, top - 14, left + w + 14, top + h + 14);
	HiRes::fillRect(_out, Common::Rect(outer.left + 6, outer.top + 8, outer.right + 6, outer.bottom + 8), 0, 0, 0, 110);
	HiRes::fillRect(_out, outer, 22, 24, 32);
	HiRes::frameRect(_out, outer, GOLD_R, GOLD_G, GOLD_B, 255, 2);
	for (int y = 0; y < src.height(); ++y) {
		const byte *s = (const byte *)getBasePtr(src.left, src.top + y);
		for (int sy = 0; sy < scale; ++sy) {
			uint32 *d = (uint32 *)_out.getBasePtr(left, top + y * scale + sy);
			for (int x = 0; x < src.width(); ++x) {
				const uint32 c = _palArgb[s[x]];
				for (int sx = 0; sx < scale; ++sx)
					d[x * scale + sx] = c;
			}
		}
	}
	applyArt(*this, src, left, top, scale);
}

void Screen::hudSpellInfo(const Common::Rect &view) {
	const Character &c = *_hudSpellCaster;
	Spells &spells = *_vm->_spells;
	const int level = c.getCurrentLevel();
	const HiFont *fHead = hf("b13"), *fText = hf("r13"), *fSmall = hf("r11");
	const Common::Rect P(view.left + 12, view.bottom - 188, view.right - 12, view.bottom - 8);
	hudPanel(P);

	// Attack and healing spells with their damage
	int x = P.left + 24, y = P.top + 14;
	HiRes::drawText(_out, fHead, x, y, Common::String::format("Damage and healing (level %d)", level), HEAD_R, HEAD_G, HEAD_B, false);
	y += 28;
	Common::Array<int> attack;
	for (uint i = 0; i < _hudSpellIds.size(); ++i) {
		int lo, hi;
		bool healing;
		if (spells.getSpellPowerRange(c, _hudSpellIds[i], lo, hi, healing))
			attack.push_back(i);
	}
	const int rows = MAX((P.bottom - 20 - y) / 20, 1), colW = 250;
	for (uint n = 0; n < attack.size() && (int)n < rows * 2; ++n) {
		const int i = attack[n];
		const bool sel = i == _hudSpellSelected;
		const int cx = x + (n / rows) * (colW + 20), cy = y + (n % rows) * 20;
		const Common::String dmg = spellDamageText(c, _hudSpellIds[i]);
		const int dw = HiRes::textWidth(fText, dmg);
		if (sel)
			HiRes::fillRect(_out, Common::Rect(cx - 6, cy - 3, cx + colW, cy + 17), 255, 245, 200, 120);
		HiRes::drawText(_out, fText, cx, cy, HiRes::fitText(fText, spells._spellNames[_hudSpellIds[i]], colW - dw - 14),
			sel ? HEAD_R : INK_R, sel ? HEAD_G : INK_G, sel ? HEAD_B : INK_B, false);
		HiRes::drawTextRight(_out, fText, cx + colW - 6, cy, dmg, OK_R, OK_G, OK_B, false);
	}
	if (attack.empty())
		HiRes::drawText(_out, fText, x, y, "None", 110, 84, 56, false);

	// Details of the selected spell
	x = P.left + 24 + 2 * (colW + 20) + 10;
	y = P.top + 14;
	HiRes::drawText(_out, fHead, x, y, "Spell details", HEAD_R, HEAD_G, HEAD_B, false);
	y += 28;
	if (_hudSpellSelected < 0 || _hudSpellSelected >= (int)_hudSpellIds.size()) {
		HiRes::drawText(_out, fText, x, y, "Select a spell", 110, 84, 56, false);
		return;
	}
	const int tw = P.right - 24 - x;
	const int spellId = _hudSpellIds[_hudSpellSelected];
	HiRes::drawText(_out, fHead, x, y, HiRes::fitText(fHead, spells._spellNames[spellId], tw), INK_R, INK_G, INK_B, false);
	y += 24;
	HiRes::drawText(_out, fText, x, y, Common::String::format("SP cost %d", spells.calcSpellPoints(spellId, level)), INK_R, INK_G, INK_B, false);
	y += 20;
	Common::String type, range;
	int elem;
	if (!spellDetails(spellId, type, elem, range)) {
		HiRes::drawText(_out, fText, x, y, "Utility spell", OK_R, OK_G, OK_B, false);
		return;
	}
	if (elem >= 0) {
		hudElement(x, y, elem);
		HiRes::drawText(_out, fText, x + 22, y, type, INK_R, INK_G, INK_B, false);
	} else {
		HiRes::drawText(_out, fText, x, y, type, INK_R, INK_G, INK_B, false);
	}
	y += 20;
	HiRes::drawText(_out, fText, x, y, range, INK_R, INK_G, INK_B, false);
	y += 20;
	int lo, hi;
	bool healing;
	if (spells.getSpellPowerRange(c, spellId, lo, hi, healing)) {
		HiRes::drawText(_out, fText, x, y, Common::String::format("%s %s", healing ? "Heals" : "Damage", spellDamageText(c, spellId).c_str()),
			HEAD_R, HEAD_G, HEAD_B, false);
		y += 20;
		HiRes::drawText(_out, fSmall, x, y, Common::String::format("Bonus +%d percent", spells.getSpellPowerBonus(c)), 110, 84, 56, false);
	}
}

void Screen::hiTextDraw(int x, int y, const Common::String &s, int style) {
	// Colours of the text styles on parchment: ink, head, ok, bad, value, gold, engraved, dim, blue
	static const int COL[9][3] = {
		{ INK_R, INK_G, INK_B }, { HEAD_R, HEAD_G, HEAD_B }, { OK_R, OK_G, OK_B }, { BAD_R, BAD_G, BAD_B },
		{ INK_R, INK_G, INK_B }, { 150, 100, 20 }, { INK_R, INK_G, INK_B }, { 110, 84, 56 }, { BLUE_R, BLUE_G, BLUE_B }
	};
	const int st = CLIP(style, 0, 8);
	const bool bold = style == 1 || style == 4;
	HiRes::drawText(_out, hf(bold ? "b13" : "r12"), _hiTextOrg.x + x * 9 / 5, _hiTextOrg.y + y * 9 / 5 - 2, s,
		COL[st][0], COL[st][1], COL[st][2], false);
}

void Screen::hudItemInfo(const Common::Rect &view) {
	const Common::Rect P(view.left + 12, view.bottom - 196, view.right - 12, view.bottom - 8);
	hudPanel(P);
	_hiText = true;
	_hiTextOrg = Common::Point(P.left + 22, P.top + 10);
	drawItemBreakdown();
	_hiText = false;
}

void Screen::hudJournal(const Common::Rect &view) {
	Party &party = *_vm->_party;
	const HiFont *fTitle = hf("b18"), *fHead = hf("b13"), *fText = hf("r13"), *fSmall = hf("r11");
	const Common::Rect P(view.left + 12, view.top + 8, view.right - 12, view.bottom - 8);
	hudPanel(P);

	const int count = (int)party._journal.size();
	const int sel = CLIP(_hudJournalSel, 0, MAX(count - 1, 0));
	const int lx = P.left + 28, listW = 280, tx = lx + listW + 28, tw = P.right - 28 - tx;
	HiRes::drawText(_out, fTitle, lx, P.top + 16, "Journal", INK_R, INK_G, INK_B, false);
	HiRes::drawText(_out, fHead, lx + 110, P.top + 22, _hudJournalTab ? "Quest items" : "Clues", HEAD_R, HEAD_G, HEAD_B, false);
	const int listTop = P.top + 64, rowH = 24, rows = (P.bottom - 50 - listTop) / rowH;

	if (_hudJournalTab == 0) {
		if (!count)
			HiRes::drawText(_out, fText, lx, listTop, "Nothing read yet", 110, 84, 56, false);
		const int top = CLIP(sel - rows / 2, 0, MAX(count - rows, 0));
		for (int i = top, y = listTop; i < count && i < top + rows; ++i, y += rowH) {
			const JournalEntry &e = party._journal[i];
			const Common::String label = e._title.empty() ? e._text : e._title;
			if (i == sel)
				HiRes::fillRect(_out, Common::Rect(lx - 8, y - 3, lx + listW, y + rowH - 5), 255, 245, 200, 120);
			HiRes::drawText(_out, i == sel ? fHead : fText, lx, y, HiRes::fitText(fText, label, listW - 8),
				i == sel ? HEAD_R : INK_R, i == sel ? HEAD_G : INK_G, i == sel ? HEAD_B : INK_B, false);
		}
		if (count) {
			const JournalEntry &e = party._journal[sel];
			int ty = listTop;
			HiRes::drawText(_out, fHead, tx, ty, HiRes::fitText(fHead, e._title.empty() ? Common::String("Message") : e._title, tw),
				HEAD_R, HEAD_G, HEAD_B, false);
			ty += 24;
			HiRes::drawText(_out, fSmall, tx, ty, HiRes::fitText(fSmall, e._place.empty() ? Common::String::format("Map %d", e._mazeId) : e._place, tw),
				110, 84, 56, false);
			ty += 28;
			Common::StringArray lines;
			hiWrap(fText, e._text, tw, lines);
			for (uint i = 0; i < lines.size() && ty < P.bottom - 56; ++i, ty += 20)
				HiRes::drawText(_out, fText, tx, ty, lines[i], INK_R, INK_G, INK_B, false);
			HiRes::drawTextRight(_out, fSmall, P.right - 28, P.bottom - 34, Common::String::format("%d of %d", sel + 1, count), INK_R, INK_G, INK_B, false);
		}
		HiRes::drawText(_out, fSmall, lx, P.bottom - 34, "Up/Down: choose    Tab: quest items    Esc: close", 110, 84, 56, false);
	} else {
		const char **names = (_vm->getGameID() == GType_Swords) ? Res.QUEST_ITEM_NAMES_SWORDS : Res.QUEST_ITEM_NAMES;
		const int total = (_vm->getGameID() == GType_Swords) ? TOTAL_QUEST_ITEMS_SWORDS : TOTAL_QUEST_ITEMS;
		const int colW = (P.width() - 56) / 3;
		int n = 0;
		for (int i = 0; i < total; ++i) {
			if (!party._questItems[i])
				continue;
			const int col = n / rows, row = n % rows;
			if (col < 3)
				HiRes::drawText(_out, fText, lx + col * colW, listTop + row * rowH, HiRes::fitText(fText, names[i], colW - 12), INK_R, INK_G, INK_B, false);
			++n;
		}
		if (!n)
			HiRes::drawText(_out, fText, lx, listTop, "None", 110, 84, 56, false);
		HiRes::drawText(_out, fSmall, lx, P.bottom - 34, "Tab: clues    Esc: close", 110, 84, 56, false);
	}
}

void Screen::hudTeleport(const Common::Rect &view) {
	Party &party = *_vm->_party;
	const HiFont *fTitle = hf("b18"), *fHead = hf("b13"), *fText = hf("r13"), *fSmall = hf("r11");
	const Common::Rect P(view.left + 12, view.top + 8, view.right - 12, view.bottom - 8);
	hudPanel(P);

	const int count = (int)party._visitedPlaces.size();
	const int sel = CLIP(_hudTeleportSel, 0, MAX(count - 1, 0));
	const int lx = P.left + 28, listW = 400, tx = lx + listW + 28, tw = P.right - 28 - tx;
	HiRes::drawText(_out, fTitle, lx, P.top + 16, "Visited places", INK_R, INK_G, INK_B, false);
	const int listTop = P.top + 64, rowH = 24, rows = (P.bottom - 50 - listTop) / rowH;
	const int top = CLIP(sel - rows / 2, 0, MAX(count - rows, 0));
	for (int i = top, y = listTop; i < count && i < top + rows; ++i, y += rowH) {
		const VisitedPlace &p = party._visitedPlaces[i];
		const Common::String name = p._name.empty() ? Common::String::format("Map %d", p._mazeId) : p._name;
		if (i == sel)
			HiRes::fillRect(_out, Common::Rect(lx - 8, y - 3, lx + listW, y + rowH - 5), 255, 245, 200, 120);
		HiRes::drawText(_out, i == sel ? fHead : fText, lx, y, HiRes::fitText(fText, name, listW - 8),
			i == sel ? HEAD_R : INK_R, i == sel ? HEAD_G : INK_G, i == sel ? HEAD_B : INK_B, false);
	}
	int ty = listTop;
	if (count) {
		const VisitedPlace &p = party._visitedPlaces[sel];
		const Common::String name = p._name.empty() ? Common::String::format("Map %d", p._mazeId) : p._name;
		Common::StringArray lines;
		hiWrap(fHead, name, tw, lines);
		for (uint i = 0; i < lines.size(); ++i, ty += 22)
			HiRes::drawText(_out, fHead, tx, ty, lines[i], HEAD_R, HEAD_G, HEAD_B, false);
		ty += 8;
		HiRes::drawText(_out, fText, tx, ty, p._ccNum ? "Darkside" : "Clouds", INK_R, INK_G, INK_B, false); ty += 22;
		HiRes::drawText(_out, fText, tx, ty, Common::String::format("Map %d", p._mazeId), INK_R, INK_G, INK_B, false); ty += 22;
		HiRes::drawText(_out, fText, tx, ty, Common::String::format("Entrance %d, %d", p._pos.x, p._pos.y), INK_R, INK_G, INK_B, false);
		ty += 36;
	}
	static const char *const HINTS[4] = { "Up/Down: choose", "PgUp/PgDn: jump", "Enter: travel", "Esc or T: cancel" };
	for (int i = 0; i < 4; ++i, ty += 18)
		HiRes::drawText(_out, fSmall, tx, ty, HINTS[i], 110, 84, 56, false);
}

void Screen::hudCharSheet(const Common::Rect &view) {
	const Character &c = *_hudCharacter;
	Party &party = *_vm->_party;
	const HiFont *fTitle = hf("b18"), *fHead = hf("b13"), *fText = hf("r13"), *fSmall = hf("r11");
	const Common::Rect P(view.left + 12, view.top + 8, view.right - 12, view.bottom - 8);

	hudPanel(P);

	auto zone = [&](const Common::Rect &r, int cell, int tx, int ty) {
		HudZone z;
		z._rect = r;
		z._target = Common::Point(tx, ty);
		_hiZones.push_back(z);
		if (cell >= 0 && cell == _hudCharCursor)
			HiRes::fillRect(_out, r, 255, 245, 200, 110);
	};
	static const int CELL_X[4] = { 22, 73, 124, 189 };
	static const int CELL_Y[5] = { 34, 57, 80, 103, 126 };
	auto cellZone = [&](const Common::Rect &r, int cell) { zone(r, cell, CELL_X[cell / 5], CELL_Y[cell % 5]); };
	auto delta = [&](int x, int y, int v, bool right = true) {
		const Common::String t = v ? Common::String::format("%+d", v) : Common::String("-");
		if (right)
			HiRes::drawTextRight(_out, fText, x, y, t, v > 0 ? OK_R : (v < 0 ? BAD_R : INK_R), v > 0 ? OK_G : (v < 0 ? BAD_G : INK_G),
				v > 0 ? OK_B : (v < 0 ? BAD_B : INK_B), false);
	};

	// Name and level
	const int lx = P.left + 28;
	HiRes::drawText(_out, fTitle, lx, P.top + 16, c._name, INK_R, INK_G, INK_B, false);
	HiRes::drawText(_out, fText, lx, P.top + 44, Common::String::format("%s %s %s", Res.SEX_NAMES[c._sex],
		Res.RACE_NAMES[c._race], Res.CLASS_NAMES[c._class]), HEAD_R, HEAD_G, HEAD_B, false);
	const bool canLevel = c.experienceToNextLevel() == 0;
	HiRes::drawTextRight(_out, fHead, P.right - 28, P.top + 20, Common::String::format("Level %u", c.getCurrentLevel()),
		canLevel ? BLUE_R : INK_R, canLevel ? BLUE_G : INK_G, canLevel ? BLUE_B : INK_B, false);

	// Portrait: the original face, enlarged
	int idx = 0;
	for (uint i = 0; i < party._activeParty.size() && i < 6; ++i) {
		if (&party._activeParty[i] == &c)
			idx = i;
	}
	const Common::Rect face(lx, P.top + 78, lx + 136, P.top + 78 + 136);
	HiRes::fillRect(_out, Common::Rect(face.left - 4, face.top - 4, face.right + 4, face.bottom + 4), 96, 64, 28);
	for (int y = 0; y < 32; ++y) {
		const byte *s = (const byte *)_comp.getBasePtr(FACE_X[idx], FACE_Y + y);
		for (int sy = 0; sy < 4; ++sy) {
			uint32 *d = (uint32 *)_out.getBasePtr(face.left + 4, face.top + 4 + y * 4 + sy);
			for (int x = 0; x < 32; ++x) {
				const uint32 col = _palArgb[s[x]];
				d[x * 4] = d[x * 4 + 1] = d[x * 4 + 2] = d[x * 4 + 3] = col;
			}
		}
	}

	if (!drawFaceArt(c, face.left + 4, face.top + 4, 128))
		applyArt(_comp, Common::Rect(FACE_X[idx], FACE_Y, FACE_X[idx] + 32, FACE_Y + 32), face.left + 4, face.top + 4, 4);

	// Attributes
	static const char *const ATTR_NAMES[7] = { "Might", "Intellect", "Personality", "Endurance", "Speed", "Accuracy", "Luck" };
	const int ax = P.left + 190;
	const int cBase = ax + 200, cItem = ax + 246, cTemp = ax + 292, cTot = ax + 338;
	int y = P.top + 80;
	HiRes::drawText(_out, fHead, ax, y, "Attribute", HEAD_R, HEAD_G, HEAD_B, false);
	HiRes::drawTextRight(_out, fHead, cBase, y, "Base", HEAD_R, HEAD_G, HEAD_B, false);
	HiRes::drawTextRight(_out, fHead, cItem, y, "Item", HEAD_R, HEAD_G, HEAD_B, false);
	HiRes::drawTextRight(_out, fHead, cTemp, y, "Temp", HEAD_R, HEAD_G, HEAD_B, false);
	HiRes::drawTextRight(_out, fHead, cTot, y, "Total", HEAD_R, HEAD_G, HEAD_B, false);
	y += 28;
	for (int i = 0; i < 7; ++i, y += 34) {
		cellZone(Common::Rect(ax - 8, y - 6, cTot + 12, y + 28), i);
		Attribute attr = (Attribute)i;
		int base = c.getStat(attr, true), total = c.getStat(attr), item = c.itemScan(i);
		base -= item;
		const int temp = total - base - item;
		HiRes::drawText(_out, fHead, ax, y + 2, ATTR_NAMES[i], INK_R, INK_G, INK_B, false);
		HiRes::drawTextRight(_out, fText, cBase, y + 2, Common::String::format("%d", base), INK_R, INK_G, INK_B, false);
		delta(cItem, y + 2, item);
		delta(cTemp, y + 2, temp);
		HiRes::drawTextRight(_out, fHead, cTot, y + 2, Common::String::format("%d", total), HEAD_R, HEAD_G, HEAD_B, false);
		// A bar for the total, on a 0-60 scale
		const int bw = 250;
		HiRes::fillRect(_out, Common::Rect(ax, y + 22, ax + bw, y + 26), 70, 46, 22);
		HiRes::fillRect(_out, Common::Rect(ax, y + 22, ax + CLIP(total, 0, 60) * bw / 60, y + 26), 190, 90 + i * 12, 40 + i * 18);
	}

	// Resistances
	const int rx = P.left + 590;
	const int rBase = rx + 88, rItem = rx + 126, rTemp = rx + 164, rTot = rx + 200;
	y = P.top + 80;
	HiRes::drawText(_out, fHead, rx, y, "Resist", HEAD_R, HEAD_G, HEAD_B, false);
	HiRes::drawTextRight(_out, fSmall, rBase, y + 2, "Base", HEAD_R, HEAD_G, HEAD_B, false);
	HiRes::drawTextRight(_out, fSmall, rItem, y + 2, "Item", HEAD_R, HEAD_G, HEAD_B, false);
	HiRes::drawTextRight(_out, fSmall, rTemp, y + 2, "Temp", HEAD_R, HEAD_G, HEAD_B, false);
	HiRes::drawTextRight(_out, fSmall, rTot, y + 2, "Tot", HEAD_R, HEAD_G, HEAD_B, false);
	y += 28;
	struct ResistRow { const char *name; const AttributePair *ap; int itemId; };
	const ResistRow rrows[] = {
		{ "Fire", &c._fireResistance, 11 }, { "Elec", &c._electricityResistance, 12 },
		{ "Cold", &c._coldResistance, 13 }, { "Poison", &c._poisonResistance, 14 },
		{ "Energy", &c._energyResistance, 15 }, { "Magic", &c._magicResistance, 16 }
	};
	for (int i = 0; i < 6; ++i, y += 24) {
		const ResistRow &rr = rrows[i];
		const int item = c.itemScan(rr.itemId), base = rr.ap->_permanent, temp = rr.ap->_temporary;
		hudElement(rx, y, i);
		HiRes::drawText(_out, fSmall, rx + 20, y + 2, rr.name, INK_R, INK_G, INK_B, false);
		HiRes::drawTextRight(_out, fText, rBase, y, Common::String::format("%d", base), INK_R, INK_G, INK_B, false);
		delta(rItem, y, item);
		delta(rTemp, y, temp);
		HiRes::drawTextRight(_out, fHead, rTot, y, Common::String::format("%d", base + item + temp), HEAD_R, HEAD_G, HEAD_B, false);
	}
	{
		const int acBase = c.getArmorClass(true), acTot = c.getArmorClass(), acItem = c.itemScan(9);
		const int acTemp = acTot - acBase;
		y += 2;
		cellZone(Common::Rect(rx - 6, y - 4, rTot + 10, y + 22), 9);
		HiRes::drawText(_out, fSmall, rx + 20, y + 2, "Armor", INK_R, INK_G, INK_B, false);
		HiRes::drawTextRight(_out, fText, rBase, y, Common::String::format("%d", acBase - acItem), INK_R, INK_G, INK_B, false);
		delta(rItem, y, acItem);
		delta(rTemp, y, acTemp);
		HiRes::drawTextRight(_out, fHead, rTot, y, Common::String::format("%d", acTot), HEAD_R, HEAD_G, HEAD_B, false);
		y += 32;
	}

	// Conditions
	{
		const int top = y;
		HiRes::drawText(_out, fHead, rx, y, "Condition", HEAD_R, HEAD_G, HEAD_B, false);
		y += 22;
		const char *const *condNames = c._sex == FEMALE ? Res.CONDITION_NAMES_F : Res.CONDITION_NAMES_M;
		int n = 0;
		for (int i = 0; i < NO_CONDITION; ++i) {
			if (!c._conditions[i])
				continue;
			const int cx = rx + (n % 2) * 110, cy = y + (n / 2) * 18;
			if (cy < P.bottom - 120)
				HiRes::drawText(_out, fSmall, cx, cy, HiRes::fitText(fSmall, condNames[i], 104), BAD_R, BAD_G, BAD_B, false);
			++n;
		}
		if (!n)
			HiRes::drawText(_out, fSmall, rx, y, condNames[NO_CONDITION], OK_R, OK_G, OK_B, false);
		cellZone(Common::Rect(rx - 6, top - 4, P.right - 20, MIN(y + MAX(1, (n + 1) / 2) * 18, P.bottom - 118)), 19);
	}

	// Experience, age, skills and awards
	y = P.bottom - 112;
	HiRes::fillRect(_out, Common::Rect(P.left + 20, y - 8, P.right - 20, y - 7), 150, 110, 60);
	const int cw = (P.width() - 56) / 4;
	struct InfoCell { const char *label; int cell; Common::String value, sub; };
	const int age = c.getAge(), baseAge = c.getAge(true);
	const InfoCell cells[4] = {
		{ "Experience", 15, Common::String::format("%u", c.getCurrentExperience()),
			canLevel ? Common::String("Can train") : Common::String::format("Next %u", c.nextExperienceLevel()) },
		{ "Age", 7, Common::String::format("%d", age), age != baseAge ? Common::String::format("Base %d", baseAge) : Common::String() },
		{ "Skills", 13, Common::String::format("%d", c.getNumSkills()), Common::String() },
		{ "Awards", 14, Common::String::format("%d", c.getNumAwards()), Common::String() }
	};
	for (int i = 0; i < 4; ++i) {
		const int cx = P.left + 28 + i * cw;
		cellZone(Common::Rect(cx - 8, y, cx + cw - 12, y + 52), cells[i].cell);
		HiRes::drawText(_out, fHead, cx, y + 6, cells[i].label, HEAD_R, HEAD_G, HEAD_B, false);
		HiRes::drawText(_out, fTitle, cx, y + 24, cells[i].value, INK_R, INK_G, INK_B, false);
		if (!cells[i].sub.empty())
			HiRes::drawText(_out, fSmall, cx + HiRes::textWidth(fTitle, cells[i].value) + 10, y + 32, cells[i].sub,
				(i == 0 && canLevel) ? BLUE_R : 110, (i == 0 && canLevel) ? BLUE_G : 84, (i == 0 && canLevel) ? BLUE_B : 56, false);
	}

	// Buttons
	y = P.bottom - 52;
	struct SheetButton { const char *label; int tx, ty; };
	static const SheetButton BUTTONS[4] = { { "Items", 297, 21 }, { "Quick ref", 297, 53 }, { "Exchange", 297, 85 }, { "Exit", 297, 117 } };
	const bool down = _mouseDown;
	for (int i = 0; i < 4; ++i) {
		const Common::Rect b(P.left + 28 + i * cw, y, P.left + 28 + i * cw + cw - 24, y + 36);
		const bool over = b.contains(_mouse);
		const int sh = over ? (down ? -26 : 18) : 0;
		HiRes::fillRect(_out, b, 70 + sh, 46 + sh, 24 + sh);
		HiRes::frameRect(_out, b, 220, 170, 70, 255, 2);
		HiRes::drawTextCentered(_out, fHead, b.left + b.width() / 2, b.top + 9, BUTTONS[i].label, 255, 236, 170);
		zone(b, -1, BUTTONS[i].tx, BUTTONS[i].ty);
	}
}

} // End of namespace Xeen
} // End of namespace MM

namespace MM {
namespace Xeen {

bool Screen::createWanted() {
	return _hires && _art.hasPack() && _art.image("screens/create_bg.png") != nullptr;
}

void Screen::renderCreate() {
	const HiImage *bg = _art.image("screens/create_bg.png");
	HiRes::blit(_out, *bg, 0, 0);
	_hiZones.clear();
	const HiFont *fTitle = hf("b18"), *fName = hf("b15"), *fSmall = hf("r12"), *fBig = hf("b18");
	const HiCreate &c = _create;

	// A button picture from create.icn, pressed while the mouse holds it
	auto frameImg = [&](int frame) -> const HiImage * {
		Common::Point off;
		return artFrame("create.icn", frame, off);
	};
	auto zone = [&](const Common::Rect &r, int ox, int oy) {
		HudZone z;
		z._rect = r;
		z._target = Common::Point(ox, oy);
		_hiZones.push_back(z);
	};
	auto button = [&](const Common::Rect &r, int frame, bool lit) {
		const bool over = r.contains(_mouse);
		const HiImage *img = frameImg(frame + ((over && _mouseDown) || lit ? 1 : 0));
		if (!img)
			img = frameImg(frame);
		if (img)
			HiRes::blit(_out, *img, r.left, r.top);
		if (over)
			HiRes::frameRect(_out, Common::Rect(r.left + 8, r.top + 6, r.right - 8, r.bottom - 6), 255, 236, 150, 255, 2);
	};

	HiRes::drawTextCentered(_out, fTitle, 640, 26, "Create Character", 236, 200, 120);

	// Portrait and counter
	if (c._char)
		drawFaceArt(*c._char, 56, 76, 200);
	HiRes::drawTextCentered(_out, fSmall, 156, 304, Common::String::format("%d / %d", c._index + 1, c._total), 170, 170, 180);

	const Common::Rect up(272, 76, 368, 156), down(272, 180, 368, 260);
	button(up, 6, false);
	button(down, 8, false);
	zone(up, 98, 108);
	zone(down, 98, 130);

	HiRes::drawText(_out, fName, 384, 92, "Race", 236, 200, 120);
	HiRes::drawText(_out, fName, 460, 92, Res.RACE_NAMES[c._race], 240, 240, 240);
	HiRes::drawText(_out, fName, 384, 126, "Sex", 236, 200, 120);
	HiRes::drawText(_out, fName, 460, 126, Res.SEX_NAMES[c._sex], 240, 240, 240);
	HiRes::drawText(_out, fName, 384, 160, "Class", 236, 200, 120);
	if (c._sel >= 0)
		HiRes::drawText(_out, fName, 460, 160, Res.CLASS_NAMES[c._sel], 240, 240, 240);

	// Roll, Create and Exit
	const Common::Rect roll(372, 214, 468, 294), create(468, 214, 564, 294), exitR(564, 214, 660, 294);
	button(roll, 0, false);
	button(create, 2, false);
	button(exitR, 4, false);
	zone(roll, 144, 108);
	zone(create, 144, 138);
	zone(exitR, 144, 168);
	const struct { const Common::Rect *r; const char *label; } labels[3] = { { &roll, "Roll" }, { &create, "Create" }, { &exitR, "ESC" } };
	for (int i = 0; i < 3; ++i) {
		const Common::String l = labels[i].label;
		const int w = HiRes::textWidth(fSmall, l);
		const int x = labels[i].r->left + labels[i].r->width() / 2 - w / 2;
		const Common::String first(l.c_str(), 1);
		HiRes::drawText(_out, fSmall, x, 318, first, 210, 64, 48);
		HiRes::drawText(_out, fSmall, x + HiRes::textWidth(fSmall, first), 318, Common::String(l.c_str() + 1), 236, 200, 120);
	}

	// The dice in their tray
	const Common::Rect tray(50, 366, 658, 698);
	if (const HiImage *trayImg = _art.image("sprites/x/dice.vga/07.png"))
		HiRes::blit(_out, *trayImg, tray.left, tray.top);
	for (int i = 0; i < 3; ++i) {
		Common::Point off;
		const HiImage *d = artFrame("dice.vga", c._diceFrame[i] % 7, off);
		if (!d)
			continue;
		const int x = tray.left + (c._dicePos[i].x - 12) * 608 / 151;
		const int y = tray.top + (c._dicePos[i].y - 11) * 332 / 82;
		HiRes::blitCell(_out, *d, Common::Rect(0, 0, d->width(), d->height()), x, y);
	}

	// Attributes
	for (int i = 0; i < 7; ++i) {
		const Common::Rect r(696, 69 + 90 * i, 792, 149 + 90 * i);
		const HiImage *img = frameImg(10 + 2 * i + (c._swap == i || (r.contains(_mouse) && _mouseDown) ? 1 : 0));
		if (img)
			HiRes::blit(_out, *img, r.left, r.top);
		zone(r, 180, 29 + 24 * i);
		HiRes::drawText(_out, fName, 804, 84 + 90 * i, Res.STAT_NAMES[i], 236, 200, 120);
		HiRes::drawText(_out, fBig, 804, 112 + 90 * i, Common::String::format("%d", c._attr[i]), 250, 250, 250);
	}

	// Classes
	for (int i = 0; i < 10; ++i) {
		const Common::Rect row(968, 68 + 42 * i, 1236, 110 + 42 * i);
		if (c._sel == i) {
			HiRes::fillRect(_out, row, 236, 190, 90, 70);
			HiRes::frameRect(_out, row, 236, 190, 90, 200, 1);
		}
		const HiImage *img = frameImg(24 + 2 * i + (c._sel == i ? 1 : 0));
		if (img)
			HiRes::blit(_out, *img, 976, 70 + 42 * i);
		const int v = c._allowed[i] ? (c._sel == i ? 255 : 245) : 115;
		HiRes::drawText(_out, fName, 1040, 82 + 42 * i, Res.CLASS_NAMES[i], v, c._allowed[i] ? (c._sel == i ? 220 : 245) : 115, c._allowed[i] ? (c._sel == i ? 120 : 245) : 120);
		zone(row, 233, 24 + 11 * i);
	}

	// Skills of the selected class and the race
	HiRes::drawTextCentered(_out, fName, 1102, 530, "Skills", 236, 200, 120);
	int ly = 562;
	if (c._sel >= 0 && Res.NEW_CHAR_SKILLS[c._sel] >= 0) {
		HiRes::drawText(_out, fSmall, 980, ly, Res.SKILL_NAMES[Res.NEW_CHAR_SKILLS[c._sel]], 240, 240, 240);
		ly += 24;
	}
	if (Res.NEW_CHAR_RACE_SKILLS[c._race] >= 0)
		HiRes::drawText(_out, fSmall, 980, ly, Res.SKILL_NAMES[Res.NEW_CHAR_RACE_SKILLS[c._race]], 240, 240, 240);

	// Windows of the dialog (name entry, attribute swap) stand over the screen
	if (!_overlays.empty()) {
		HiRes::fillRect(_out, Common::Rect(0, 0, HI_WIDTH, HI_HEIGHT), 0, 0, 0, 130);
		hudOverlays(Common::Rect(0, 0, HI_WIDTH, HI_HEIGHT));
	}
}

} // End of namespace Xeen
} // End of namespace MM
