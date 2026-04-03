#include "dht11Driver.h"
#include <Arduino.h>

int dht11_init(DHT11_Handle *dev, uint8_t pin){
    if(!dev) return -1;
    dev -> pin = pin;
    dev -> intialized = 1;
    dev -> errorCount = 0;
    pinMode(dev -> pin, INPUT_PULLUP);
    return 0; 
}

int dht11_read(DHT11_Handle *dev){
    if (!dev || dev -> intialized != 1) return -1;

    uint8_t buf[5] = {0}; //40 bits of data 

    //Send Start Signal (18ms LOW)
    pinMode(dev -> pin, OUTPUT);
    digitalWrite(dev -> pin, LOW);
    delay(18);
    digitalWrite(dev -> pin, HIGH);
    delayMicroseconds(30);
    pinMode(dev -> pin, INPUT);

    
    //Wait for DHT11 Response (80us LOW, 80us HIGH)
    pulseIn(dev -> pin, HIGH, 1000000); //waits for LOW to HIGH transition

    //Read 40 bits of data using a timing loop
    for(int i = 0; i < 40; ++i){
        uint32_t duration = pulseIn(dev->pin, HIGH, 1000);

        if(duration > 50) {//if duration of HIGH pulse is longer than 50us its a 1
            buf[i / 8] |= (1 << (7 - (i % 8))); //first bit sent is the MSB, so place first bit in place 7
        }
    }
        if(buf[0] + buf[1] + buf[2] + buf[3] != buf[4]) return -1;

        // Data Assignment
        dev->lastHum = (float)buf[0] + (float)buf[1]/10.0f; // Integer + Decimal parts
        dev->lastTempC = (float)buf[2] + (float)buf[3]/10.0f;

    return 0; //success
}

