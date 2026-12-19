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


#include "mm/xeen/dialogs/dialogs_journal.h"
#include "mm/xeen/party.h"
#include "mm/xeen/resources.h"
#include "mm/xeen/screen.h"
#include "mm/xeen/xeen.h"

namespace MM {
namespace Xeen {

void JournalDialog::show(XeenEngine *vm) {
	JournalDialog *dlg = new JournalDialog(vm);
	dlg->execute();
	delete dlg;
}

void JournalDialog::execute() {
	EventsManager &events = *_vm->_events;
	Party &party = *_vm->_party;
	Screen &screen = *_vm->_screen;

	int sel = party._journal.empty() ? 0 : (int)party._journal.size() - 1;
	int tab = 0;
	bool done = false;
	while (!_vm->shouldExit() && !done) {
		screen._hudJournalActive = true;
		screen._hudJournalSel = sel;
		screen._hudJournalTab = tab;

		_buttonValue = 0;
		while (!_vm->shouldExit() && !_buttonValue) {
			events.pollEventsAndWait();
			checkEvents(_vm);
		}

		const int count = (int)party._journal.size();
		switch (_buttonValue & 0xffff) {
		case Common::KEYCODE_ESCAPE:
		case Common::KEYCODE_j:
		case Common::KEYCODE_RETURN:
			done = true;
			break;
		case Common::KEYCODE_TAB:
			tab = 1 - tab;
			break;
		case Common::KEYCODE_UP:
		case Common::KEYCODE_KP8:
			if (count)
				sel = (sel + count - 1) % count;
			break;
		case Common::KEYCODE_DOWN:
		case Common::KEYCODE_KP2:
			if (count)
				sel = (sel + 1) % count;
			break;
		case Common::KEYCODE_PAGEUP:
			sel = MAX(sel - 10, 0);
			break;
		case Common::KEYCODE_PAGEDOWN:
			sel = MAX(MIN(sel + 10, count - 1), 0);
			break;
		case Common::KEYCODE_HOME:
			sel = 0;
			break;
		case Common::KEYCODE_END:
			sel = MAX(count - 1, 0);
			break;
		default:
			break;
		}
	}

	screen._hudJournalActive = false;
}

} // End of namespace Xeen
} // End of namespace MM
