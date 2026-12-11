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

#include "UnshiftDygma.h"

#include "kaleidoscope/keyswitch_state.h"
#include "kaleidoscope/layers.h"

namespace kaleidoscope {
namespace plugin {

static bool isPlainKey(Key key) {
  return !(key.getFlags() & (SYNTHETIC | RESERVED));
}

static bool isShiftKey(Key key) {
  return isPlainKey(key) &&
         (key.getKeyCode() == Key_LeftShift.getKeyCode() ||
          key.getKeyCode() == Key_RightShift.getKeyCode());
}

static bool isModifierKey(Key key) {
  return isPlainKey(key) &&
         key.getKeyCode() >= HID_KEYBOARD_FIRST_MODIFIER &&
         key.getKeyCode() <= HID_KEYBOARD_LAST_MODIFIER;
}

EventHandlerResult UnshiftDygma::onKeyswitchEvent(Key &mapped_key, KeyAddr key_addr, uint8_t key_state) {
  if (isShiftKey(mapped_key)) {
    if (keyIsPressed(key_state))
      shift_seen_ = true;
    return EventHandlerResult::OK;
  }

  if (keyToggledOn(key_state) && !isModifierKey(mapped_key))
    last_pressed_ = key_addr;

  if (!isPlainKey(mapped_key) || !(mapped_key.getFlags() & SHIFT_HELD))
    return EventHandlerResult::OK;

  /* Shift that Autoshift or CapsWord put on the key is not the keymap's. */
  Key keymap_key = Layer.lookup(key_addr);
  if (!isPlainKey(keymap_key) || !(keymap_key.getFlags() & SHIFT_HELD))
    return EventHandlerResult::OK;

  if (!shift_held_ && !shift_seen_)
    return EventHandlerResult::OK;

  /* Dropping the flag on the release too keeps releaseKey() from taking the
   * held Shift out of the report. */
  mapped_key.setFlags(mapped_key.getFlags() & ~SHIFT_HELD);

  if (keyIsPressed(key_state)) {
    unshift_ = true;
    unshift_addr_ = key_addr;
  }

  return EventHandlerResult::OK;
}

EventHandlerResult UnshiftDygma::beforeReportingState() {
  /* Checked here, not at the event: the Superkeys timeline delivers keys it
   * held back in its own beforeReportingState(), so a key pressed after the
   * shifted one may only now have arrived. */
  if (unshift_ && unshift_addr_ == last_pressed_) {
    Runtime.hid().keyboard().releaseRawKey(Key_LeftShift);
    Runtime.hid().keyboard().releaseRawKey(Key_RightShift);
  }
  unshift_ = false;
  shift_held_ = shift_seen_;
  shift_seen_ = false;
  return EventHandlerResult::OK;
}

}
}

kaleidoscope::plugin::UnshiftDygma Unshift;
