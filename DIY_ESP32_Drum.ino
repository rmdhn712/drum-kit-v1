#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include <BLE2902.h>

// ==========================================
// KONFIGURASI PIN ESP32
// ==========================================
const int S0_PIN = 25;
const int S1_PIN = 26;
const int S2_PIN = 27;

const int MUX1_OUT = 34; // Kanal 0 - 7
const int MUX2_OUT = 35; // Kanal 8 - 15
const int HIHAT_PEDAL_PIN = 32;

// ==========================================
// KONFIGURASI PARAMETER DRUM & SENSITIVITAS
// ==========================================
const int NUM_PADS = 16;

// Mapping Nada MIDI Standar General MIDI (GM Drum Map)
// Ubah angka sesuai kebutuhan pad kamu
const byte midiNotes[NUM_PADS] = {
  36, // Ch 0: Kick Drum (Bass Drum 1)
  38, // Ch 1: Snare Head
  40, // Ch 2: Snare Rim
  42, // Ch 3: Closed Hi-Hat (Pad)
  46, // Ch 4: Open Hi-Hat (Pad)
  48, // Ch 5: High Tom
  45, // Ch 6: Mid Tom
  43, // Ch 7: Floor Tom
  49, // Ch 8: Crash Cymbal 1
  57, // Ch 9: Crash Cymbal 2
  51, // Ch 10: Ride Cymbal Bow
  53, // Ch 11: Ride Bell
  55, // Ch 12: Splash Cymbal
  52, // Ch 13: China Cymbal
  37, // Ch 14: Side Stick / Cross Stick
  39  // Ch 15: Hand Clap / Tambourine
};

// Pengaturan Sensitivitas Per Kanal (0 - 4095 pada ADC 12-bit ESP32)
// Naikkan threshold jika terjadi false trigger / crosstalk
const int threshold[NUM_PADS] = {
  350, 300, 350, 300, 300, 320, 320, 320,
  350, 350, 350, 350, 350, 350, 350, 350
};

// Batas atas pukulan terkeras (untuk kalibrasi velocity 127)
const int maxReading[NUM_PADS] = {
  3200, 3000, 3000, 2800, 2800, 3000, 3000, 3000,
  3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000
};

// Waktu pemindaian puncak pukulan (mikrodetik) & waktu anti-pantul (milidetik)
const unsigned long SCAN_TIME_US = 2500; // 2.5 ms untuk menangkap puncak gelombang piezo
const unsigned long MASK_TIME_MS = 35;   // 35 ms jeda agar tidak double trigger

// Variabel status tiap pad
int peakValue[NUM_PADS];
unsigned long triggerStartTime[NUM_PADS];
unsigned long lastHitTime[NUM_PADS];
bool isScanning[NUM_PADS];

// Variabel Pedal Hi-Hat
int lastHiHatCC = -1;
unsigned long lastPedalRead = 0;

// ==========================================
// KONFIGURASI BLE MIDI
// ==========================================
#define MIDI_SERVICE_UUID        "03b80e5a-ede8-4b33-a751-6ce34ec4c700"
#define MIDI_CHARACTERISTIC_UUID "7772e5db-3868-4112-a1a9-f2669d106bf3"

BLECharacteristic *pCharacteristic;
bool deviceConnected = false;

class MyServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) { deviceConnected = true; }
    void onDisconnect(BLEServer* pServer) {
      deviceConnected = false;
      BLEDevice::startAdvertising(); // Siarkan ulang jika terputus
    }
};

// Fungsi kirim pesan MIDI (Note On / Note Off / CC)
void sendMidiMessage(byte status, byte data1, byte data2) {
  // 1. Kirim via BLE MIDI (untuk HP Android/iOS atau PC Bluetooth)
  if (deviceConnected) {
    uint8_t midiPacket[] = {
      0x80, // Header timestamp
      0x80, // Timestamp low
      status,
      data1,
      data2
    };
    pCharacteristic->setValue(midiPacket, 5);
    pCharacteristic->notify();
  }

  // 2. Kirim juga via Serial USB (115200 baud) untuk Hairless MIDI / debugging
  Serial.write(status);
  Serial.write(data1);
  Serial.write(data2);
}

// Fungsi memilih kanal pada IC CD74HC4051 (0 - 7)
void selectMuxChannel(int channel) {
  digitalWrite(S0_PIN, bitRead(channel, 0));
  digitalWrite(S1_PIN, bitRead(channel, 1));
  digitalWrite(S2_PIN, bitRead(channel, 2));
  delayMicroseconds(5); // Waktu stabilisasi switching multiplexer
}

void setup() {
  Serial.begin(115200);

  pinMode(S0_PIN, OUTPUT);
  pinMode(S1_PIN, OUTPUT);
  pinMode(S2_PIN, OUTPUT);

  // Resolusi ADC ESP32 12-bit (0 - 4095)
  analogReadResolution(12);

  for (int i = 0; i < NUM_PADS; i++) {
    peakValue[i] = 0;
    isScanning[i] = false;
    lastHitTime[i] = 0;
  }

  // Inisialisasi BLE MIDI Server
  BLEDevice::init("DIY ESP32 Drum");
  BLEServer *pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());

  BLEService *pService = pServer->createService(MIDI_SERVICE_UUID);
  pCharacteristic = pService->createCharacteristic(
                      MIDI_CHARACTERISTIC_UUID,
                      BLECharacteristic::PROPERTY_READ   |
                      BLECharacteristic::PROPERTY_WRITE  |
                      BLECharacteristic::PROPERTY_NOTIFY |
                      BLECharacteristic::PROPERTY_WRITE_NR
                    );
  pCharacteristic->addDescriptor(new BLE2902());
  pService->start();

  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(MIDI_SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  BLEDevice::startAdvertising();
}

void loop() {
  unsigned long currentMillis = millis();
  unsigned long currentMicros = micros();

  // 1. Pindai ke-16 kanal piezo melalui 2 Multiplexer
  for (int ch = 0; ch < 8; ch++) {
    selectMuxChannel(ch);

    // Baca Mux 1 (Pad 0-7) dan Mux 2 (Pad 8-15)
    int readings[2] = { analogRead(MUX1_OUT), analogRead(MUX2_OUT) };

    for (int m = 0; m < 2; m++) {
      int padIndex = ch + (m * 8);
      int val = readings[m];

      // Abaikan pembacaan selama masa mask time (mencegah double trigger)
      if (currentMillis - lastHitTime[padIndex] < MASK_TIME_MS) {
        continue;
      }

      if (!isScanning[padIndex]) {
        // Mulai deteksi jika getaran melewati ambang batas (threshold)
        if (val > threshold[padIndex]) {
          isScanning[padIndex] = true;
          triggerStartTime[padIndex] = currentMicros;
          peakValue[padIndex] = val;
        }
      } else {
        // Cari nilai puncak tertinggi selama SCAN_TIME_US
        if (val > peakValue[padIndex]) {
          peakValue[padIndex] = val;
        }

        // Jika waktu pemindaian puncak selesai, hitung velocity & kirim MIDI
        if (currentMicros - triggerStartTime[padIndex] >= SCAN_TIME_US) {
          int velocity = map(peakValue[padIndex], threshold[padIndex], maxReading[padIndex], 15, 127);
          velocity = constrain(velocity, 1, 127);

          // Kirim MIDI Note On (Channel 10 Drum = 0x99)
          sendMidiMessage(0x99, midiNotes[padIndex], (byte)velocity);
          // Kirim MIDI Note Off segera setelahnya (0x89)
          sendMidiMessage(0x89, midiNotes[padIndex], 0);

          isScanning[padIndex] = false;
          peakValue[padIndex] = 0;
          lastHitTime[padIndex] = currentMillis;
        }
      }
    }
  }

  // 2. Baca Pedal Hi-Hat setiap 15ms (MIDI CC#4 Foot Controller)
  if (currentMillis - lastPedalRead >= 15) {
    lastPedalRead = currentMillis;
    int rawPedal = analogRead(HIHAT_PEDAL_PIN);
    int ccValue = map(rawPedal, 100, 3900, 0, 127);
    ccValue = constrain(ccValue, 0, 127);

    // Kirim data hanya jika posisi pedal berubah signifikan (menghemat bandwidth MIDI)
    if (abs(ccValue - lastHiHatCC) >= 2) {
      sendMidiMessage(0xB9, 4, (byte)ccValue); // 0xB9 = Control Change Ch 10, CC#4
      lastHiHatCC = ccValue;
    }
  }
}
