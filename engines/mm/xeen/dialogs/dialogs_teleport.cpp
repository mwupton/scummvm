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


#include "mm/xeen/dialogs/dialogs_teleport.h"
#include "mm/xeen/party.h"
#include "mm/xeen/resources.h"
#include "mm/xeen/screen.h"
#include "mm/xeen/xeen.h"

namespace MM {
namespace Xeen {

bool TeleportDialog::show(XeenEngine *vm) {
	TeleportDialog *dlg = new TeleportDialog(vm);
	bool result = dlg->execute();
	delete dlg;

	return result;
}

bool TeleportDialog::execute() {
	EventsManager &events = *_vm->_events;
	Map &map = *_vm->_map;
	Party &party = *_vm->_party;
	Screen &screen = *_vm->_screen;

	if (party._visitedPlaces.empty()) {
		ErrorScroll::show(_vm, "You haven't visited\nanywhere yet.");
		return false;
	}

	// Start with the current location selected
	int sel = 0;
	for (uint i = 0; i < party._visitedPlaces.size(); ++i) {
		if (party._visitedPlaces[i]._mazeId == party._mazeId && party._visitedPlaces[i]._ccNum == map._loadCcNum)
			sel = i;
	}

	const int count = (int)party._visitedPlaces.size();
	bool moved = false;
	bool done = false;
	while (!_vm->shouldExit() && !done) {
		screen._hudTeleportActive = true;
		screen._hudTeleportSel = sel;

		_buttonValue = 0;
		while (!_vm->shouldExit() && !_buttonValue) {
			events.pollEventsAndWait();
			checkEvents(_vm);
		}

		switch (_buttonValue & 0xffff) {
		case Common::KEYCODE_ESCAPE:
		case Common::KEYCODE_t:
			done = true;
			break;
		case Common::KEYCODE_UP:
		case Common::KEYCODE_KP8:
			sel = (sel + count - 1) % count;
			break;
		case Common::KEYCODE_DOWN:
		case Common::KEYCODE_KP2:
			sel = (sel + 1) % count;
			break;
		case Common::KEYCODE_PAGEUP:
			sel = MAX(sel - 10, 0);
			break;
		case Common::KEYCODE_PAGEDOWN:
			sel = MIN(sel + 10, count - 1);
			break;
		case Common::KEYCODE_HOME:
			sel = 0;
			break;
		case Common::KEYCODE_END:
			sel = count - 1;
			break;
		case Common::KEYCODE_RETURN:
		case Common::KEYCODE_KP_ENTER:
		case Common::KEYCODE_SPACE:
			travelTo(party._visitedPlaces[sel]);
			moved = true;
			done = true;
			break;
		default:
			break;
		}
	}

	screen._hudTeleportActive = false;
	return moved;
}

void TeleportDialog::travelTo(const VisitedPlace &place) {
	EventsManager &events = *_vm->_events;
	Map &map = *_vm->_map;
	Party &party = *_vm->_party;

	if (place._mazeId != party._mazeId || place._ccNum != map._loadCcNum) {
		map._loadCcNum = place._ccNum;
		map.load(place._mazeId);
	}

	party._mazePosition = place._pos;
	party._mazeDirection = (Direction)place._direction;
	party._stepped = true;
	events.clearEvents();
}

} // End of namespace Xeen
} // End of namespace MM
