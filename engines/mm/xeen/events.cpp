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

#ifdef EMSCRIPTEN
#define FORBIDDEN_SYMBOL_ALLOW_ALL
#endif

#include "common/scummsys.h"
#include "graphics/cursorman.h"
#include "common/events.h"
#include "common/endian.h"
#include "engines/util.h"
#include "mm/xeen/xeen.h"
#include "mm/xeen/events.h"
#include "mm/xeen/screen.h"
#include "mm/xeen/hires.h"

#ifdef EMSCRIPTEN
#include <emscripten.h>
#endif

namespace MM {
namespace Xeen {

EventsManager::EventsManager(XeenEngine *vm) : _vm(vm), _playTime(0), _gameCounter(0),
		_frameCounter(0), _priorFrameCounterTime(0), _priorScreenRefreshTime(0),
		_mousePressed(false), _sprites("mouse.icn") {
	Common::fill(&_gameCounters[0], &_gameCounters[6], 0);
}

EventsManager::~EventsManager() {
}

void EventsManager::setCursor(int cursorId) {
	if (cursorId == 0 && _vm->_screen && _vm->_screen->isHires()) {
		// The redrawn pointer, about 24x29 pixels with its tip at the top left
		Common::Point off;
		const HiImage *img = _vm->_screen->cursorArt(off);
		if (img && img->isValid()) {
			const int w = 24, h = 29;
			const HiImage::Level &lv = img->_lv[0];
			Graphics::ManagedSurface surf(w, h, Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24));
			for (int y = 0; y < h; ++y) {
				uint32 *d = (uint32 *)surf.getBasePtr(0, y);
				const int y0 = y * lv._h / h, y1 = MAX(y0 + 1, (y + 1) * lv._h / h);
				for (int x = 0; x < w; ++x) {
					const int x0 = x * lv._w / w, x1 = MAX(x0 + 1, (x + 1) * lv._w / w);
					uint32 a = 0, r = 0, g = 0, b = 0, n = 0;
					for (int sy = y0; sy < y1; ++sy)
						for (int sx = x0; sx < x1; ++sx) {
							const uint32 v = lv._px[sy * lv._w + sx];
							a += v >> 24; r += (v >> 16) & 255; g += (v >> 8) & 255; b += v & 255;
							++n;
						}
					// The picture is premultiplied; the cursor wants straight alpha
					a /= n;
					r /= n; g /= n; b /= n;
					if (a) {
						r = MIN<uint32>(255, r * 255 / a);
						g = MIN<uint32>(255, g * 255 / a);
						b = MIN<uint32>(255, b * 255 / a);
					}
					d[x] = (a << 24) | (r << 16) | (g << 8) | b;
				}
			}
			CursorMan.replaceCursor(surf, 0, 0, 0);
			showCursor();
			return;
		}
	}
	XSurface cursor;
	_sprites.draw(cursor, cursorId, Common::Point(0, 0), SPRFLAG_RESIZE);

	CursorMan.replaceCursor(cursor, 0, 0, 0);
	showCursor();
}

void EventsManager::showCursor() {
	CursorMan.showMouse(true);
}

void EventsManager::hideCursor() {
	CursorMan.showMouse(false);
}

bool EventsManager::isCursorVisible() {
	return CursorMan.isVisible();
}

void EventsManager::pollEvents() {
#ifdef EMSCRIPTEN
	// Tell the web page when a fight starts or ends so it can show the matching touch buttons
	static int lastMode = -1;
	// Mode for the web page's touch buttons: 0 explore, 1 fight, 2 map, 3 yes/no, 4 press to continue
	int webMode = (_vm->_mode == MODE_COMBAT) ? 1 : 0;
	if (_vm->_screen && _vm->_screen->isMapActive())
		webMode = 2;
	else if (g_system->getMillis() < _webYesNo)
		webMode = 3;
	else if (g_system->getMillis() < _webWaitKey)
		webMode = 4;
	if (webMode != lastMode) {
		lastMode = webMode;
		EM_ASM({ if (window.parent && window.parent.xeenMode) window.parent.xeenMode($0); }, webMode);
	}
	// The page asks for a silent autosave when the phone is about to sleep, or on a timer
	if (EM_ASM_INT({ var w = window.parent; if (w && w.xeenAutosave) { w.xeenAutosave = 0; return 1; } return 0; })) {
		if (_vm->_mode == MODE_INTERACTIVE && _vm->canSaveAutosaveCurrently() && !_vm->_screen->isMapActive()) {
			_vm->saveGameState(_vm->getAutosaveSlot(), "Autosave", true);
			EM_ASM({ if (window.parent && window.parent.xeenSaved) window.parent.xeenSaved(); });
		}
	}
#endif
	uint32 timer = g_system->getMillis();

	if (timer >= (_priorScreenRefreshTime + SCREEN_UPDATE_TIME)) {
		// Refresh the screen at a higher frame rate than the game's own frame rate
		// to allow for more responsive mouse movement
		_priorScreenRefreshTime = timer;
		g_vm->_screen->update();
	}

	if (timer >= (_priorFrameCounterTime + GAME_FRAME_TIME)) {
		// Time to build up next game frame
		_priorFrameCounterTime = timer;
		nextFrame();
	}

	// Event handling
	Common::Event event;
	while (g_system->getEventManager()->pollEvent(event)) {
		switch (event.type) {
		case Common::EVENT_QUIT:
		case Common::EVENT_RETURN_TO_LAUNCHER:
			return;
		case Common::EVENT_KEYDOWN:
			if (!isModifierKey(event.kbd.keycode)) {
				_vm->_screen->noteKey(event.kbd);
				addEvent(event.kbd);
			}
			break;
		case Common::EVENT_MOUSEMOVE:
			_vm->_screen->setMouse(event.mouse, -1);
			_mousePos = _vm->_screen->mapMouse(event.mouse);
#ifdef USE_TTS
			_vm->_mouseMoved = true;
#endif
			break;
		case Common::EVENT_LBUTTONDOWN:
			_vm->_screen->setMouse(event.mouse, 1);
			if (_vm->_mode == MODE_INTERACTIVE || (_vm->_mode == MODE_COMBAT && _vm->_screen->isHires())) {
				// Extra action buttons in the bottom bar
				Common::KeyState key;
				if (_vm->_screen->hudButtonAt(event.mouse, key)) {
					_vm->_screen->noteKey(key);
					addEvent(key);
					return;
				}
			}
			_mousePos = _vm->_screen->mapMouse(event.mouse);
			_mousePressed = true;
			addEvent(true, false);
			return;
		case Common::EVENT_RBUTTONDOWN:
			_mousePos = _vm->_screen->mapMouse(event.mouse);
			_mousePressed = true;
			addEvent(false, true);
			return;
		case Common::EVENT_LBUTTONUP:
			_vm->_screen->setMouse(event.mouse, 0);
			// fall through
		case Common::EVENT_RBUTTONUP:
			_mousePressed = false;
			return;
		default:
 			break;
		}
	}
}

void EventsManager::pollEventsAndWait() {
	pollEvents();
	g_system->delayMillis(10);
}

void EventsManager::clearEvents() {
	_pendingEvents.clear();
	_mousePressed = false;
}

void EventsManager::debounceMouse() {
	while (_mousePressed && !_vm->shouldExit()) {
		pollEventsAndWait();
	}
}

void EventsManager::addEvent(const Common::KeyState &keyState) {
	if (_pendingEvents.size() < MAX_PENDING_EVENTS)
		_pendingEvents.push(PendingEvent(keyState));
}

void EventsManager::addEvent(bool leftButton, bool rightButton) {
	if (_pendingEvents.size() < MAX_PENDING_EVENTS)
		_pendingEvents.push(PendingEvent(leftButton, rightButton));
}


bool EventsManager::getEvent(PendingEvent &pe) {
	if (_pendingEvents.empty()) {
		return false;
	} else {
		pe = _pendingEvents.pop();
		return true;
	}
}

bool EventsManager::isKeyMousePressed() {
	bool result = isEventPending();
	debounceMouse();
	clearEvents();

	return result;
}

bool EventsManager::wait(uint numFrames, bool interruptable) {
	while (!_vm->shouldExit() && timeElapsed() < numFrames) {
		pollEventsAndWait();
		if (interruptable && isEventPending())
			return true;
	}

	return _vm->shouldExit();
}

void EventsManager::ipause(uint amount) {
	updateGameCounter();
	do {
		_vm->_interface->draw3d(true);
		pollEventsAndWait();
	} while (!_vm->shouldExit() && timeElapsed() < amount);
}

void EventsManager::ipause5(uint amount) {
	do {
		pollEventsAndWait();
	} while (!_vm->shouldExit() && timeElapsed5() < amount);
}

void EventsManager::waitForPressAnimated() {
	clearEvents();

	do {
		updateGameCounter();
		_vm->_interface->draw3d(true);

		while (!_vm->shouldExit() && timeElapsed() == 0) {
			_webWaitKey = g_system->getMillis() + 400;
			pollEventsAndWait();
		}
	} while (!_vm->shouldExit() && !isKeyMousePressed());

	clearEvents();
}

void EventsManager::waitForPress() {
	clearEvents();

	do {
		_webWaitKey = g_system->getMillis() + 400;
		pollEventsAndWait();
	} while (!_vm->shouldExit() && !isKeyMousePressed());

	clearEvents();
}

void EventsManager::nextFrame() {
	++_frameCounter;
	++_playTime;

	// Update the screen
	_vm->_screen->update();
}

bool EventsManager::isModifierKey(const Common::KeyCode &keycode) const {
	return keycode == Common::KEYCODE_LCTRL || keycode == Common::KEYCODE_LALT
		|| keycode == Common::KEYCODE_RCTRL || keycode == Common::KEYCODE_RALT
		|| keycode == Common::KEYCODE_LSHIFT || keycode == Common::KEYCODE_RSHIFT
		|| keycode == Common::KEYCODE_LSUPER || keycode == Common::KEYCODE_RSUPER
		|| keycode == Common::KEYCODE_CAPSLOCK || keycode == Common::KEYCODE_NUMLOCK
		|| keycode == Common::KEYCODE_SCROLLOCK;
}

} // End of namespace Xeen
} // End of namespace MM
