// ATOMS3 Lite standalone receiver. Use TinyUSB with CDC, MSC and DFU disabled.
#include <USB.h>
#include <esp32-hal-tinyusb.h>
#include <tusb.h>

#include <atomic>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include "Mapping.h"

#if ARDUINO_USB_MODE || ARDUINO_USB_CDC_ON_BOOT || ARDUINO_USB_MSC_ON_BOOT || ARDUINO_USB_DFU_ON_BOOT
#error "Select USB-OTG (TinyUSB) and disable CDC, MSC and DFU on boot."
#endif

// Keyboard report descriptor from the project's TEENSY_LC.ino.hex.
static const uint8_t reportDesc[] = {
  0x05,0x01,0x09,0x06,0xa1,0x01,0x75,0x01,0x95,0x08,0x05,0x07,0x19,0xe0,0x29,0xe7,
  0x15,0x00,0x25,0x01,0x81,0x02,0x95,0x01,0x75,0x08,0x81,0x03,0x95,0x05,0x75,0x01,
  0x05,0x08,0x19,0x01,0x29,0x05,0x91,0x02,0x95,0x01,0x75,0x03,0x91,0x03,0x95,0x06,
  0x75,0x08,0x15,0x00,0x25,0x7f,0x05,0x07,0x19,0x00,0x29,0x7f,0x81,0x00,0xc0
};
static uint8_t keys[8] = {};

static uint16_t loadKeyboard(uint8_t *dst, uint8_t *itf) {
  const uint8_t ep = tinyusb_get_free_in_endpoint();
  if (!ep) return 0;
  const uint8_t desc[] = {
    TUD_HID_DESCRIPTOR(*itf, 0, HID_ITF_PROTOCOL_KEYBOARD, sizeof(reportDesc),
                       uint8_t(0x80 | ep), 8, 1)
  };
  memcpy(dst, desc, sizeof(desc));
  ++*itf;
  return sizeof(desc);
}

extern "C" const uint8_t *tud_hid_descriptor_report_cb(uint8_t) { return reportDesc; }
extern "C" uint16_t tud_hid_get_report_cb(uint8_t, uint8_t, hid_report_type_t type,
                                           uint8_t *buf, uint16_t len) {
  if (type != HID_REPORT_TYPE_INPUT) return 0;
  if (len > sizeof(keys)) len = sizeof(keys);
  memcpy(buf, keys, len);
  return len;
}
// Accept keyboard LED updates over control endpoint zero.
extern "C" void tud_hid_set_report_cb(uint8_t, uint8_t, hid_report_type_t,
                                      const uint8_t *, uint16_t) {}

struct Command { uint32_t received; uint8_t key; };
static QueueHandle_t commands;
static std::atomic<bool> received{false};
// Last completed USB transport shortcut, not recorder or camera feedback.
static std::atomic<bool> recordTally{false};

extern "C" void tud_hid_report_complete_cb(uint8_t instance, const uint8_t *report, uint16_t len) {
  if (instance != 0 || len != sizeof(keys) || report[0] != KEYBOARD_MODIFIER_LEFTCTRL) return;
  if (report[2] == HID_KEY_R) recordTally = true;
  else if (report[2] == HID_KEY_S) recordTally = false;
}

constexpr int frontButton = 41;
static bool stealth = false;

// Return one reconnect request per hold. Short clicks toggle on release.
static bool pollButton(uint32_t now) {
  static bool raw, down, handled;
  static uint32_t changed, pressed;
  bool sample = digitalRead(frontButton) == LOW;
  if (sample != raw) {
    raw = sample;
    changed = now;
  }
  if (now - changed < 25) return false;
  if (raw != down) {
    down = raw;
    if (down) {
      pressed = changed;
      handled = false;
    } else if (!handled) {
      if (changed - pressed >= 3000) return true;
      stealth = !stealth;
    }
  }
  if (down && !handled && now - pressed >= 3000) {
    handled = true;
    return true;
  }
  return false;
}

static void statusLED(uint8_t r, uint8_t g, uint8_t b) {
  static uint32_t previous = 0xffffffff;
  if (stealth) r = g = b = 0;
  uint32_t color = (r << 16) | (g << 8) | b;
  if (color == previous) return;
  rgbLedWrite(35, r, g, b);
  previous = color;
}
static uint8_t localMAC[6];
// Optionally set to the Cardputer's Wi-Fi STA address. Zero accepts any sender.
static constexpr uint8_t senderMAC[6] = {};
static constexpr uint8_t anySender[6] = {};

static void receive(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (len != 1 || memcmp(info->des_addr, localMAC, 6)) return;
  if (memcmp(senderMAC, anySender, 6) && memcmp(info->src_addr, senderMAC, 6)) return;
  received = true;
  Command command{millis(), data[0]};
  xQueueSend(commands, &command, 0); // Drop on overflow; never block Wi-Fi.
}

void setup() {
  pinMode(frontButton, INPUT_PULLUP);
  statusLED(20, 20, 20);
  USB.usbVersion(0x0110);
  USB.usbClass(0);
  USB.usbSubClass(0);
  USB.usbProtocol(0);
  USB.productName("AtomS3 8Byte Keyboard");
  if (tinyusb_enable_interface(USB_INTERFACE_HID, TUD_HID_DESC_LEN, loadKeyboard) != ESP_OK || !USB.begin()) return;
  commands = xQueueCreate(12, sizeof(Command));
  if (!commands || !WiFi.mode(WIFI_STA) ||
      esp_wifi_set_channel(6, WIFI_SECOND_CHAN_NONE) != ESP_OK ||
      esp_wifi_get_mac(WIFI_IF_STA, localMAC) != ESP_OK ||
      esp_now_init() != ESP_OK || esp_now_register_recv_cb(receive) != ESP_OK) {
    delay(2000);
    ESP.restart();
  }
}

// Only a manual request may interrupt an already configured link.
static bool retryUSB(uint32_t now, bool force) {
  static uint32_t since = now;
  static bool detached = false;
  static unsigned attempts = 0;
  if (force) attempts = 0;
  if (detached) {
    if (now - since >= 1500 && tud_connect()) {
      detached = false;
      since = now;
    }
    return true;
  }
  if (force) {
    detached = tud_disconnect();
    since = now;
  } else if (tud_mounted()) {
    since = now;
    attempts = 0;
  } else if (attempts < 3 && now - since >= 4000 && tud_disconnect()) {
    since = now;
    ++attempts;
    detached = true;
  }
  return detached;
}

// Only the loop sends input. A release always takes priority over another key.
void loop() {
  enum Phase { Sync, Idle, Modifier, Held, Gap };
  static Phase phase = Sync;
  static Stroke stroke{};
  static uint32_t due = 0;
  delay(1);
  if (!commands) return;
  uint32_t now = millis();
  static uint32_t lastRx;
  static bool flash;
  if (received.exchange(false)) {
    lastRx = now;
    flash = true;
  }
  if (now - lastRx >= 100) flash = false;
  bool detached = retryUSB(now, pollButton(now));
  bool mounted = tud_mounted();
  bool suspended = tud_suspended();
  bool ready = !detached && mounted && !suspended && tud_hid_ready();
  if (detached) statusLED(18, 18, 0);
  else if (flash) statusLED(0, 0, 22);
  else if (!mounted) {
    if (now % 1000 < 500) statusLED(20, 7, 0);
    else statusLED(0, 0, 0);
  }
  else if (suspended) statusLED(0, 12, 12);
  else if (!ready) statusLED(20, 7, 0);
  else if (recordTally.load()) statusLED(40, 0, 0);
  else statusLED(0, 10, 0);
  if (detached || !mounted || suspended) {
    if (phase != Sync) memset(keys, 0, sizeof(keys));
    phase = Sync;
    return;
  }
  if (!ready) return;
  if (phase == Sync) {
    xQueueReset(commands); // Never replay commands received before configuration.
    if (tud_hid_report(0, keys, sizeof(keys))) phase = Idle;
    return;
  }
  if (phase != Idle && int32_t(now - due) < 0) return;
  bool control = stroke.mods == KEYBOARD_MODIFIER_LEFTCTRL;
  if (phase == Held) {
    memset(keys, 0, sizeof(keys));
    if (tud_hid_report(0, keys, sizeof(keys))) {
      phase = Gap;
      due = now + (control ? 100 : 2);
    }
    return;
  }
  if (phase == Gap) phase = Idle;
  if (phase == Idle) {
    Command cmd;
    if (!xQueueReceive(commands, &cmd, 0) || millis() - cmd.received > 500) return;
    stroke = mapKey(cmd.key);
    if (!stroke.key) return;
    keys[0] = stroke.mods;
    if (stroke.mods == KEYBOARD_MODIFIER_LEFTCTRL) {
      if (tud_hid_report(0, keys, sizeof(keys))) {
        phase = Modifier;
        due = now + 30;
      } else memset(keys, 0, sizeof(keys));
      return;
    }
  }
  keys[2] = stroke.key;
  keys[3] = stroke.second;
  keys[4] = stroke.third;
  phase = Held;
  due = now + (tud_hid_report(0, keys, sizeof(keys)) ? stroke.hold : 0);
}
