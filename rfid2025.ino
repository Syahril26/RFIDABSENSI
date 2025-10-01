#include <WiFi.h>
#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <EEPROM.h>
#include <time.h>

// --- PIN SETUP ---
#define SS_PIN     5
#define RST_PIN    22
#define OLED_SDA   21
#define OLED_SCL   4
#define MENU_BTN   13
#define SELECT_BTN 12
#define BACK_BTN   14
#define RELAY_PIN  2  // Relay aktif LOW

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define EEPROM_SIZE 512
#define MAX_UIDS 50
#define UID_LENGTH 4

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
MFRC522 mfrc522(SS_PIN, RST_PIN);

const char* ssid = "D-Link 113";
const char* password = "1sampai9";

// --- State ---
enum AppState { MODE_HOME, MODE_MENU };
enum MenuState { MENU_TAMBAH, MENU_HAPUS, MENU_LIHAT };
AppState appState = MODE_HOME;
MenuState menuState = MENU_TAMBAH;
int lihatIndex = 0;

void setupTime() {
  configTime(7 * 3600, 0, "pool.ntp.org", "time.nist.gov");
  while (time(nullptr) < 100000) delay(500);
}

String getFormattedTime() {
  time_t now = time(nullptr);
  struct tm* t = localtime(&now);
  char timeStr[9];
  sprintf(timeStr, "%02d:%02d:%02d", t->tm_hour, t->tm_min, t->tm_sec);
  return String(timeStr);
}

void showOLED(String line1, String line2 = "", String line3 = "") {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println(line1);
  if (line2 != "") display.println(line2);
  if (line3 != "") display.println(line3);
  display.display();
}

String readRFID(byte* uidBuffer = nullptr) {
  if (mfrc522.PICC_IsNewCardPresent() && mfrc522.PICC_ReadCardSerial()) {
    if (uidBuffer != nullptr) {
      memcpy(uidBuffer, mfrc522.uid.uidByte, UID_LENGTH);
    }
    String uidString = "";
    for (byte i = 0; i < mfrc522.uid.size; i++) {
      if (mfrc522.uid.uidByte[i] < 0x10) uidString += "0";
      uidString += String(mfrc522.uid.uidByte[i], HEX);
    }
    uidString.toUpperCase();
    mfrc522.PICC_HaltA();
    return uidString;
  }
  return "";
}

bool uidMatch(byte* a, byte* b) {
  for (int i = 0; i < UID_LENGTH; i++) {
    if (a[i] != b[i]) return false;
  }
  return true;
}

bool uidExists(byte* uid) {
  for (int i = 0; i < MAX_UIDS; i++) {
    byte stored[UID_LENGTH];
    for (int j = 0; j < UID_LENGTH; j++) {
      stored[j] = EEPROM.read(i * UID_LENGTH + j);
    }
    if (uidMatch(uid, stored)) return true;
  }
  return false;
}

String uidToString(byte* uid) {
  String str = "";
  for (int i = 0; i < UID_LENGTH; i++) {
    if (uid[i] < 0x10) str += "0";
    str += String(uid[i], HEX);
  }
  str.toUpperCase();
  return str;
}

void addUID(byte* uid) {
  if (uidExists(uid)) {
    showOLED("UID sudah ada");
    delay(1500);
    return;
  }
  for (int i = 0; i < MAX_UIDS; i++) {
    bool empty = true;
    for (int j = 0; j < UID_LENGTH; j++) {
      if (EEPROM.read(i * UID_LENGTH + j) != 0xFF) {
        empty = false;
        break;
      }
    }
    if (empty) {
      for (int j = 0; j < UID_LENGTH; j++) {
        EEPROM.write(i * UID_LENGTH + j, uid[j]);
      }
      EEPROM.commit();
      String waktu = getFormattedTime();
      showOLED("UID Ditambah", uidToString(uid), waktu);
      delay(2500);
      return;
    }
  }
  showOLED("EEPROM Penuh");
  delay(1500);
}

void deleteUID(byte* uid) {
  for (int i = 0; i < MAX_UIDS; i++) {
    byte stored[UID_LENGTH];
    for (int j = 0; j < UID_LENGTH; j++) {
      stored[j] = EEPROM.read(i * UID_LENGTH + j);
    }
    if (uidMatch(uid, stored)) {
      for (int j = 0; j < UID_LENGTH; j++) {
        EEPROM.write(i * UID_LENGTH + j, 0xFF);
      }
      EEPROM.commit();
      showOLED("UID Dihapus", uidToString(uid));
      delay(2000);
      return;
    }
  }
  showOLED("UID tidak ditemukan");
  delay(1500);
}

void tampilkanUIDTerdaftar() {
  while (true) {
    int start = lihatIndex * UID_LENGTH;
    if (start >= EEPROM_SIZE) {
      showOLED("Tidak Ada Lagi");
      delay(1500);
      break;
    }

    byte uid[UID_LENGTH];
    for (int j = 0; j < UID_LENGTH; j++) {
      uid[j] = EEPROM.read(start + j);
    }

    if (uid[0] == 0xFF && uid[1] == 0xFF && uid[2] == 0xFF && uid[3] == 0xFF) {
      showOLED("Data Kosong");
    } else {
      showOLED("UID ke-" + String(lihatIndex + 1), uidToString(uid));
    }

    while (true) {
      if (digitalRead(SELECT_BTN) == LOW) {
        while (digitalRead(SELECT_BTN) == LOW);
        lihatIndex++;
        break;
      }
      if (digitalRead(BACK_BTN) == LOW) {
        while (digitalRead(BACK_BTN) == LOW);
        showOLED("Kembali ke Menu");
        delay(1000);
        return;
      }
    }

    if (lihatIndex >= MAX_UIDS) {
      lihatIndex = 0;
      break;
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(MENU_BTN, INPUT_PULLUP);
  pinMode(SELECT_BTN, INPUT_PULLUP);
  pinMode(BACK_BTN, INPUT_PULLUP);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, HIGH);  // relay off

  EEPROM.begin(EEPROM_SIZE);
  Wire.begin(OLED_SDA, OLED_SCL);
  SPI.begin();
  mfrc522.PCD_Init();

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED Gagal");
    while (true);
  }

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) delay(500);
  setupTime();
  showOLED("Siap", "Tempelkan Kartu");
  delay(1000);
}

void loop() {
  static bool lastMenuState = HIGH;
  static bool lastSelectState = HIGH;
  static bool lastBackState = HIGH;

  bool menuPressed = digitalRead(MENU_BTN) == LOW;
  bool selectPressed = digitalRead(SELECT_BTN) == LOW;
  bool backPressed = digitalRead(BACK_BTN) == LOW;

  // --- Mode HOME ---
  if (appState == MODE_HOME) {
    showOLED("Tempelkan Kartu", "Untuk Masuk");
    byte uid[UID_LENGTH];
    String uidStr = readRFID(uid);
    if (uidStr != "") {
      if (uidExists(uid)) {
        showOLED("Akses Diberikan", uidStr, getFormattedTime());
        digitalWrite(RELAY_PIN, LOW);   // relay ON
        delay(3000);
        digitalWrite(RELAY_PIN, HIGH);  // relay OFF
      } else {
        showOLED("Akses Ditolak", uidStr);
      }
      delay(2000);
    }

    if (menuPressed && lastMenuState == HIGH) {
      appState = MODE_MENU;
      showOLED("Menu:", "Tambah UID");
      delay(500);
    }
  }

  // --- Mode MENU ---
  else if (appState == MODE_MENU) {
    if (menuPressed && lastMenuState == HIGH) {
      menuState = static_cast<MenuState>((menuState + 1) % 3);
      String menuText = (menuState == MENU_TAMBAH) ? "Tambah UID" :
                        (menuState == MENU_HAPUS) ? "Hapus UID" : "Lihat UID";
      showOLED("Menu:", menuText);
      delay(300);
    }

    if (selectPressed && lastSelectState == HIGH) {
      if (menuState == MENU_LIHAT) {
        lihatIndex = 0;
        tampilkanUIDTerdaftar();
      } else {
        showOLED("Tempelkan Kartu");
        while (true) {
          byte uid[UID_LENGTH];
          String uidStr = readRFID(uid);
          if (uidStr != "") {
            if (menuState == MENU_TAMBAH) addUID(uid);
            else if (menuState == MENU_HAPUS) deleteUID(uid);
            break;
          }
          if (digitalRead(BACK_BTN) == LOW) {
            while (digitalRead(BACK_BTN) == LOW);
            showOLED("Batal");
            delay(1000);
            break;
          }
        }
      }
    }

    if (backPressed && lastBackState == HIGH) {
      appState = MODE_HOME;
      showOLED("Kembali", "Tempelkan Kartu");
      delay(1000);
    }
  }

  lastMenuState = !menuPressed;
  lastSelectState = !selectPressed;
  lastBackState = !backPressed;
}
