#include <stdatomic.h>
#include "fancontrol.h"
#include "tmp451.h"

// Default 10-point fan curve table
const TemperaturePoint defaultTable[FAN_CURVE_POINTS] =
{
    { .temperature_c = 25, .fanLevel_f = 0.10f },
    { .temperature_c = 30, .fanLevel_f = 0.20f },
    { .temperature_c = 35, .fanLevel_f = 0.30f },
    { .temperature_c = 40, .fanLevel_f = 0.40f },
    { .temperature_c = 45, .fanLevel_f = 0.50f },
    { .temperature_c = 50, .fanLevel_f = 0.60f },
    { .temperature_c = 55, .fanLevel_f = 0.70f },
    { .temperature_c = 60, .fanLevel_f = 0.80f },
    { .temperature_c = 65, .fanLevel_f = 0.90f },
    { .temperature_c = 70, .fanLevel_f = 1.00f }
};

TemperaturePoint *fanControllerTable = NULL;

// Fan controller thread & static stack (saves heap on HOS 20.0.0+)
static Thread FanControllerThread;
static u8 g_fanThreadStack[0x4000] __attribute__((aligned(0x1000)));
static UEvent g_fanStopEvent;
static atomic_bool fanControllerThreadExit = false;
static bool g_fanThreadCreated = false;

// PSC sleep/wake monitor thread & static stack
static Thread SleepMonitorThread;
static u8 g_sleepThreadStack[0x2000] __attribute__((aligned(0x1000)));
static UEvent g_sleepStopEvent;
static atomic_bool g_systemSleeping = false;
static bool g_sleepThreadCreated = false;

static void CreateDir(const char *dir)
{
    char dirPath[PATH_MAX];
    memset(dirPath, 0, sizeof(dirPath));

    size_t len = strnlen(dir, PATH_MAX - 1);
    for (size_t i = 0; i < len; i++)
    {
        dirPath[i] = dir[i];
        dirPath[i + 1] = '\0';

        // Skip device prefix (e.g. "sdmc:/")
        if (dirPath[i] == '/' && i > 0 && dirPath[i - 1] != ':')
        {
            if (access(dirPath, F_OK) == -1)
            {
                mkdir(dirPath, 0777);
            }
        }
    }
}

static void InitLog(void)
{
    if (access(LOG_DIR, F_OK) == -1)
        CreateDir(LOG_DIR);

    if (access(LOG_FILE, F_OK) != -1)
        remove(LOG_FILE);
}

void WriteLog(const char *buffer)
{
    if (buffer == NULL)
        return;

    FILE *log = fopen(LOG_FILE, "a");
    if (log != NULL)
    {
        fprintf(log, "%s\n", buffer);
        fclose(log);
    }
}

void WriteConfigFile(TemperaturePoint *table)
{
    const TemperaturePoint *src = (table != NULL) ? table : defaultTable;

    if (access(CONFIG_DIR, F_OK) == -1)
        CreateDir(CONFIG_DIR);

    FILE *config = fopen(CONFIG_FILE, "wb");
    if (config != NULL)
    {
        fwrite(src, TABLE_SIZE, 1, config);
        fclose(config);
    }
}

void ReadConfigFile(TemperaturePoint **table_out)
{
    InitLog();

    *table_out = (TemperaturePoint *)malloc(TABLE_SIZE);
    if (*table_out == NULL)
        return;

    memcpy(*table_out, defaultTable, TABLE_SIZE);

    if (access(CONFIG_DIR, F_OK) == -1)
    {
        CreateDir(CONFIG_DIR);
        WriteConfigFile(NULL);
    }
    else if (access(CONFIG_FILE, F_OK) == -1)
    {
        WriteConfigFile(NULL);
    }
    else
    {
        FILE *config = fopen(CONFIG_FILE, "rb");
        if (config != NULL)
        {
            if (fread(*table_out, TABLE_SIZE, 1, config) != 1)
            {
                // Corrupt or legacy config size - fall back to defaults safely
                memcpy(*table_out, defaultTable, TABLE_SIZE);
            }
            fclose(config);
        }
    }
}

static void SleepMonitorThreadFunction(void *arg)
{
    (void)arg;

    // Custom module ID "FC" (FanControl) for PSC sleep/wake notifications
    const PscPmModuleId kModuleId = (PscPmModuleId)0x4643;
    PscPmModule pscModule;
    memset(&pscModule, 0, sizeof(pscModule));

    if (!serviceIsActive(pscmGetServiceSession()))
        return;

    if (R_FAILED(pscmGetPmModule(&pscModule, kModuleId, NULL, 0, true)))
        return;

    const Waiter waiters[2] = {
        waiterForEvent(&pscModule.event),
        waiterForUEvent(&g_sleepStopEvent),
    };

    while (true)
    {
        s32 idx = -1;
        Result rc = waitObjects(&idx, waiters, 2, UINT64_MAX);
        if (R_FAILED(rc))
            continue;

        if (idx == 1)
            break; // Shutdown requested

        PscPmState state = PscPmState_Awake;
        u32 flags = 0;
        if (R_FAILED(pscPmModuleGetRequest(&pscModule, &state, &flags)))
            continue;

        switch (state)
        {
            case PscPmState_ReadySleep:
            case PscPmState_ReadySleepCritical:
                atomic_store(&g_systemSleeping, true);
                break;

            case PscPmState_ReadyAwaken:
            case PscPmState_ReadyAwakenCritical:
            case PscPmState_ReadyShutdown:
                atomic_store(&g_systemSleeping, false);
                break;

            default:
                break;
        }

        // Always acknowledge immediately so HOS never stalls sleep/wake transitions
        pscPmModuleAcknowledge(&pscModule, state);

        if (state == PscPmState_ReadyShutdown)
            break;
    }

    atomic_store(&g_systemSleeping, false);
    pscPmModuleFinalize(&pscModule);
    pscPmModuleClose(&pscModule);
}

static float ComputeFanLevel(const TemperaturePoint *table, float temperatureC_f)
{
    float fanLevel = 0.0f;

    if (temperatureC_f <= (float)table[0].temperature_c)
    {
        if (table[0].temperature_c > 0 && temperatureC_f > 0.0f)
        {
            float m = table[0].fanLevel_f / (float)table[0].temperature_c;
            fanLevel = m * temperatureC_f;
        }
        else
        {
            fanLevel = table[0].fanLevel_f;
        }
    }
    else if (temperatureC_f >= (float)table[FAN_CURVE_POINTS - 1].temperature_c)
    {
        fanLevel = table[FAN_CURVE_POINTS - 1].fanLevel_f;
    }
    else
    {
        for (int i = 0; i < FAN_CURVE_POINTS - 1; i++)
        {
            float t0 = (float)table[i].temperature_c;
            float t1 = (float)table[i + 1].temperature_c;

            if (temperatureC_f >= t0 && temperatureC_f <= t1)
            {
                float dt = t1 - t0;
                if (dt > 0.0f)
                {
                    float m = (table[i + 1].fanLevel_f - table[i].fanLevel_f) / dt;
                    fanLevel = table[i].fanLevel_f + m * (temperatureC_f - t0);
                }
                else
                {
                    fanLevel = table[i + 1].fanLevel_f;
                }
                break;
            }
        }
    }

    if (fanLevel < 0.0f)
        fanLevel = 0.0f;
    else if (fanLevel > 1.0f)
        fanLevel = 1.0f;

    return fanLevel;
}

void InitFanController(TemperaturePoint *table)
{
    fanControllerTable = table;
    atomic_store(&fanControllerThreadExit, false);
    atomic_store(&g_systemSleeping, false);

    ueventCreate(&g_fanStopEvent, false);
    ueventCreate(&g_sleepStopEvent, false);

    if (R_FAILED(threadCreate(&FanControllerThread, FanControllerThreadFunction, NULL, g_fanThreadStack, sizeof(g_fanThreadStack), 0x3F, -2)))
    {
        WriteLog("Error creating FanControllerThread");
        diagAbortWithResult(MAKERESULT(Module_Libnx, LibnxError_ShouldNotHappen));
    }
    g_fanThreadCreated = true;

    if (serviceIsActive(pscmGetServiceSession()))
    {
        if (R_SUCCEEDED(threadCreate(&SleepMonitorThread, SleepMonitorThreadFunction, NULL, g_sleepThreadStack, sizeof(g_sleepThreadStack), 0x3B, -2)))
        {
            g_sleepThreadCreated = true;
        }
    }
}

void FanControllerThreadFunction(void *arg)
{
    (void)arg;

    FanController fc;
    float fanLevelSet_f = 0.0f;
    float temperatureC_f = 0.0f;
    const u64 awakeSleepTime = 250000000ULL;  // 250ms when awake
    const u64 sleepWaitTime  = 1000000000ULL; // 1s check while sleeping
    const u64 retryWaitTime  = 500000000ULL;  // 500ms backoff on transient I2C/fan errors
    bool loggedTempErr = false;
    bool loggedFanErr  = false;

    Result rs = fanOpenController(&fc, 0x3D000001);
    if (R_FAILED(rs))
    {
        WriteLog("Error opening fanController");
        diagAbortWithResult(MAKERESULT(Module_Libnx, LibnxError_ShouldNotHappen));
    }

    Waiter stopWaiter = waiterForUEvent(&g_fanStopEvent);

    while (!atomic_load(&fanControllerThreadExit))
    {
        if (atomic_load(&g_systemSleeping))
        {
            waitSingle(stopWaiter, sleepWaitTime);
            continue;
        }

        rs = Tmp451GetSocTemp(&temperatureC_f);
        if (R_FAILED(rs))
        {
            if (!loggedTempErr)
            {
                WriteLog("Tmp451GetSocTemp transient error (retrying)");
                loggedTempErr = true;
            }
            waitSingle(stopWaiter, retryWaitTime);
            continue;
        }
        loggedTempErr = false;

        fanLevelSet_f = ComputeFanLevel(fanControllerTable, temperatureC_f);

        rs = fanControllerSetRotationSpeedLevel(&fc, fanLevelSet_f);
        if (R_FAILED(rs))
        {
            if (!loggedFanErr)
            {
                WriteLog("fanControllerSetRotationSpeedLevel transient error (retrying)");
                loggedFanErr = true;
            }
            waitSingle(stopWaiter, retryWaitTime);
            continue;
        }
        loggedFanErr = false;

        waitSingle(stopWaiter, awakeSleepTime);
    }

    fanControllerClose(&fc);
}

void StartFanControllerThread(void)
{
    if (g_sleepThreadCreated)
    {
        threadStart(&SleepMonitorThread);
    }

    if (R_FAILED(threadStart(&FanControllerThread)))
    {
        WriteLog("Error starting FanControllerThread");
        diagAbortWithResult(MAKERESULT(Module_Libnx, LibnxError_ShouldNotHappen));
    }
}

void CloseFanControllerThread(void)
{
    atomic_store(&fanControllerThreadExit, true);
    ueventSignal(&g_fanStopEvent);
    ueventSignal(&g_sleepStopEvent);

    if (g_fanThreadCreated)
    {
        threadWaitForExit(&FanControllerThread);
        threadClose(&FanControllerThread);
        g_fanThreadCreated = false;
    }

    if (g_sleepThreadCreated)
    {
        threadWaitForExit(&SleepMonitorThread);
        threadClose(&SleepMonitorThread);
        g_sleepThreadCreated = false;
    }

    atomic_store(&fanControllerThreadExit, false);

    if (fanControllerTable != NULL)
    {
        free(fanControllerTable);
        fanControllerTable = NULL;
    }
}

void WaitFanController(void)
{
    if (g_fanThreadCreated)
    {
        if (R_FAILED(threadWaitForExit(&FanControllerThread)))
        {
            WriteLog("Error waiting fanControllerThread");
            diagAbortWithResult(MAKERESULT(Module_Libnx, LibnxError_ShouldNotHappen));
        }
    }
}
