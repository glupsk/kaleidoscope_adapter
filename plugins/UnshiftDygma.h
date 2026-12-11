/* -*- mode: c++ -*-
 * Kaleidoscope-UnshiftDygma -- shifted keys type unshifted while Shift is held
 *
 * This program is free software: you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free Software
 * Foundation, version 3.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
 * details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program. If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include "kaleidoscope/Runtime.h"

namespace kaleidoscope {
namespace plugin {

/* A key that carries Shift in the keymap, such as Shift+1 for "!", types its
 * unshifted character ("1") while a Shift key is held. This is Kaleidoscope's
 * TopsyTurvy for the shifted keys Bazecor sets.
 *
 * Registered LAST, so that it sees Shift as Qukeys and Superkeys hand it out
 * and drops Shift from the report after every other plugin is done. Every
 * step is idempotent, so the Superkeys timeline's double delivery is harmless.
 *
 * Only keys whose keymap entry carries Shift count: Shift added by Autoshift
 * or CapsWord is left alone. Like TopsyTurvy, it applies while the shifted
 * key is the last key pressed; a key pressed after it gets Shift again. */
class UnshiftDygma : public kaleidoscope::Plugin {
 public:
  UnshiftDygma(void) {}

  EventHandlerResult onKeyswitchEvent(Key &mapped_key, KeyAddr key_addr, uint8_t key_state);
  EventHandlerResult beforeReportingState();

 private:
  bool shift_held_ = false;   /* a Shift key was down in the last cycle */
  bool shift_seen_ = false;   /* a Shift key is down in this cycle so far */
  bool unshift_ = false;      /* drop Shift from this cycle's report... */
  KeyAddr unshift_addr_;      /* ...for this key, if still the last pressed */
  KeyAddr last_pressed_;      /* the last non-modifier key pressed */
};

}
}

extern kaleidoscope::plugin::UnshiftDygma Unshift;
