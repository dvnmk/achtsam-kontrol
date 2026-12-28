// M5AtomS3: USB-OTG (TinyUSB), CDC/MSC/DFU off. Front button types one 'a'.
#include <USB.h>
#include <esp32-hal-tinyusb.h>
#include <tusb.h>

#if ARDUINO_USB_MODE || ARDUINO_USB_CDC_ON_BOOT || ARDUINO_USB_MSC_ON_BOOT || ARDUINO_USB_DFU_ON_BOOT
#error "Select USB-OTG (TinyUSB) and disable CDC, MSC and DFU on boot."
#endif

constexpr int buttonPin = 41;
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

void setup() {
  pinMode(buttonPin, INPUT_PULLUP);
  USB.usbVersion(0x0110);
  USB.usbClass(0);
  USB.usbSubClass(0);
  USB.usbProtocol(0);
  USB.productName("AtomS3 8Byte Keyboard");
  if (tinyusb_enable_interface(USB_INTERFACE_HID, TUD_HID_DESC_LEN, loadKeyboard) == ESP_OK) {
    USB.begin();
  }
}

void loop() {
  static bool armed = false;
  delay(10);
  if (!USB || !tud_hid_ready()) {
    armed = false;
    return;
  }
  if (keys[2]) {
    uint8_t released[8] = {};
    if (tud_hid_report(0, released, sizeof(released))) keys[2] = 0;
    return;
  }
  int level = digitalRead(buttonPin);
  delay(25);
  if (level != digitalRead(buttonPin)) return;
  if (level == HIGH) {
    armed = true;
  } else if (armed) {
    armed = false;
    keys[2] = HID_KEY_A;
    if (!tud_hid_report(0, keys, sizeof(keys))) keys[2] = 0;
    delay(50);
  }
}
