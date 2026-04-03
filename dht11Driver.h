#ifndef DHT11_DRIVER_H
#define DHT11_DRIVER_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct{
    uint8_t pin;
    uint8_t intialized;
    float lastTempC;
    float lastHum;
    uint32_t readCount;
    uint32_t errorCount;
}DHT11_Handle;

int dht11_init(DHT11_Handle *dev, uint8_t pin);

int dht11_read(DHT11_Handle *dev);


#ifdef __cplusplus
}
#endif

#endif