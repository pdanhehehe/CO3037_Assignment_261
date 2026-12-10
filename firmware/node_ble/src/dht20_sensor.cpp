#include "dht20_sensor.h"

#include <Arduino.h>
#include <DHT20.h>
#include <Wire.h>
#include <math.h>

#if __has_include("config.h")
#include "config.h"
#else
#error "Copy include/config.example.h to include/config.h"
#endif

namespace {
DHT20 g_dht(&Wire);
}  // namespace

bool dht20SensorInit() {
    Wire.begin(DHT20_SDA_PIN, DHT20_SCL_PIN);
    const bool ok = g_dht.begin();
    Serial.printf("[DHT20] I2C SDA=%d SCL=%d init=%s\n",
                  DHT20_SDA_PIN, DHT20_SCL_PIN, ok ? "OK" : "FAIL");
    return ok;
}

bool dht20SensorRead(float &out_temp_c, float &out_hum_pct, int &out_error_code) {
    out_error_code = g_dht.read();
    if (out_error_code != DHT20_OK) {
        return false;
    }

    const float t = g_dht.getTemperature();
    const float h = g_dht.getHumidity();
    if (isnan(t) || isnan(h)) {
        out_error_code = DHT20_ERROR_CONNECT;
        return false;
    }

    out_temp_c = t;
    out_hum_pct = h;
    return true;
}
