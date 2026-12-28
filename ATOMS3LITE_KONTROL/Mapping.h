#pragma once
#include <stdint.h>
#include <string.h>

struct Stroke {
  uint8_t mods, key, second = 0, third = 0;
  uint8_t hold = 50;
};

// USB keyboard usages, US layout. Keep the Cardputer's one-byte protocol.
inline Stroke mapKey(uint8_t c) {
  constexpr uint8_t ctrl = KEYBOARD_MODIFIER_LEFTCTRL;
  constexpr uint8_t alt = KEYBOARD_MODIFIER_LEFTALT;
  constexpr uint8_t shift = KEYBOARD_MODIFIER_LEFTSHIFT;
  switch (c) {
    case '/': return {0, HID_KEY_ARROW_RIGHT};
    case ',': return {0, HID_KEY_ARROW_LEFT};
    case '.': return {0, HID_KEY_ARROW_DOWN};
    case ';': return {0, HID_KEY_ARROW_UP};
    case 'm': return {ctrl, HID_KEY_M, 0, 0, 100};
    case 'k': return {ctrl, HID_KEY_S, 0, 0, 100};
    case 'l': return {ctrl, HID_KEY_R, 0, 0, 100};
    case 'x': return {ctrl, HID_KEY_F, 0, 0, 100};
    case 'j': case ' ': return {0, HID_KEY_SPACE};
    case 'w': return {0, HID_KEY_Q};
    case 'e': return {0, HID_KEY_W};
    case 'r': return {0, HID_KEY_E};
    case '`': case '\'': return {0, HID_KEY_ESCAPE};
    case '\\': return {0, HID_KEY_F1};
    case 'h': return {0, HID_KEY_F12};
    case 'f': return {0, HID_KEY_F2};
    case 'v': return {0, HID_KEY_F3};
    case 'q': return {shift, HID_KEY_8};
    case 'z': return {0, HID_KEY_1, HID_KEY_2, HID_KEY_3};
  }
  if (!c || c >= 128) return {};
  constexpr char mute[] = "7890-=";
  constexpr char solo[] = "uiop[]";
  if (const char *p = strchr(mute, c)) return {ctrl | alt, uint8_t(HID_KEY_1 + (p - mute)), 0, 0, 10};
  if (const char *p = strchr(solo, c)) return {alt, uint8_t(HID_KEY_1 + (p - solo)), 0, 0, 10};
  // Includes a/s/d, Enter and Backspace.
  static const uint8_t ascii[128][2] = {HID_ASCII_TO_KEYCODE};
  return {uint8_t(ascii[c][0] ? shift : 0), ascii[c][1]};
}
