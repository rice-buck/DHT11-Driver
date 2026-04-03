#include <Arduino.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <Wire.h>
#include "dht11Driver.h"

#define DHT_PIN 4
#define TEMP_WARN_C    28.0f
#define HUM_WARN_PCT   80.0f

// typedef struct {
//     uint8_t pin;
//     uint8_t intialized; //1 if intialized, 0 if not
//     float lastTempC;
//     float lastHumidity;
//     uint8_t errorCount;
//     uint8_t readCount;
// } DHT11_Handle;

// int DHTinit(DHT11_Handle *handle, uint8_t pin){
//     if(!handle) return -1;
//     handle -> pin = pin;
//     handle -> intialized = 0;
//     handle -> lastTempC = 0.0f;
//     handle -> lastHumidity = 0.0f;
//     handle -> errorCount = 0;
//     handle -> readCount = 0;
//     dht.begin();
//     handle -> intialized = 1;
//     return 0;
// }

// int dhtRead(DHT11_Handle *handle){
//     if(!handle || !(handle -> intialized))return -1;
//     float t = dht.readTemperature();
//     float h = dht.readHumidity();
//     if (isnan(t) || isnan(h)){
//         handle -> errorCount++; 
//         return -1;
//     }
//     handle -> lastTempC = t;
//     handle -> lastHumidity = h;
//     handle -> readCount++;
//     return 0;
// }

#define BUFFERSIZE 8

typedef struct{
    float tempC;
    float humid;
    uint32_t timestampMS;
}TelemSample;

typedef struct{
    TelemSample buffer[BUFFERSIZE];
    volatile uint8_t head; 
    volatile uint8_t tail;
    volatile uint8_t count;

}TelemRingBuf;

static TelemRingBuf telemBuf = {0};

int bufPush(TelemRingBuf *buf, const TelemSample *val){
    if(buf -> count >= BUFFERSIZE) return -1; //check if buffer is full
    buf -> buffer[buf->head] = *val;
    buf -> head = (buf -> head + 1) % BUFFERSIZE;
    buf -> count++;
    return 0;
}

int bufPop(TelemRingBuf *buf, TelemSample *out){
    if(buf -> count <= 0) return -1;
    *out = buf -> buffer[buf -> tail];
    buf -> tail = (buf -> tail + 1) % BUFFERSIZE;
    buf -> count--;
    return 0;
}

typedef enum {
    MODE_NOMINAL = 0,
    MODE_WARN = 1,
    MODE_ERROR = 2
} sysMode;

#define FAULT_SENSOR_READ (1 << 0)
#define FAULT_TEMP_HIGH (1 << 1)
#define FAULT_HUM_HIGH (1 << 2)

static volatile uint8_t faultFlags = 0;
static DHT11_Handle dhtDev;

sysMode evaluateMode(float temp, float hum){
    faultFlags &= ~(FAULT_TEMP_HIGH | FAULT_HUM_HIGH); //reset flag
    if(temp > TEMP_WARN_C) faultFlags |= FAULT_TEMP_HIGH; //raise high temp flag 
    if(hum > HUM_WARN_PCT) faultFlags |= FAULT_HUM_HIGH; //raise high hum flag

    if(faultFlags & FAULT_SENSOR_READ) return MODE_ERROR;
    if(faultFlags & (FAULT_TEMP_HIGH | FAULT_HUM_HIGH)) return MODE_WARN; 
    return MODE_NOMINAL; //if no errors pop up;
}

// ---- Task 1: Sensor (priority 2 — higher) ----
// Reads one DHT11 sample every 2 seconds. Pushes sample into ring buffer.
// Uses vTaskDelayUntil for deterministic 2000ms period.
void taskSensor(void *params) {
    TickType_t lastWake = xTaskGetTickCount();
    while (1){
        int returnVal = dht11_read(&dhtDev);
        if(returnVal != 0){ //failed
            faultFlags |= FAULT_SENSOR_READ;
            Serial.println("Sensor read fail!\n");
        } else {
            faultFlags &= ~FAULT_SENSOR_READ;
            TelemSample s;
            s.tempC = dhtDev.lastTempC;
            s.humid = dhtDev.lastHum;
            s.timestampMS = millis();
            if(bufPush(&telemBuf, &s) != 0){ //push to buffer
                Serial.println("Buffer full, sample lost");
            }
        }
        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(2000)); 
    }
}
// ---- Task 2: Display (priority 1 — lower) ----
// Drains ring buffer every 500ms. Displays latest reading to serial monitor.
// Always displays something. Holds last known good values popped from buffer.
void taskDisplay(void *params) {
    TickType_t lastWake = xTaskGetTickCount();
    static float temp = 0.0f;
    static float hum = 0.0f;
    static uint32_t timeStamp;
    while (1){
        TelemSample s;
        while(bufPop(&telemBuf, &s) == 0){
            temp = s.tempC;
            hum = s.humid;
            timeStamp = s.timestampMS;
        }
        //print freshest values
        sysMode mode = evaluateMode(temp, hum);
        Serial.print("Temperature = ");
        Serial.println(temp);
        Serial.print("Humidity = ");
        Serial.println(hum);
        Serial.print("At time = ");
        Serial.println(timeStamp);
        Serial.println("");

        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(500)); 
    }
}


void setup() {
    Serial.begin(115200);

    if(dht11_init(&dhtDev, DHT_PIN) != 0){
        Serial.println("DHT11 initialization failed!\n");
    }

    xTaskCreate(taskSensor, "SENSOR", 2048, NULL, 2, NULL);
    xTaskCreate(taskDisplay, "Monitor", 2048, NULL, 1, NULL);

    Serial.println("System online. Tasks running.");
}

void loop() {
    vTaskDelay(portMAX_DELAY);
}