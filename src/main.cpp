#include <M5Cardputer.h>
#include <WiFi.h>
#include <esp_now.h>
#include <HijelHID_BLEKeyboard.h>
#include <esp_wifi.h>

HijelHID_BLEKeyboard bleKeyboard("BMC Controller", "ACHTSAM", 100);

// Set true and rebuild for the original C3 + Teensy receiver.
constexpr bool useLegacyReceiver = false;
constexpr uint8_t legacyMAC[] = {0xE8, 0x3D, 0xC1, 0x94, 0x58, 0xAC};
constexpr uint8_t atomMAC[] = {0xAC, 0xA7, 0x04, 0x00, 0x3E, 0xE0};
constexpr auto receiverMAC = useLegacyReceiver ? legacyMAC : atomMAC;
uint8_t brightnessLevels[5] = {0, 30, 100, 200, 255};
uint8_t currentBrightnessIndex = 1;

void sendChar(char c)
{
  esp_now_send(receiverMAC, (uint8_t *)&c, 1);
}

bool recording = false;
unsigned long recordingStartedAt = 0;
unsigned long lastRecordingTimerDraw = 0;

void setup()
{
  Serial.begin(115200);
  delay(300);
  auto cfg = M5.config();
  M5Cardputer.begin(cfg);
  //M5.Display.setBrightness(76);
  M5Cardputer.Display.setBrightness(brightnessLevels[currentBrightnessIndex]);
  
  WiFi.mode(WIFI_STA);
  //WiFi.setChannel(6, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_channel(6, WIFI_SECOND_CHAN_NONE);
  
  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed");
    while (1);
  }

  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, receiverMAC, 6);
  peerInfo.channel = 6;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Peer add failed");
    while (1);
  }

  // After WiFi.mode(), esp_now_init(), and esp_now_add_peer() succeed:
  bleKeyboard.setSecurityMode(HIDSecurity::JustWorks);
  bleKeyboard.setLogLevel(HIDLogLevel::Normal);
  bleKeyboard.begin();
  delay(1000);
  Serial.printf("Bond saved: %s\n",
		bleKeyboard.isBonded() ? "YES" : "NO");
 
  M5Cardputer.Display.fillScreen(BLACK);
  M5Cardputer.Display.setTextSize(2);
  M5Cardputer.Display.setCursor(10, 10);
  M5Cardputer.Display.println("ACHTSAM KONTROL");
}

String tx = "";
String rx = "";
const unsigned long DEBOUNCE_DELAY = 200; 
unsigned long lastButtonPress = 0;


void toggleBrightness() {
  currentBrightnessIndex++;
  if (currentBrightnessIndex >= 5) {
    currentBrightnessIndex = 0;
  }
  uint8_t brightness = brightnessLevels[currentBrightnessIndex];
  M5Cardputer.Display.setBrightness(brightness);
}

void drawRecordingStatus() {
  M5Cardputer.Display.fillRect(0, 75, 180, 25, BLACK);

  if (!recording) return;

  unsigned long elapsed = (millis() - recordingStartedAt) / 1000;
  unsigned long minutes = elapsed / 60;
  unsigned long seconds = elapsed % 60;

  M5Cardputer.Display.setTextColor(RED, BLACK);
  M5Cardputer.Display.setCursor(10, 82);
  M5Cardputer.Display.printf("REC %02lu:%02lu", minutes, seconds);
  M5Cardputer.Display.fillCircle(145, 87, 5, RED);
}

void loop()
{
  M5Cardputer.update();

  if (M5.BtnA.wasPressed()) {   // Btn0
    toggleBrightness();
  }
  

  if (M5Cardputer.Keyboard.isChange() &&
      millis() - lastButtonPress > DEBOUNCE_DELAY) {
    lastButtonPress = millis();

  auto keys = M5Cardputer.Keyboard.keysState();

      if (keys.enter)
	{
	  M5.Speaker.tone(1000, 30);
	  sendChar('\n'); tx = "ENT"; rx = "OK";
	}

      if (keys.del)
	{
	  M5.Speaker.tone(1000, 30);
	  sendChar('\b'); tx = "BS"; rx = "BACKSPACE";
	}
 
      for (auto c : keys.word)
	{

	  if (c == 'c') {
	    M5.Speaker.tone(1000, 30);
	    if (recording) {
	      sendChar('k');      // MixPre: STOP
	      tx = "c";
	      rx = "STOP-STOP";
	    } else {
	      sendChar('l');      // MixPre: RECORD
	      tx = "c";
	      rx = "REC-REC";
	      recordingStartedAt = millis();
	      lastRecordingTimerDraw = 0;
	    }
	    if (bleKeyboard.isPaired()) {
	      bleKeyboard.tap(MEDIA_VOLUME_UP, 80, 50);
	    }
	    recording = !recording;
	    continue;             // prevents sendChar('c')
	  }
	  M5.Speaker.tone(1000, 30);
	  sendChar(c);
	  tx = String(c);

	  switch (c)
	    {

	    case '`':	      rx = "ESC";	      break;
	    case '\'':	      rx = "ESC";	      break;	      
	    case '\\':	      rx = "MENU";	      break;
	    case 'h':	      rx = "HOME";	      break;
	    case 'f':	      rx = "FILE";	      break;
	    case 'v':	      rx = "VIEW";	      break;	      

	    case 'j':	      rx = "PLAY";	      break;
	    case 'k':	      rx = "STOP";	      break;
	    case 'l':	      rx = "RECORD";	      break;
	    case ' ':	      tx = "SPC"; rx = "PLAY";	      break;

	      
	    case 'm':	      rx = "CUE MARK";	      break;
	    case 'x':	      rx = "FILE TRANSFER";   break;	      	      

	    case '/':	      rx = "RIGHT";	      break;
	    case ',':	      rx = "LEFT";	      break;
	    case ';':	      rx = "UP";	      break;
	    case '.':	      rx = "DOWN";	      break;
	      
	    case 'w':	      rx = "1 |X| | |";	      break;
	    case 'e':	      rx = "1 | |X| |";	      break;
	    case 'r':	      rx = "1 | | |X|";	      break;
	    case 'a':	      rx = "2 |X| | |";	      break;
	    case 's':	      rx = "2 | |X| |";	      break;
	    case 'd':	      rx = "2 | | |X|";	      break;

	    case '1':	      rx = "CH 1";	      break;
	    case '2':	      rx = "CH 2";	      break;	      	      
	    case '3':	      rx = "CH 3";	      break;
	    case '4':	      rx = "CH 4";	      break;
	    case '5':	      rx = "CH 5";	      break;
	    case '6':	      rx = "CH 6";	      break;

	    case '7':	      rx = "MUTE CH 1";	      break;
	    case '8':	      rx = "MUTE CH 2";	      break;
	    case '9':	      rx = "MUTE CH 3";	      break;
	    case '0':	      rx = "MUTE CH 4";	      break;
	    case '-':	      rx = "MUTE CH 5";	      break;
	    case '=':	      rx = "MUTE CH 6";	      break;
	      
	    case 'u':	      rx = "SOLO CH 1";	      break;
	    case 'i':	      rx = "SOLO CH 2";	      break;
	    case 'o':	      rx = "SOLO CH 3";	      break;
	    case 'p':	      rx = "SOLO CH 4";	      break;
	    case '[':	      rx = "SOLO CH 5";	      break;
	    case ']':	      rx = "SOLO CH 6";	      break;
	      
	    case 'q':	      rx = "* SHORTCUT";      break;
	    case 'z':	      rx = "FRONT PANEL";     break;	      	      

	    case 'b': {
	      // Show battery status
	      float batt = M5.Power.getBatteryLevel();
	      rx = "BAT " + String(batt) + "%";
	      break;
	    }
	    
	    default:	      rx = String(c);	      break;
	    }
	}
      
      M5Cardputer.Display.fillRect(0, 30, 320, 120, BLACK);
      // Always reset normal text to white first
      M5Cardputer.Display.setTextColor(WHITE, BLACK);
      M5Cardputer.Display.setCursor(10, 50);
      if (rx.length() > 0)
	{
	  M5Cardputer.Display.printf("%s -> %s", tx.c_str(), rx.c_str());
	}
      else
	{
	  M5Cardputer.Display.printf("%s", tx.c_str());
	}

      if (recording) {
	drawRecordingStatus();
      } 
  }

if (recording && millis() - lastRecordingTimerDraw >= 1000) {
  lastRecordingTimerDraw = millis();
  drawRecordingStatus();
}
 
}

