#include "los_event.h"
#include "los_task.h"
#include "securec.h"
#include "stdio.h"
#include <stdlib.h>
#include <time.h>

// 模糊测试驱动定义的测试参数范围
#define MAX_EVENT_ID 0x7FFFFFFF  // 避免使用第26位以上(根据文档要求保留第25位不可用)
#define MAX_TASKS 5

// 事件控制块数组(用于并发测试)
EVENT_CB_S g_events[MAX_EVENT_ID];

// 异常情况触发器
typedef enum {
    TRIGGER_NONE,
    TRIGGER_NULL_PTR,
    TRIGGER_BAD_ID,
    TRIGGER_INVALID_MODE,
    TRIGGER_BUSY_READ
} TestTrigger;

// 模糊测试参数结构体
typedef struct {
    EVENT_CB_S *pEvent;        // 事件控制块指针
    UINT32 uwEventMask;        // 事件掩码
    UINT16 usWaitMode;         // 等待模式
    UINT32 uwTimeout;          // 超时时间
    TestTrigger trigger;       // 人工引入的异常类型
} FuzzParams;

// 日志回调函数（记录异常输出）
typedef void (*LogCallback)(const char*);

// 线程安全日志记录
void SafeLogCallback(const char* message) {
    printf("[FUZZ] %s\n", message);
}

// 事件回调函数（用于并发测试）
VOID EventTask(VOID *arg) {
    FuzzParams *params = (FuzzParams*)arg;
    
    // 测试LOS_EventRead异常路径
    if (params->trigger == TRIGGER_BUSY_READ) {
        LOS_EventRead(params->pEvent, params->uwEventMask, 
                      params->usWaitMode, params->uwTimeout);
        SafeLogCallback("Busy read triggered without event write");
        return;
    }

    // 标准事件读取流程
    UINT32 ret = LOS_EventRead(params->pEvent, params->uwEventMask, 
                               params->usWaitMode, params->uwTimeout);
    
    if (ret == LOS_ERRNO_EVENT_READ_TIMEOUT) {
        SafeLogCallback("Event read timeout occurred");
    } else if (ret != params->uwEventMask) {
        SafeLogCallback("Event read returned unexpected result");
    } else {
        SafeLogCallback("Event read successful");
    }

    // 清理测试资源
    free(arg);
}

// 模糊测试启动函数
UINT32 FuzzTestEntryPoint(LogCallback logCb, int testRounds) {
    srand((unsigned int)time(NULL));  // 初始化随机数种子
    
    UINT32 taskIds[MAX_TASKS] = {0};
    FuzzParams *paramArray[MAX_TASKS];
    
    // 创建多个测试任务
    for(int i = 0; i < testRounds; i++) {
        FuzzParams *params = calloc(1, sizeof(FuzzParams));
        paramArray[i] = params;
        
        // 随机生成测试参数
        params->uwEventMask = rand() & MAX_EVENT_ID;
        params->usWaitMode = (rand() % 3) ? LOS_WAITMODE_OR : ((rand() % 2) ? LOS_WAITMODE_AND : 0);
        params->uwTimeout = rand() % 0xFFFF;
        
        // 人工异常注入
        params->trigger = (TestTrigger)(rand() % 5);
        
        // 处理特殊情况下的测试参数
        switch(params->trigger) {
            case TRIGGER_NULL_PTR:
                params->pEvent = NULL;
                break;
            case TRIGGER_BAD_ID:
                params->pEvent = (EVENT_CB_S*)((rand() & 0xFFF) + 1);
                break;
            default:
                if (!LOS_EventInit(&g_events[i])) {
                    params->pEvent = &g_events[i];
                } else {
                    logCb("Failed to initialize event for fuzzing");
                    return LOS_NOK;
                }
                break;
        }
        
        // 创建测试任务
        TSK_INIT_PARAM_S task = {0};
        task.pfnTaskEntry = (TSK_ENTRY_FUNC)EventTask;
        task.pcName = "FuzzEventTask";
        task.uwStackSize = OS_TSK_DEFAULT_STACK_SIZE;
        task.usTaskPrio = (rand() % 10) + 1;
        task.p_arg = params;
        
        if (LOS_TaskCreate(&taskIds[i], &task) != LOS_OK) {
            logCb("Failed to create fuzz task");
            return LOS_NOK;
        }
    }
    
    // 模拟多线程并发测试
    UINT32 delay = 0;
    
    // 随机触发异常事件写入
    for(int i = 0; i < testRounds; i++) {
        if (rand() % 2) {
            delay += rand() % 20;  // 模拟时间延迟
            LOS_TaskDelay(delay);
            
            if (g_events[i].uwEventID) {
                // 测试异常写事件
                if (i % 3 == 0) {
                    UINT32 invalidMask = 0x80000000;  // 设置保留位异常
                    LOS_EventWrite(&g_events[i], invalidMask);
                } else {
                    LOS_EventWrite(&g_events[i], g_events[i].uwEventID);
                }
            }
        }
    }
    
    // 等待所有任务完成
    for(int i = 0; i < testRounds; i++) {
        LOS_TaskDelete(taskIds[i]);
    }
    
    return LOS_OK;
}

int main(void) {
    printf("Starting LiteOS Event Fuzz Testing...\n");
    
    if (FuzzTestEntryPoint(SafeLogCallback, 50) == LOS_OK) {
        printf("All fuzzing rounds completed\n");
        return 0;
    }
    
    printf("Fuzz Testing encountered errors\n");
    return 1;
}
