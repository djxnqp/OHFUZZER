#include "los_base.h"
#include "los_task.h"
#include "los_clock.h"
#include "los_tick.h"
#include "los_atomic.h"
#include "los_debug.h"

// 用于控制不同场景的配置组合
#define CONFIG_CASES 4
typedef struct {
    UINT32 sysClock;                  // 系统主时钟频率 (Hz)
    UINT32 tickPerSecond;             // 每秒Tick数
    BOOL hwTimeEnabled;               // 是否使能硬件定时器
    UINT32 delayBeforeTest;           // 测试前延迟
} TestConfig;

// 不同配置场景的参数组合
TestConfig testScenarios[CONFIG_CASES] = {
    {12000000, 100, TRUE, 0},         // 基础场景
    {50000000, 1000, FALSE, 100},     // 高Tick低硬件时钟
    {133000000, 10000, TRUE, 500},    // 超高频率场景
    {8000000, 50, TRUE, 0}            // 极端低频率场景
};

// 用于记录测试数据的结构
typedef struct {
    UINT64 nanosec;                   // 返回的纳秒值
    UINT64 tickCount;                 // 当前系统Tick数
    UINT32 cyclePerTick;              // 每Tick的cycle数
    UINT32 sysClock;                  // 当前系统主时钟
    StatusTsk testStatus;             // 测试执行状态
} TestResult;

// 路径覆盖点定义
typedef enum {
    COV_TICK_OVERFLOW,               // 处理Tick溢出场景
    COV_CYCLE_CALCULATION,           // 检查cycle计算精度
    COV_NANSEC_RANGE,                // 验证纳秒范围合理性
    COV_CONFIG_CHECK,                // 基础配置校验
    COV_EDGE_CASE                   // 边界条件测试
} CoveragePoints;

// 通用测试框架
VOID CurrNanosec_Fuzzer(VOID)
{
    TestResult results[CONFIG_CASES];
    UINT32 index = 0;
    UINT64 diff = 0;

    for (TestConfig scenario : testScenarios) {
        // 配置系统参数（需要实现参数注入）
        OS_SYS_CLOCK = scenario.sysClock;
        LOSCFG_BASE_CORE_TICK_PER_SECOND = scenario.tickPerSecond;
        LOSCFG_BASE_CORE_TICK_HW_TIME = scenario.hwTimeEnabled;
        
        // 初始化时间系统
        LosTaskDelay(scenario.delayBeforeTest);
        
        // 获取测试数据
        results[index].tickCount = LOS_TickCountGet();
        results[index].cyclePerTick = LOS_CyclePerTickGet();
        results[index].nanosec = LOS_CurrNanosec();
        results[index].sysClock = OS_SYS_CLOCK;
        results[index].testStatus = LOS_OK;

        // 检查cyclePerTick有效性
        if (results[index].cyclePerTick == 0) {
            results[index].testStatus = LOS_ERRNO_INVALID_PARAMS;
        }

        // 路径1：验证纳秒时间递增
        if (index > 0) {
            diff = results[index].nanosec - results[index-1].nanosec;
            if (diff < 10000000) { // 期望每次至少增加10ms
                results[index].testStatus = LOS_ERRNO_TIMEOUT;
            }
        }

        // 路径2：验证不同配置下的比例一致性
        if (results[index].cyclePerTick != 0) {
            UINT64 expectedNsec = (results[index].tickCount * 1e9) 
                                / LOSCFG_BASE_CORE_TICK_PER_SECOND;
            if (results[index].nanosec < expectedNsec || 
                results[index].nanosec > expectedNsec + 500000) {
                results[index].testStatus = LOS_ERRNO_NOT_FOUND;
            }
        }

        // 路径3：极端条件校验
        if (LOSCFG_BASE_CORE_TICK_PER_SECOND < 10) {
            results[index].testStatus = LOS_ERRNO_NO_LIMIT;
        }

        index++;
    }

    // 汇总测试结果
    for (index = 0; index < CONFIG_CASES; index++) {
        dprintf("Config[%u]: Clock=%uM Hz, TicksPerSec=%u, ", 
            index, results[index].sysClock/1e6, 
            LOSCFG_BASE_CORE_TICK_PER_SECOND);

        dprintf("TestStatus=0x%x, CurrentNanoSec=%llu, ", 
            results[index].testStatus, results[index].nanosec);

        dprintf("TickCount=%llu\n", results[index].tickCount);
    }

    // 退出测试
    LosTaskDelay(100);
    return;
}

// 测试入口
UINT32 CurrNanosec_TestEntry(VOID)
{
    LosTaskHandle testHandle;    
    UINT32 taskID;
    CHAR taskName[] = "CurrNanoTest";
    
    // 创建测试任务
    LosTaskCreate(&taskID, taskName, CurrNanosec_Fuzzer, 
                 1024, 10, &testHandle);

    return LOS_OK;
}
