# DIY ESP32 Drum Elektrik (16-Channel Multiplexer + BLE/Serial MIDI)

Proyek drum elektrik DIY ekonomis berbasis mikrokontroler **ESP32 DevKit V1** dan 2 buah IC Multiplexer **CD74HC4051**. Mendukung hingga **16 pad/zona sensor piezo** yang peka terhadap kekuatan pukulan (*velocity-sensitive*) serta **1 pedal Hi-Hat variabel** (*MIDI CC#4*), dengan output melalui **Bluetooth Low Energy (BLE) MIDI** maupun **Serial MIDI**.

---

## 1. Struktur File Proyek

Pastikan kedua file berada dalam satu folder bernama **`DIY_ESP32_Drum`** agar dapat langsung dibuka oleh Arduino IDE:

```text
DIY_ESP32_Drum/
├── DIY_ESP32_Drum.ino   # Firmware utama ESP32 (BLE MIDI & Serial MIDI)
└── README.md            # Panduan perakitan, pengkabelan, dan instalasi
```

---

## 2. Daftar Komponen (Bill of Materials)

| Komponen | Spesifikasi | Jumlah | Fungsi |
| :--- | :--- | :---: | :--- |
| **Mikrokontroler** | ESP32 DevKit V1 (30/38 Pin) | 1 | Pembaca ADC 12-bit & pengirim data BLE/Serial MIDI |
| **IC Multiplexer** | CD74HC4051 (8-Channel Analog Mux) | 2 | Memperluas input analog menjadi 16 kanal |
| **Sensor Getaran** | Piezo Disc (27mm / 35mm) | 1–16 | Mendeteksi getaran pukulan pada setiap pad |
| **Dioda Penyearah** | 1N4148 | 1 per kanal | Memblokir pulsa tegangan negatif dari piezo |
| **Dioda Zener** | 3.3V (mis. 1N4728A) | 1 per kanal | Memotong lonjakan tegangan >3.3V agar pin ESP32 aman |
| **Resistor Pull-down** | 1 MΩ (1/4 Watt) | 1 per kanal | Membuang muatan sisa piezo mencegah *double trigger* |
| **Resistor Seri** | 10 kΩ (1/4 Watt) | 1 per kanal | Membatasi arus masuk ke pin multiplexer |
| **Sensor Pedal Hi-Hat**| Potensiometer Linear 10 kΩ (B10K) | 1 | Membaca posisi buka-tutup pedal Hi-Hat |
| **Konstruksi Pad** | Busa EVA / Spons, pelat/CD bekas | Secukupnya | Meredam benturan stik & melindungi keramik piezo |

---

## 3. Skema Rangkaian & Pengkabelan

### A. Rangkaian Pengkondisi Sinyal (Wajib untuk Setiap Sensor Piezo)
Sensor piezo menghasilkan tegangan kejut tinggi saat dipukul keras. Susun rangkaian berikut pada setiap kanal sebelum masuk ke IC CD74HC4051:

```text
Piezo (+) ──► [ Dioda 1N4148 (Anoda -> Katoda) ] ──┬──► [ Resistor 10kΩ ] ──► Pin Y0..Y7 (CD74HC4051)
                                                   ├──► [ Resistor 1MΩ ]  ──► GND
                                                   └──► [ Zener 3.3V (Katoda -> Anoda) ] ──► GND

Piezo (-) ──────────────────────────────────────────────────────────────────► GND
```

### B. Koneksi IC CD74HC4051 ke ESP32

#### Jalur Selektor & Daya (Kedua IC 4051 Digabung Paralel)
| Pin CD74HC4051 | Koneksi ke ESP32 | Keterangan |
| :--- | :--- | :--- |
| **S0 (Pin 11)** | `GPIO 25` | Selektor bit 0 (Mux #1 & Mux #2 digabung) |
| **S1 (Pin 10)** | `GPIO 26` | Selektor bit 1 (Mux #1 & Mux #2 digabung) |
| **S2 (Pin 9)** | `GPIO 27` | Selektor bit 2 (Mux #1 & Mux #2 digabung) |
| **VCC (Pin 16)** | `3.3V` | Tegangan kerja IC |
| **GND (Pin 8)** | `GND` | Ground bersama |
| **VEE (Pin 7)** | `GND` | Ground tegangan negatif |
| **INH / E (Pin 6)** | `GND` | Aktifkan chip (Active Low) |

#### Jalur Output Sinyal & Pedal Hi-Hat
| Sumber Sinyal | Pin ESP32 | Cakupan Kanal |
| :--- | :--- | :--- |
| **Pin Z (Pin 3) Mux #1** | `GPIO 34` | Pad 0 – 7 (`Y0` s/d `Y7` Mux #1) |
| **Pin Z (Pin 3) Mux #2** | `GPIO 35` | Pad 8 – 15 (`Y0` s/d `Y7` Mux #2) |
| **Pin Tengah Potensiometer 10kΩ** | `GPIO 32` | Pedal Hi-Hat (Pin kiri ke `GND`, pin kanan ke `3.3V`) |

---

## 4. Panduan Instalasi & Upload Firmware

### Langkah 1: Persiapan Arduino IDE
1. Unduh dan pasang **Arduino IDE** versi terbaru (versi 2.x direkomendasikan).
2. Buka menu **File > Preferences**, lalu masukkan URL berikut pada kolom *Additional Boards Manager URLs*:
   ```text
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
3. Buka menu **Tools > Board > Boards Manager**, cari **`esp32`** oleh *Espressif Systems*, lalu klik **Install**.

### Langkah 2: Buka & Upload `DIY_ESP32_Drum.ino`
1. Simpan file `DIY_ESP32_Drum.ino` di dalam folder bernama `DIY_ESP32_Drum`, lalu buka file tersebut menggunakan Arduino IDE.
2. Hubungkan papan ESP32 ke komputer menggunakan kabel data USB.
3. Pilih board melalui menu **Tools > Board > esp32 > DOIT ESP32 DEVKIT V1**.
4. Pilih port serial yang terdeteksi di menu **Tools > Port**.
5. Klik tombol **Upload** (ikon panah kanan) dan tunggu hingga muncul pesan `Done uploading`. *(Catatan: Jika gagal terhubung saat proses uploading, tekan dan tahan tombol **BOOT** pada ESP32 selama 2 detik saat tulisan `Connecting...` muncul).*

### Langkah 3: Menghubungkan ke Perangkat Penghasil Suara
* **Via Bluetooth (BLE MIDI - Tanpa Kabel):**
  1. Aktifkan Bluetooth pada HP (Android/iOS) atau Laptop (Windows/macOS).
  2. Gunakan aplikasi penghubung seperti **MIDI BLE Connect** (Android) atau **Audio MIDI Setup** (macOS), lalu hubungkan ke perangkat bernama **`DIY ESP32 Drum`**.
  3. Buka aplikasi DAW atau drum virtual (*Walk Band*, *G-Stomper*, *GarageBand*, *EZdrummer*, *Addictive Drums*, atau *MT Power Drum Kit*).
* **Via Kabel USB (Serial MIDI - Windows/Linux/Mac):**
  1. Jalankan aplikasi jembatan Serial-to-MIDI seperti **Hairless MIDI<->Serial Bridge** (atur *Baud Rate* ke `115200`).
  2. Arahkan outputnya ke port MIDI virtual seperti **loopMIDI** (Windows) atau **IAC Driver** (macOS), lalu pilih port tersebut di dalam DAW/VST drum kamu.

---

## 5. Panduan Kalibrasi & Troubleshooting

* **Crosstalk (Pad bergetar sendiri saat pad sebelah dipukul):** Naikkan nilai pada array `threshold[]` di dalam `DIY_ESP32_Drum.ino` untuk kanal yang bersangkutan (misal dari `350` menjadi `500`–`700`). Pastikan juga dudukan pad memiliki peredam busa agar getaran rangka tidak merambat langsung ke sensor lain.
* **Double Trigger (1 pukulan menghasilkan 2 suara beruntun):** Naikkan nilai `MASK_TIME_MS` (misal dari `35` ke `50` ms) atau periksa kembali solderan resistor pull-down `1 MΩ`.
* **Suara Pelan Meski Dipukul Keras:** Turunkan nilai `maxReading[]` pada kanal tersebut (misal dari `3000` ke `2000`–`2400`) agar rentang *velocity* 127 lebih mudah dicapai.
* **Kanal Tidak Terpakai Berbunyi Acak (*Floating Pin*):** Hubungkan pin input `Y0`–`Y7` pada IC CD74HC4051 yang tidak dipasang sensor langsung ke **GND**, atau set nilai `threshold[]` kanal tersebut ke `4095`.
