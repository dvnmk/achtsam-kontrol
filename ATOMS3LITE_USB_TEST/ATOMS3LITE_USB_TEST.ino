// M5AtomS3: USB-OTG (TinyUSB), USB CDC On Boot disabled.
// Press the front button to type one 'a' in a focused text field.
#include <USB.h>
#include <tusb.h>
#include <USBHIDKeyboard.h>

#if ARDUINO_USB_MODE
#error "Tools > USB Mode: select USB-OTG (TinyUSB)."
#endif
#if ARDUINO_USB_CDC_ON_BOOT
#error "Tools > USB CDC On Boot: select Disabled for this keyboard-only test."
#endif

constexpr int buttonPin = 41;
USBHIDKeyboard keyboard;

void setup() {
  pinMode(buttonPin, INPUT_PULLUP);
  rgbLedWrite(RGB_BUILTIN, 24, 0, 0);
  keyboard.begin();
  USB.begin();
  delay(1000);
}

void loop() {
  static bool armed = false;
  if (!USB || !tud_hid_ready()) {
    armed = false;
    rgbLedWrite(RGB_BUILTIN, 24, USB ? 10 : 0, 0);
    delay(100);
    return;
  }
  rgbLedWrite(RGB_BUILTIN, 0, 20, 0);
  int level = digitalRead(buttonPin);
  delay(25);
  if (digitalRead(buttonPin) != level) return;
  if (level == HIGH) {
    armed = true;
  } else if (armed) {
    armed = false;
    keyboard.press('a');
    delay(60);
    keyboard.releaseAll();
  }
}
