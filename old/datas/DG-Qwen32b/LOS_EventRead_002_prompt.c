#include "los_event.h"
#include "los_task.h"
#include "securec.h"
#include <stdio.h>
#include <stdint.h>
#include <unistd.h>

#define MAX_EVENT_TYPES 0x3FFFFFFF // 避开第25位

// 事件控制结构体
EVENT_CB_S g_eventCtl;

// 非阻塞模式测试标志
volatile uint32_t g_testComplete = 0;

// 事件参数生成器（用于模糊测试）
typedef struct {
    uint32_t eventType;      // 事件类型掩码
    uint16_t waitMode;       // 等待模式
    uint32_t timeout;        // 超时时间
} EventTestCase;

// 定义多种测试案例
EventTestCase testCases[] = {
    // AND模式测试
    {0x00000001, LOS_WAITMODE_AND, 0},
    {0x00000003, LOS_WAITMODE_AND, 10},
    {0x80000000, LOS_WAITMODE_AND, 100},
    
    // OR模式测试
    {0x00000003, LOS_WAITMODE_OR, 0},
    {0x000000F0, LOS_WAITMODE_OR, 5},
    
    // 临界值测试
    {MAX_EVENT_TYPES, LOS_WAITMODE_AND, 1},
    {MAX_EVENT_TYPES>>1, LOS_WAITMODE_OR, 2},
    
    // 异常模式测试
    {0x10000000, LOS_WAITMODE_AND, 5}, // 第25位置1测试
    {0xFFFFFFFF, LOS_WAITMODE_OR, 2},  // 全1掩码测试
};

// 模糊测试任务入口
VOID FuzzTestTask(VOID)
{
    uint32_t event;
    int i;
    
    for (i = 0; i < sizeof(testCases)/sizeof(EventTestCase); i++) {
        // 写入事件
        LOS_EventWrite(&g_eventCtl, testCases[i].eventType);
        
        // 延时触发异步条件
        usleep(100 * testCases[i].timeout);
        
        // 尝试读取事件
        int mode = 0; 
        while (mode < 2) {
            event = LOS_EventRead(
                &g_eventCtl,
                testCases[i].eventType,
                testCases[i].waitMode | mode,
                testCases[i].timeout
            );
            
            if ((event & MAX_EVENT_TYPES) != testCases[i].eventType) {
                printf("Unexpected event: 0x%x vs expected 0x%x", event, testCases[i].eventType);
            }
            
            // 清除事件
            LOS_EventClear(&g_eventCtl, ~g_eventCtl .event);
            
            // 尝试不同的阻塞模式
            mode++;
            usleep(50000);
        }
    }
    
    g_testComplete = 1;
}

// 主测试函数
int Example_Fuzz()
{
    // 任务属性配置
    TSK_INIT_PARAM_S taskInfo = {0};
    
    taskInfo.pfnTaskEntry = (TSK_ENTRY_FUNC)FuzzTestTask;
    taskInfo.uwStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    taskInfo.pcName = "eventFuzzer";
    taskInfo.usCoreMask = 0; // 非特定核心
    taskInfo.uwResved = 0;
    taskInfo.ucPrio = LOSCFG_BASE_CORE_TSK_DEFAULT_PRIO;

    // 事件控制块初始化
    if (LOS_EventInit(&g_eventCtl) != LOS_OK) {
        printf("Event init failed\n");
        return -1;
    }

    // 创建测试任务
    if (LOS_TaskCreate(&taskInfo, NULL) != LOS_OK) {
        printf("Task create failed\n");
        LOS_EventDestroy(&g_eventCtl);
        return -1;
    }

    // 等待测试完成
    while (!g_testComplete) {
        LOS_TaskDelay(10); // 降低CPU占用
    }

    // 清理资源
    LOS_EventDestroy(&g_eventCtl);
    return 0;
}

// 新增main函数
int main(void)
{
    return Example_Fuzz();
}
