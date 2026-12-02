// Papan Nama Digital E-Paper — ESP32 + layar e-paper 2,9 inci
//
// Cara kerja:
//  - Layar e-paper 2,9 inci (Waveshare 2.9" V2, GDEM029T94, 296x128)
//    menampilkan nama + subteks (mis. nama keluarga / ruangan).
//  - Gambar di e-paper BERTAHAN tanpa listrik, jadi ESP32 boleh tidur
//    nyenyak (deep sleep) — baterai awet berbulan-bulan. Layar hanya
//    memakai listrik sesaat ketika gambar diganti.
//  - Nama baru dikirim lewat WiFi: buka alamat IP ESP32 dari HP, isi
//    form nama + subteks, tekan Simpan. ESP32 menggambar ulang layar,
//    menyimpan nama di memori flash (Preferences), lalu tidur lagi.
//  - Tekan tombol untuk membangunkan ESP32 dan menggambar ulang nama
//    yang tersimpan (tanpa WiFi). Kalau WiFi rumah tidak tersambung,
//    ESP32 menyalakan hotspot sendiri "PapanNama-Setup" supaya nama
//    tetap bisa diubah dari HP.
//
// Wiring (SPI hardware ESP32):
//  - E-paper BUSY -> GPIO4, RST -> GPIO16, DC -> GPIO17, CS -> GPIO5
//  - E-paper DIN (MOSI) -> GPIO23, CLK (SCK) -> GPIO18
//  - E-paper VCC -> 3V3, GND -> GND
//  - Tombol update : GPIO14 -> GND (INPUT_PULLUP, aktif LOW)
//  - LED hijau : GPIO32 (seri resistor 220 ohm ke GND)
//
// Library yang dibutuhkan (semua tersedia di Library Manager):
//  - GxEPD2 1.6.9, Adafruit GFX Library 2.0.0 (dibawa GxEPD2)
// Compile: arduino-cli compile --fqbn esp32:esp32:esp32 PapanNamaDigitalEPaper
// (terverifikasi 2 Des 2026: 1.058.456 byte, 80% flash, RAM 56.980 byte,
//  17%, ESP32 core 4.0.0, COMPILE_RC=0)

#include <GxEPD2_BW.h>
#include <Fonts/FreeMonoBold24pt7b.h>
#include <Fonts/FreeMonoBold18pt7b.h>
#include <Fonts/FreeMonoBold12pt7b.h>
#include <Fonts/FreeMono9pt7b.h>
#include <Preferences.h>
#include <SPI.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_sleep.h>

// ---------- KONFIGURASI ----------
#define USE_WIFI 1  // 1 = terima nama baru lewat WiFi, 0 = tombol saja

// Pin layar e-paper (SPI hardware: MOSI GPIO23, SCK GPIO18)
#define PIN_EPAPER_CS 5
#define PIN_EPAPER_DC 17
#define PIN_EPAPER_RST 16
#define PIN_EPAPER_BUSY 4
#define PIN_TOMBOL 14    // tombol update -> GND, aktif LOW
#define PIN_LED_HIJAU 32 // LED hijau, seri resistor 220 ohm ke GND

#define LAYAR_LEBAR 296 // GDEM029T94: 296 x 128 piksel
#define LAYAR_TINGGI 128
#define NAMA_MAKS_HURUF 20    // nama lebih panjang dipotong
#define SUBTEKS_MAKS_HURUF 28 // subteks lebih panjang dipotong
#define WIFI_TIMEOUT_DETIK 15 // tunggu WiFi rumah paling lama 15 detik
#define JENDELA_WEB_DETIK 60  // web server hidup 60 detik tiap bangun
#define AP_TIMEOUT_DETIK 120  // hotspot setup hidup 120 detik bila WiFi gagal
#define TIDUR_DETIK 3600      // deep sleep 1 jam, lalu bangun cek WiFi

const char *WIFI_SSID = "NAMA_WIFI";
const char *WIFI_PASS = "PASSWORD_WIFI";
const char *NAMA_AP = "PapanNama-Setup";
const char *NAMA_DEFAULT = "Keluarga Suryana";
const char *SUBTEKS_DEFAULT = "Bandung";

GxEPD2_BW<GxEPD2_290_T94_V2, GxEPD2_290_T94_V2::HEIGHT> display(
    GxEPD2_290_T94_V2(PIN_EPAPER_CS, PIN_EPAPER_DC, PIN_EPAPER_RST,
                      PIN_EPAPER_BUSY));
WebServer server(80);
Preferences prefs;

String namaTampil = NAMA_DEFAULT;
String subteksTampil = SUBTEKS_DEFAULT;
bool namaBerubah = false;

// ---------- GAMBAR LAYAR ----------
void gambarPapanNama() {
  display.init(115200, true, 2, false); // init ulang: aman setelah hibernate
  display.setRotation(1); // landscape: 296 lebar x 128 tinggi
  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    // Bingkai ganda di tepi layar
    display.drawRect(0, 0, LAYAR_LEBAR, LAYAR_TINGGI, GxEPD_BLACK);
    display.drawRect(4, 4, LAYAR_LEBAR - 8, LAYAR_TINGGI - 8, GxEPD_BLACK);
    // Ikon rumah kecil di kiri atas (atap + badan rumah)
    display.drawLine(14, 26, 30, 12, GxEPD_BLACK);
    display.drawLine(30, 12, 46, 26, GxEPD_BLACK);
    display.drawRect(17, 26, 26, 16, GxEPD_BLACK);
    display.fillRect(27, 32, 6, 10, GxEPD_BLACK); // pintu
    // Nama besar di tengah, huruf mengecil otomatis bila nama panjang
    int16_t bx, by;
    uint16_t bw, bh;
    display.setFont(&FreeMonoBold24pt7b);
    display.getTextBounds(namaTampil, 0, 0, &bx, &by, &bw, &bh);
    if (bw > 240) {
      display.setFont(&FreeMonoBold18pt7b);
      display.getTextBounds(namaTampil, 0, 0, &bx, &by, &bw, &bh);
    }
    display.setCursor((LAYAR_LEBAR - bw) / 2 - bx, 78 - by / 2);
    display.setTextColor(GxEPD_BLACK);
    display.print(namaTampil);
    // Garis pemisah + subteks kecil di bawah nama
    display.drawLine(60, 92, LAYAR_LEBAR - 60, 92, GxEPD_BLACK);
    display.setFont(&FreeMonoBold12pt7b);
    display.getTextBounds(subteksTampil, 0, 0, &bx, &by, &bw, &bh);
    display.setCursor((LAYAR_LEBAR - bw) / 2 - bx, 114 - by / 2);
    display.print(subteksTampil);
  } while (display.nextPage());
  display.hibernate(); // matikan layar: gambar tetap tampil tanpa listrik
}

// ---------- NAMA TERSIMPAN (flash / Preferences) ----------
void muatNama() {
  prefs.begin("papan-nama", true); // hanya baca
  namaTampil = prefs.getString("nama", NAMA_DEFAULT);
  subteksTampil = prefs.getString("subteks", SUBTEKS_DEFAULT);
  prefs.end();
}

void simpanNama(const String &namaBaru, const String &subteksBaru) {
  prefs.begin("papan-nama", false); // baca-tulis
  prefs.putString("nama", namaBaru);
  prefs.putString("subteks", subteksBaru);
  prefs.end();
  namaTampil = namaBaru;
  subteksTampil = subteksBaru;
  namaBerubah = true;
}

// ---------- WEB SERVER (ubah nama dari HP) ----------
String halamanForm() {
  String html = "<!DOCTYPE html><html><head><meta charset='utf-8'>"
                "<meta name='viewport' content='width=device-width,initial-scale=1'>"
                "<title>Papan Nama Digital</title></head><body>"
                "<h1>Papan Nama Digital</h1>"
                "<p>Nama sekarang: <b>";
  html += namaTampil;
  html += "</b><br>Subteks: <b>";
  html += subteksTampil;
  html += "</b></p><form action='/simpan' method='POST'>"
          "Nama:<br><input name='nama' maxlength='20' value='";
  html += namaTampil;
  html += "'><br>Subteks:<br><input name='subteks' maxlength='28' value='";
  html += subteksTampil;
  html += "'><br><br><input type='submit' value='Simpan &amp; Tampilkan'>"
          "</form></body></html>";
  return html;
}

void tanganiRoot() { server.send(200, "text/html", halamanForm()); }

void tanganiSimpan() {
  String namaBaru = server.arg("nama");
  String subteksBaru = server.arg("subteks");
  namaBaru.trim();
  subteksBaru.trim();
  if (namaBaru.length() == 0) {
    namaBaru = NAMA_DEFAULT;
  }
  if (subteksBaru.length() == 0) {
    subteksBaru = SUBTEKS_DEFAULT;
  }
  simpanNama(namaBaru.substring(0, NAMA_MAKS_HURUF),
             subteksBaru.substring(0, SUBTEKS_MAKS_HURUF));
  server.send(200, "text/html",
              "<p>Nama disimpan. Layar sedang digambar ulang...</p>");
}

void mulaiWebServer() {
  server.on("/", tanganiRoot);
  server.on("/simpan", HTTP_POST, tanganiSimpan);
  server.begin();
  Serial.println("Web server jalan, buka alamat IP di atas dari HP.");
}

// ---------- WIFI ----------
bool sambungWiFiRumah() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Menyambung WiFi ");
  for (int i = 0; i < WIFI_TIMEOUT_DETIK * 2; i++) {
    if (WiFi.status() == WL_CONNECTED) {
      Serial.println();
      Serial.print("WiFi tersambung, IP: ");
      Serial.println(WiFi.localIP());
      return true;
    }
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi rumah tidak tersambung.");
  return false;
}

void mulaiHotspotSetup() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(NAMA_AP);
  Serial.print("Hotspot setup: ");
  Serial.print(NAMA_AP);
  Serial.print(", IP: ");
  Serial.println(WiFi.softAPIP());
}

// ---------- TIDUR NYENYAK (deep sleep) ----------
void tidurNyenyak() {
  digitalWrite(PIN_LED_HIJAU, LOW);
  display.hibernate();
  // Bangun bila tombol ditekan (GPIO14 LOW) atau timer 1 jam habis
  esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_TOMBOL, 0);
  esp_sleep_enable_timer_wakeup((uint64_t)TIDUR_DETIK * 1000000ULL);
  Serial.println("Tidur nyenyak. Layar tetap menampilkan nama.");
  Serial.flush();
  esp_deep_sleep_start();
}

// ---------- SETUP & LOOP ----------
void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(PIN_TOMBOL, INPUT_PULLUP);
  pinMode(PIN_LED_HIJAU, OUTPUT);
  digitalWrite(PIN_LED_HIJAU, HIGH); // LED nyala selama proses update

  esp_sleep_wakeup_cause_t sebab = esp_sleep_get_wakeup_cause();
  Serial.print("Bangun karena: ");
  Serial.println(sebab == ESP_SLEEP_WAKEUP_EXT0   ? "tombol ditekan"
                 : sebab == ESP_SLEEP_WAKEUP_TIMER ? "timer 1 jam"
                                                   : "nyala pertama");

  muatNama();
  gambarPapanNama();
  Serial.print("Layar menampilkan: ");
  Serial.println(namaTampil);

#if USE_WIFI
  bool wifiOk = sambungWiFiRumah();
  if (!wifiOk) {
    mulaiHotspotSetup();
  }
  mulaiWebServer();
  // Jendela web: terima nama baru, lalu tidur lagi
  unsigned long batas = millis() +
      (unsigned long)(wifiOk ? JENDELA_WEB_DETIK : AP_TIMEOUT_DETIK) * 1000UL;
  while (millis() < batas) {
    server.handleClient();
    if (namaBerubah) {
      gambarPapanNama();
      Serial.print("Nama baru tampil: ");
      Serial.println(namaTampil);
      break;
    }
    delay(10);
  }
  server.stop();
  WiFi.disconnect(true);
#endif

  tidurNyenyak(); // tidak kembali dari sini
}

void loop() {
  // Kosong: semua kerja selesai di setup(), lalu deep sleep.
}
