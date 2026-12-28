# Multi-Threaded Wireless IoT Edge Node (ESP32 / ESP-IDF)

A production-oriented, multi-threaded embedded firmware architecture built on the **ESP32 (ESP-IDF v6.1+)** and **FreeRTOS**. This project decouples deterministic I2C inertial sensor acquisition from cloud telemetry packaging using thread-safe FreeRTOS queues—eliminating blocking delays and race conditions common in single-loop prototypes.

---

## Key Engineering Features
* **Native ESP-IDF v6.1 I2C Master Driver:** Uses the modern `driver/i2c_master.h` bus/device handle architecture at 400 kHz Fast Mode with `WHO_AM_I` (`0x68`) hardware verification.
* **Deterministic FreeRTOS Task Separation:** Isolates high-priority hardware acquisition (`sensor_task`, Priority 5) from telemetry serialization (`telemetry_task`, Priority 3).
* **Thread-Safe Inter-Task Communication:** Transfers structured 3-axis accelerometer frames (`imu_sample_t`) via a 10-element FreeRTOS queue (`xQueueSend` / `xQueueReceive`) with zero shared global variables.
* **Zero-Heap JSON Serialization:** Formats deterministic, cloud-ready JSON payloads into static buffers (`snprintf`) to prevent long-term heap fragmentation.
* **Logic Analyzer Verified:** Designed for direct I2C bus verification (`SDA`/`SCL` framing, ACK/NACK timing) using Sigrok PulseView.

---

## System Architecture

```text
+-------------------+       I2C (400 kHz)       +-----------------------------------+

|   MPU-6050 IMU    | ------------------------> |  Task 1: sensor_acquisition_task  |
| (3-Axis Accel/Gyr)|      GPIO 21 (SDA)        |  - Wakes sensor & polls 6-byte    |
|   Addr: 0x68      |      GPIO 22 (SCL)        |    raw X/Y/Z registers @ 2 Hz     |
+-------------------+                           |  - Converts LSB to physical 'g'   |
                                                +-----------------------------------+
                                                                  |
                                                        xQueueSend(&sample)
                                                                  v
                                                +-----------------------------------+

                                                |      FreeRTOS Queue (Depth: 10)   |
                                                |      Struct: imu_sample_t         |
                                                +-----------------------------------+
                                                                  |
                                                        xQueueReceive(&rx_sample)
                                                                  v
+-------------------+     JSON / MQTT (TLS)     +-----------------------------------+

|  Cloud / Broker   | <------------------------ |  Task 2: telemetry_json_task      |
|  Telemetry Sink   |     {"device":...}        |  - Wakes on queue event (0% idle) |
+-------------------+                           |  - Serializes JSON payload        |
                                                +-----------------------------------+
```

---

## Hardware Pinout & Wiring

| MPU-6050 Pin | ESP32-WROOM-32 Pin | Function |
| :--- | :--- | :--- |
| **VCC** | `3V3` | 3.3V Regulated Power |
| **GND** | `GND` | Common Ground |
| **SDA** | `GPIO 21` | I2C Serial Data (Internal Pull-up Enabled) |
| **SCL** | `GPIO 22` | I2C Serial Clock (400 kHz) |

---

## Build & Flash Instructions

### Prerequisites
* **Framework:** Espressif ESP-IDF v6.1.1+
* **IDE:** Visual Studio Code with the official ESP-IDF Extension
* **Target Hardware:** ESP32-WROOM-32 DevKit + MPU-6050 Sensor

### Steps
1. Clone this repository:
   ```bash
   git clone https://github.com
   cd esp32-freertos-iot-edge-node
   ```
2. Set the target chip and build the firmware:
   ```bash
   idf.py set-target esp32
   idf.py build
   ```
3. Flash to your ESP32 board and open the serial monitor (replace `COMx` with your port):
   ```bash
   idf.py -p COMx flash monitor
   ```

---

## Roadmap
- [x] Native ESP-IDF v6.1 I2C Master driver for MPU-6050
- [x] Multi-task FreeRTOS Producer–Consumer pipeline with structured queues
- [x] Deterministic JSON telemetry formatting
- [ ] Wi-Fi Station manager with automatic reconnect & MQTT/TLS client integration
- [ ] Sigrok PulseView I2C timing captures and hardware demo benchmarks

---

## Author
**Dr. Nalini Anand (Ph.D., ECE)** — *Embedded Systems & Firmware Consultant (STM32, ESP32, FreeRTOS, Edge DSP)*
