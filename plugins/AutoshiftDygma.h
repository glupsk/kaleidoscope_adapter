/* -*- mode: c++ -*-
 * Kaleidoscope-AutoshiftDygma -- Autoshift key plugin for Dygma keyboards
 * Copyright (C) 2026 Dygma Lab S.L. www.dygma.com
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

#include "kbd_core.h"

#include "kaleidoscope/Runtime.h"
#include <Kaleidoscope-Ranges.h>

/* Keymap helper: AS(Key_A) is the autoshift flavour of Key_A. */
#define AS(k) Key(kaleidoscope::ranges::AUTOSHIFT_FIRST + (k).getKeyCode())

/* Keymap helper: AS_SHIFTED(Key_1) taps Shift+1 ("!") and holds a plain 1. It
 * uses Kaleidoscope's TopsyTurvy range, TT_FIRST + keyCode, which nothing else
 * in this firmware uses. Bazecor has no picker for it: enter the number as a
 * custom keycode. */
#define AS_SHIFTED(k) Key(kaleidoscope::ranges::TT_FIRST + (k).getKeyCode())

namespace kaleidoscope {
namespace plugin {

/* An Autoshift key taps its base character and, when held past the timeout,
 * emits the shifted one. Keymap encoding is `ranges::AUTOSHIFT_FIRST + keyCode`
 * where keyCode is a bare HID code in AUTOSHIFT_KEYCODE_MIN..MAX.
 *
 * A shifted Autoshift key, `ranges::TT_FIRST + keyCode`, is the same with Shift
 * the other way round: its tap carries Shift and its hold does not.
 *
 * The plugin is registered BEFORE keyRoleManager and consumes its own range, so
 * these events never enter the Qukeys queue nor the SuperKeys timeline, which
 * keeps it clear of both delay stages and of the timeline's double delivery.
 * The cost of that placement is that Qukeys/SuperKeys cannot see the key
 * either -- see the hasPendingRoleKey() bypass in onKeyswitchEvent().
 */
class AutoshiftDygma : public kaleidoscope::Plugin {
 public:
  typedef struct PACK
  {
      /* How long the key must be held to produce the shifted character. */
      uint16_t hold_timeout_ms;

      /* 0 disables the feature; keys then always emit their base character. */
      uint8_t  enabled;

      uint8_t  reserved;

  } autoshift_config_t;

 public:
  AutoshiftDygma(void) {}

  EventHandlerResult onKeyswitchEvent(Key &mapped_key, KeyAddr key_addr, uint8_t key_state);
  EventHandlerResult beforeEachCycle();
  EventHandlerResult beforeReportingState();
  EventHandlerResult onFocusEvent(const char *command);
  EventHandlerResult onSetup();

  /* Only keys with a distinct shifted form are eligible: letters, digits and
   * punctuation. Modifiers, F-keys, navigation and every SYNTHETIC/RESERVED
   * code (layers, macros, LED, mouse, overlay) are rejected. */
  static constexpr uint8_t AUTOSHIFT_KEYCODE_MIN = 0x04;
  static constexpr uint8_t AUTOSHIFT_KEYCODE_MAX = 0x38;

  static constexpr uint16_t DEFAULT_HOLD_TIMEOUT_MS = 175;
  static constexpr uint16_t MIN_HOLD_TIMEOUT_MS     = 50;
  static constexpr uint16_t MAX_HOLD_TIMEOUT_MS     = 2000;

 private:
  enum class State : uint8_t {
    IDLE,      /* nothing pending */
    WAITING,   /* key held, tap/hold not decided yet */
    HOLDING,   /* timeout elapsed, emitting the shifted form */
  };

  State    state_        = State::IDLE;
  KeyAddr  pending_addr_;   /* default-constructed to the invalid address */
  uint8_t  pending_kc_   = 0;
  bool     pending_shifted_ = false;   /* a shifted Autoshift key: tap with Shift */
  uint32_t start_time_   = 0;

  /* One bit per key address: "this key was let through as a plain key because
   * something was pending, or a modifier was held, when it was pressed".
   *
   * The decision has to outlive the press event itself. Qukeys swallows the
   * key into its queue and replays it later WITHOUT the INJECTED flag, and its
   * isQukey() re-reads the raw keymap rather than the live composite cache --
   * so the replay arrives as a fresh toggle-on carrying the original
   * AUTOSHIFT_* code, at a moment when nothing is pending any more. Deciding
   * again there would retain the key and turn Ctrl+A into Ctrl+Shift+A. The
   * bit is only cleared there when every qukey the key waited behind turned
   * out to be a tap and no modifier is held -- or, for a key the SuperKeys
   * timeline held back, when the timeline presses it (claimHeldBackKey()).
   *
   * Sized for the largest Dygma matrix rather than the current one, so the
   * plugin is board-independent. Stale bits are harmless: every genuine
   * physical press re-decides. */
  static constexpr uint8_t MAX_TRACKED_KEYS = 128;
  uint8_t  bypassed_[MAX_TRACKED_KEYS / 8] = {0};

  bool isBypassed(KeyAddr key_addr) const { return keyBit(bypassed_, key_addr); }
  void setBypassed(KeyAddr key_addr, bool bypassed) { setKeyBit(bypassed_, key_addr, bypassed); }

  /* One bit per key address: "this key's tap was emitted by rollover while the
   * key was still down". Its events are swallowed until it is physically
   * released.
   *
   * One bit per key, not a single address: in a fast roll every retained key
   * is resolved by the next one, so several resolved keys can be down at once.
   * With a single address, the third key of "mou" overwrote the first. The
   * held events of "m" then got through as the plain key that emitTap() had
   * cached for its address, and "mou" came out as "momu". */
  uint8_t  resolved_[MAX_TRACKED_KEYS / 8] = {0};

  bool isResolved(KeyAddr key_addr) const { return keyBit(resolved_, key_addr); }
  void setResolved(KeyAddr key_addr, bool resolved) { setKeyBit(resolved_, key_addr, resolved); }

  /* One bit per key address: "this plugin let the key's press or hold go on
   * down the chain", for this cycle and for the previous one. The previous
   * cycle's bits stand for the report the host has now: the keys we swallow
   * are not in it, and neither are the keys a plugin ahead of us holds back,
   * since their events never reach us. */
  uint8_t  let_through_this_cycle_[MAX_TRACKED_KEYS / 8] = {0};
  uint8_t  let_through_last_cycle_[MAX_TRACKED_KEYS / 8] = {0};

  static bool keyBit(const uint8_t *bits, KeyAddr key_addr) {
    if (!key_addr.isValid()) return false;
    uint8_t offset = key_addr.toInt();
    if (offset >= MAX_TRACKED_KEYS) return false;
    return (bits[offset >> 3] & (1 << (offset & 7))) != 0;
  }

  static void setKeyBit(uint8_t *bits, KeyAddr key_addr, bool value) {
    if (!key_addr.isValid()) return;
    uint8_t offset = key_addr.toInt();
    if (offset >= MAX_TRACKED_KEYS) return;
    if (value) {
      bits[offset >> 3] |= (1 << (offset & 7));
    } else {
      bits[offset >> 3] &= ~(1 << (offset & 7));
    }
  }

  const autoshift_config_t * p_autoshift_config = nullptr;

  /* The event handling proper. onKeyswitchEvent() wraps it to note which keys
   * go on down the chain. */
  EventHandlerResult processKeyswitchEvent(Key &mapped_key, KeyAddr key_addr, uint8_t key_state);

  /* Emits the unshifted character as a complete press/release pair within the
   * current cycle. `interrupting_addr` is the key whose press resolved the tap
   * by rollover, if any. */
  void emitTap(KeyAddr interrupting_addr = KeyAddr());

  /* Is the key in the report the host has now, and in this cycle's last
   * report too? */
  bool isInHostReport(KeyAddr key_addr);

  /* Does the host have a modifier key down: Ctrl, Shift, Alt or GUI? */
  bool isModifierHeld(void);

  /* Adds to the report every key that was in the last report and is still
   * held, ahead of a mid-scan sendReport(). Leaves out `interrupting_addr`. */
  void pressHeldKeys(KeyAddr interrupting_addr);

  /* When a press Qukeys is replaying really happened. */
  uint32_t replayedPressTime(void);

  /* On the SuperKeys timeline's injected press of a key it held back: takes
   * the key back and retains it, if we let it through only because a
   * superkey was undecided. Returns true when it did. */
  bool claimHeldBackKey(Key &mapped_key, KeyAddr key_addr);

  /* Adds to the report the modifiers of every active one-shot, sticky ones
   * included, ahead of a mid-scan sendReport(). */
  void pressOneShotModifiers(void);

  /* Rewrites the event as the plain base key and lets it flow down the chain
   * as an ordinary key press. */
  void passThroughAsPlainKey(Key &mapped_key, KeyAddr key_addr,
                             uint8_t keycode, bool shifted, uint8_t key_state);

  static bool isValidKeycode(uint8_t keycode) {
    return (keycode >= AUTOSHIFT_KEYCODE_MIN) && (keycode <= AUTOSHIFT_KEYCODE_MAX);
  }

  void cfgmem_hold_timeout_save( uint16_t hold_timeout_ms );
  void cfgmem_enabled_save( uint8_t enabled );

  /* ----------------------------------------------------------------------
   * Diagnostics
   *
   * These counters are reported by the `autoshift.state` Focus command. The
   * plugins have no usable logging channel of their own -- NRF_LOG is only
   * wired up in mainSonsei.cpp, and reading RTT is impractical during normal
   * use -- so Focus is how we answer "did the firmware even see this key?".
   *
   * Press a key, then read autoshift.state: if `seen` did not move, the key
   * never reached the plugin and the problem is in the keymap or the firmware
   * build, not in the plugin logic.
   * -------------------------------------------------------------------- */
  uint16_t debug_seen_     = 0;  /* events with an AUTOSHIFT_* code       */
  uint16_t debug_taps_     = 0;  /* resolved as a tap                     */
  uint16_t debug_holds_    = 0;  /* resolved as a hold (shifted)          */
  uint16_t debug_bypassed_ = 0;  /* let through: pending or modifier held */
  uint16_t debug_degraded_ = 0;  /* let through: invalid/disabled/capsword */
};

}
}

extern kaleidoscope::plugin::AutoshiftDygma Autoshift;
