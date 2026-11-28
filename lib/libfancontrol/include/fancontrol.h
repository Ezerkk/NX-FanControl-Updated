#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <math.h>
#include <sys/stat.h>
#include <sys/syslimits.h>

#include <switch.h>

#define LOG_DIR          "sdmc:/config/NX-FanControl/"
#define LOG_FILE         "sdmc:/config/NX-FanControl/log.txt"
#define CONFIG_DIR       "sdmc:/config/NX-FanControl/"
#define CONFIG_FILE      "sdmc:/config/NX-FanControl/config.dat"
#define FAN_CURVE_POINTS 10
#define TABLE_SIZE       (sizeof(TemperaturePoint) * FAN_CURVE_POINTS)

typedef struct
{
    int     temperature_c;
    float   fanLevel_f;
} TemperaturePoint;

void WriteConfigFile(TemperaturePoint *table);
void ReadConfigFile(TemperaturePoint **table_out);

void InitFanController(TemperaturePoint *table);
void FanControllerThreadFunction(void*);
void StartFanControllerThread(void);
void CloseFanControllerThread(void);
void WaitFanController(void);
void WriteLog(const char *buffer);

#ifdef __cplusplus
}
#endif
