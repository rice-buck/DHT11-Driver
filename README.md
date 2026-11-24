# DHT11-Driver
 
A from-scratch driver for the DHT11 temperature and humidity sensor on the ESP32, written in C without a third-party sensor library. The driver generates the start signal, times the sensor's single-wire response bit by bit, checks the checksum, and stores the result in a device handle. A small demo application reads the sensor on a fixed period, passes samples through a ring buffer, and prints them over serial with simple threshold-based fault flags.
 
## Repository layout
 
| File | Contents |
| --- | --- |
| `dht11Driver.h` | Public API and the `DHT11_Handle` struct. C linkage, usable from C or C++. |
| `dht11Driver.c` | Driver implementation: start signal, bit timing, checksum, decoding. |
| `main.cpp` | Demo application: periodic sampling, ring buffer, fault flags, serial output. |
 
## Hardware
 
- ESP32 development board
- DHT11 sensor (bare sensor or breakout module)
| DHT11 pin | ESP32 |
| --- | --- |
| VCC | 3.3 V |
| DATA | GPIO 4 (`DHT_PIN` in `main.cpp`) |
| GND | GND |
 
The driver enables the ESP32's internal pull-up at init, but the DHT11 datasheet calls for an external pull-up (around 10 kOhm) on the data line. Most breakout modules already include one; a bare sensor needs one added.
 
## How the driver works
 
The DHT11 talks over a single bidirectional data line. One read is a complete transaction:
 
1. **Start signal.** The ESP32 drives the line low for 18 ms, releases it high for 30 us, then switches the pin to input.
2. **Sensor response.** The DHT11 answers with roughly 80 us low followed by 80 us high. The driver waits through this with `pulseIn`.
3. **Data bits.** The sensor sends 40 bits, MSB first. Each bit starts with a short low period, and the length of the following high pulse encodes the value: about 26-28 us for a 0 and about 70 us for a 1. The driver measures each high pulse and treats anything longer than 50 us as a 1, packing the bits into a 5-byte buffer.
4. **Checksum.** The five bytes are humidity integer, humidity decimal, temperature integer, temperature decimal, and checksum. The read fails if the first four bytes do not sum to the fifth.
5. **Decode.** On success the driver stores humidity (%RH) and temperature (deg C) in the handle.
## API
 
```c
#include "dht11Driver.h"
 
typedef struct {
    uint8_t  pin;
    uint8_t  intialized;
    float    lastTempC;
    float    lastHum;
    uint32_t readCount;
    uint32_t errorCount;
} DHT11_Handle;
 
int dht11_init(DHT11_Handle *dev, uint8_t pin);
int dht11_read(DHT11_Handle *dev);
```
 
`dht11_init` binds the handle to a GPIO pin and marks it ready. Returns 0 on success, -1 if `dev` is NULL.
 
`dht11_read` performs one full transaction and, on success, updates `lastTempC` and `lastHum`. Returns 0 on success, -1 if the handle is NULL or uninitialized or the checksum does not match.
 
`readCount` and `errorCount` are part of the handle for read statistics; the driver does not update them yet.
 
The DHT11 needs at least 1 second between reads. The demo reads every 2 seconds.
 
### Minimal usage
 
```c
DHT11_Handle dht;
 
void setup() {
    Serial.begin(115200);
    dht11_init(&dht, 4);
}
 
void loop() {
    if (dht11_read(&dht) == 0) {
        Serial.printf("%.1f C  %.1f %%RH\n", dht.lastTempC, dht.lastHum);
    }
    delay(2000);
}
```
 
## Demo application
 
`main.cpp` builds a small monitoring loop on top of the driver:
 
- **Sensor task** (higher priority): reads the DHT11 every 2000 ms on a fixed period and pushes each good sample, with a millisecond timestamp, into a ring buffer. A failed read sets a sensor fault flag.
- **Display task** (lower priority): runs every 500 ms, drains the ring buffer, keeps the newest sample, and prints temperature, humidity, and timestamp over serial. It always prints the last known good values, even between new samples.
- **Ring buffer**: fixed-size circular buffer of 8 `TelemSample` entries (temperature, humidity, timestamp). Pushing to a full buffer drops the sample and logs a message.
- **Fault flags and modes**: a bitmask tracks sensor read failure, high temperature (above 28.0 C), and high humidity (above 80 %RH). `evaluateMode` maps these flags to `MODE_NOMINAL`, `MODE_WARN`, or `MODE_ERROR`.
Thresholds and the data pin are set by the `#define`s at the top of `main.cpp`.
 
### Example output
 
```
System online. Tasks running.
Temperature = 22.40
Humidity = 41.00
At time = 2013
```
 
## Building
 
The project uses the Arduino core for ESP32. With PlatformIO, for example:
 
1. Create a project with `board = esp32dev` and `framework = arduino`.
2. Place `dht11Driver.h`, `dht11Driver.c`, and `main.cpp` in `src/`.
3. Build, upload, and open the serial monitor at 115200 baud.
