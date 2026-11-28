#pragma once

#include <tesla.hpp>
#include <switch.h>
#include <stdio.h>
#include <fancontrol.h>
#include "pwm.h"

#define SysFanControlID       0x00FF0000B378D640
#define SysFanControlFlagsDir "sdmc:/atmosphere/contents/00FF0000B378D640/flags"
#define SysFanControlB2FPath  "sdmc:/atmosphere/contents/00FF0000B378D640/flags/boot2.flag"

u64 IsRunning();
void CreateB2F();
void RemoveB2F();

// Temperature and fan speed reading functions
bool InitializeSensors();
float GetSOCTemperature();
float GetFanSpeed();
void CloseSensors();
