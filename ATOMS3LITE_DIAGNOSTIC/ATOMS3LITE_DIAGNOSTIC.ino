// ATOMS3 Lite standalone receiver. Use TinyUSB with CDC, MSC and DFU disabled.
#include <USB.h>
#include <esp32-hal-tinyusb.h>
#include <tusb.h>

#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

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

// Diagnostic only: local button or wireless 'a'. Never forward transport commands.
#include <atomic>
constexpr int button = 41, pixel = 35;
static std::atomic<bool> received{false}, completed{false};
static bool radioOK;
static bool usbStarted;
static uint8_t address[6];

extern "C" void tud_hid_report_complete_cb(uint8_t, const uint8_t *report, uint16_t len) {
  if (len == 8 && report[2] == HID_KEY_A) completed = true;
}

static void receive(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (len == 1 && data[0] == 'a' && !memcmp(info->des_addr, address, 6)) received = true;
}

void setup() {
  pinMode(button, INPUT_PULLUP);
  USB.usbVersion(0x0110);
  USB.usbClass(0);
  USB.usbSubClass(0);
  USB.usbProtocol(0);
  USB.productName("AtomS3 8Byte Keyboard");
  usbStarted = tinyusb_enable_interface(USB_INTERFACE_HID, TUD_HID_DESC_LEN, loadKeyboard) == ESP_OK && USB.begin();
  radioOK = WiFi.mode(WIFI_STA) && esp_wifi_set_channel(6, WIFI_SECOND_CHAN_NONE) == ESP_OK &&
            esp_wifi_get_mac(WIFI_IF_STA, address) == ESP_OK && esp_now_init() == ESP_OK &&
            esp_now_register_recv_cb(receive) == ESP_OK;
  rgbLedWrite(pixel, 80, 80, 80);
  delay(800);
  received = false;
}

// Retry only unconfigured links. Never interrupt a configured or suspended host.
static bool retryUSB(uint32_t now) {
  static uint32_t since = now;
  static bool detached = false;
  static unsigned attempts = 0;
  if (detached) {
    if (now - since >= 1500 && tud_connect()) {
      detached = false;
      since = now;
    }
    return true;
  }
  if (tud_mounted()) {
    since = now;
    attempts = 0;
  } else if (attempts < 3 && now - since >= 4000 && tud_disconnect()) {
    since = now;
    ++attempts;
    detached = true;
  }
  return detached;
}

void loop() {
  static uint32_t changed, pressed, rxTime, doneTime;
  static bool last = false, armed = false, showRx = false, showDone = false;
  delay(5);
  uint32_t now = millis();
  if (!usbStarted) {
    rgbLedWrite(pixel, 80, 80, 80); // Solid white: USB initialization failed.
    return;
  }
  if (retryUSB(now)) {
    rgbLedWrite(pixel, 75, 75, 0); // Yellow during software disconnect.
    keys[2] = 0;
    armed = false;
    received = false;
    completed = false;
    return;
  }
  bool down = digitalRead(button) == LOW;
  if (down != last) { last = down; changed = now; }
  bool local = false;
  if (now - changed >= 30) {
    local = armed && down;
    armed = !down;
  }
  bool wireless = received.exchange(false);
  if (wireless) { showRx = true; rxTime = now; }
  if (completed.exchange(false)) { showDone = true; doneTime = now; }
  if (now - rxTime >= 250) showRx = false;
  if (now - doneTime >= 650) showDone = false;

  bool mounted = tud_mounted(), suspended = tud_suspended();
  bool ready = mounted && !suspended && tud_hid_ready();
  if (!mounted) keys[2] = 0;
  if (ready && keys[2] && now - pressed >= 60) {
    uint8_t released[8] = {};
    if (tud_hid_report(0, released, sizeof(released))) keys[2] = 0;
  } else if (ready && !keys[2] && (local || wireless)) {
    keys[2] = HID_KEY_A;
    if (tud_hid_report(0, keys, sizeof(keys))) pressed = now;
    else keys[2] = 0;
  }
  if (showRx) rgbLedWrite(pixel, 0, 0, 90);
  else if (showDone) rgbLedWrite(pixel, 70, 0, 70);
  else if (!radioOK && now % 1000 < 200) rgbLedWrite(pixel, 70, 70, 70);
  else if (!mounted) rgbLedWrite(pixel, 70, 0, 0);
  else if (suspended) rgbLedWrite(pixel, 0, 50, 50);
  else if (!ready) rgbLedWrite(pixel, 80, 30, 0);
  else rgbLedWrite(pixel, 0, 55, 0);
}
