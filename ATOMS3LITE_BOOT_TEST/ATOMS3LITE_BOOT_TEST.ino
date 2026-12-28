// M5AtomS3, TinyUSB, CDC/MSC/DFU off. One 'a' per front button press.
#include <USB.h>
#include <USBHID.h>
#include <tusb.h>

#if ARDUINO_USB_MODE || ARDUINO_USB_CDC_ON_BOOT || ARDUINO_USB_MSC_ON_BOOT || ARDUINO_USB_DFU_ON_BOOT
#error "Select USB-OTG (TinyUSB) and disable CDC, MSC and DFU on boot."
#endif

constexpr int buttonPin = 41;
USBHID hid(HID_ITF_PROTOCOL_KEYBOARD);
// No report ID: use the same eight bytes in report and boot modes.
const uint8_t descriptor[] = {TUD_HID_REPORT_DESC_KEYBOARD()};
class PlainKeyboard : public USBHIDDevice {
 public:
  uint16_t _onGetDescriptor(uint8_t *buffer) override {
    memcpy(buffer, descriptor, sizeof(descriptor));
    return sizeof(descriptor);
  }
} keyboard;

void setup() {
  pinMode(buttonPin, INPUT_PULLUP);
  USB.usbClass(0); // Class defined by interface, not composite IAD
  USB.usbSubClass(0);
  USB.usbProtocol(0);
  USB.productName("AtomS3 Boot Keyboard");
  hid.addDevice(&keyboard, sizeof(descriptor));
  hid.begin();
  USB.begin();
}

void loop() {
  static bool armed = false;
  static bool releasePending = false;
  uint8_t report[8] = {};
  delay(10);
  if (!USB || !hid.ready()) {
    armed = false;
    return;
  }
  if (releasePending) {
    releasePending = !hid.SendReport(0, report, sizeof(report));
    return;
  }
  int level = digitalRead(buttonPin);
  delay(25);
  if (level != digitalRead(buttonPin)) return;
  if (level == HIGH) {
    armed = true;
  } else if (armed) {
    armed = false;
    report[2] = HID_KEY_A;
    hid.SendReport(0, report, sizeof(report));
    releasePending = true;
    delay(50);
  }
}
