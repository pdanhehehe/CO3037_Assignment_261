#pragma once

bool dht20SensorInit();
bool dht20SensorRead(float &out_temp_c, float &out_hum_pct, int &out_error_code);
