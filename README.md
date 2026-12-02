# Papan Nama Digital E-Paper — ESP32 + Layar E-Paper 2,9 Inci

Papan nama rumah atau kantor yang namanya bisa diganti dari HP, tanpa
cetak ulang dan tanpa bongkar. Layar e-paper 2,9 inci menampilkan nama +
subteks (mis. "Keluarga Suryana — Bandung"); gambarnya bertahan di layar
walau listrik dicabut, jadi ESP32 boleh tidur nyenyak (deep sleep) dan
baterai awet berbulan-bulan.

Video penjelasan (60 detik):
https://youtube.com/shorts/iWwB1FA3RI4

## Cara kerja — dari HP sampai ke layar

Buka alamat IP ESP32 dari HP (atau hotspot `PapanNama-Setup` bila WiFi
rumah tidak tersambung), isi form nama + subteks, tekan Simpan. ESP32
menggambar ulang layar e-paper, menyimpan nama di memori flash, lalu
tidur lagi sampai ada perintah baru. Tekan tombol fisik untuk membangunkan
ESP32 dan menggambar ulang nama yang tersimpan, tanpa perlu HP.

Urutan di dalam sketch: bangun (tombol ditekan / timer 1 jam) →
muat nama dari flash → gambar ke e-paper → sambung WiFi (atau nyalakan
hotspot setup) → buka web server 60 detik → bila ada nama baru, gambar
ulang → `hibernate()` + deep sleep.

## Wiring

| Sinyal e-paper | ESP32 | Fungsi |
|---|---|---|
| BUSY | GPIO4 | Layar sedang sibuk — tunggu sebelum kirim perintah |
| RST | GPIO16 | Reset layar |
| DC | GPIO17 | Data / perintah |
| CS | GPIO5 | Pilih layar (chip select) |
| DIN (MOSI) | GPIO23 | Data SPI |
| CLK (SCK) | GPIO18 | Clock SPI |
| VCC | 3V3 | Catu layar |
| GND | GND | Digabung |

| Bagian lain | Keterangan |
|---|---|
| Tombol update | GPIO14 → GND (INPUT_PULLUP, aktif LOW) |
| LED hijau | GPIO32, seri resistor 220 Ω ke GND |
| Adaptor 5V USB | VIN ESP32 |
| Semua GND | Digabung ke satu rel |

Skema lengkap: [schematic.png](schematic.png)

## Komponen

- ESP32 DevKit — otak + WiFi
- Layar e-paper 2,9 inci, Waveshare V2 (GDEM029T94, 296x128, hitam-putih)
- Tombol tekan — bangunkan + gambar ulang
- LED hijau + resistor 220 Ω — tanda alat sedang bekerja
- Adaptor 5V USB 2A (atau baterai Li-ion 3,7V + modul charger)

## Konfigurasi (di awal sketch)

- `USE_WIFI` (1) — terima nama baru lewat WiFi. Set 0 untuk tombol saja.
- `WIFI_SSID` / `WIFI_PASS` — WiFi rumahmu.
- `NAMA_DEFAULT` / `SUBTEKS_DEFAULT` — nama pertama sebelum diubah dari HP.
- `NAMA_MAKS_HURUF` (20) / `SUBTEKS_MAKS_HURUF` (28) — nama lebih panjang dipotong.
- `TIDUR_DETIK` (3600) — deep sleep 1 jam, lalu bangun cek WiFi.
- `JENDELA_WEB_DETIK` (60) — web server hidup 60 detik tiap bangun.
- Pin SPI: CS 5, DC 17, RST 16, BUSY 4 (MOSI 23, SCK 18 bawaan hardware SPI).

## Library yang dibutuhkan

| Library | Versi | Keterangan |
|---|---|---|
| GxEPD2 | 1.6.9 | Driver e-paper (kelas `GxEPD2_290_T94_V2`) |
| Adafruit GFX Library | 2.0.0 | Grafis + font (dibawa GxEPD2) |

Kedua library di atas juga tersedia sebagai ZIP di folder
[`libraries/`](libraries/) — install lewat Arduino IDE: Sketch →
Include Library → Add .ZIP Library. Library bawaan ESP32 (WiFi,
WebServer, Preferences, SPI) tidak perlu diinstall.

## Compile

```sh
arduino-cli compile --fqbn esp32:esp32:esp32 PapanNamaDigitalEPaper
```

Terverifikasi 2 Des 2026: sketch 1.058.456 byte (80% flash),
RAM 56.980 byte (17%), ESP32 core 4.0.0.

## Lisensi

MIT — lihat [LICENSE](LICENSE).
