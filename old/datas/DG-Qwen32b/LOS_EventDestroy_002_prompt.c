#include "los_event.h"
#include "los_task.h"
#include "securec.h"
#include "los_printf.h"
#include <stdlib.h>
#include <string.h>

#define MAX_TASKS        5
#define EVENT_MASK_VALIDBIT 0x020  // 第25位不能使用（位索引25为0x20）
#define INVALID_EVENT ((EVENT_CB_S*)0xFFFFFFFF)

// 全局事件控制块数组
EVENT_CB_S g_events[MAX_TASKS];
UINT32 g_activeEvents[MAX_TASKS] = {0};

// 全局任务状态
UINT32 g_taskIds[MAX_TASKS] = {0};
UINT32 g_taskCount = 0;

// 模糊测试输入生成器
void* FuzzDataGenerator() {
    static size_t index = 0;
    static const size_t data_size = 1024;
    static unsigned char data[data_size];
    
    // 初始化测试数据（可替换为更复杂的生成逻辑）
    if (index == 0 && data_size > 0) {
        for (size_t i = 0; i < data_size; i++) {
            data[i] = (unsigned char)(rand() % 0x100);
        }
    }

    return &data[index++ % data_size];
}

// 模拟多线程并发调用
void TaskEntryConcurrentDestory(VOID)
{
    EVENT_CB_S *pEvent;
    UINT32 eventIndex = g_taskCount++;
    
    // 模拟随机事件初始化
    if (rand() % 3 == 0) {
        LOS_EventInit(&g_events[eventIndex]);
        g_activeEvents[eventIndex] = 1;
    }

    // 模拟随机事件操作
    switch (rand() % 5) {
        case 0: {
            // 写事件
            UINT32 eventMask = rand() & ~(EVENT_MASK_VALIDBIT);
            LOS_EventWrite(&g_events[eventIndex], eventMask);
            break;
        }
        case 1: {
            // 读事件
            UINT32 eventMask = rand() & ~(EVENT_MASK_VALIDBIT);
            LOS_EventRead(&g_events[eventIndex], eventMask, 
                         (rand() % 2 == 0 ? LOS_WAITMODE_AND : LOS_WAITMODE_OR), 
                         (rand() % 0xFFFF));
            break;
        }
        case 2: {
            // 清除事件
            UINT32 eventMask = rand() & ~(EVENT_MASK_VALIDBIT);
            LOS_EventClear(&g_events[eventIndex], ~eventMask);
            break;
        }
        case 3: {
            // 销毁事件
            if (g_activeEvents[eventIndex]) {
                if (rand() % 2 == 0) {
                    // 错误：在任务调度未锁定时销毁
                    if (rand() % 2 == 0) LOS_TaskLock();  // 测试锁定失败情况
                    LOS_EventDestroy(&g_events[eventIndex]);
                    g_activeEvents[eventIndex] = 0;
                } else {
                    // 正常销毁
                    LOS_TaskLock();
                    LOS_EventDestroy(&g_events[eventIndex]);
                    g_activeEvents[eventIndex] = 0;
                }
            }
            break;
        }
        case 4: {
            // 无效调用测试
            if (rand() % 2 == 0) {
                // 传递无效指针
                LOS_EventDestroy((EVENT_CB_S*)0xFFFFFFFF);
            } else {
                // 销毁已销毁的事件
                if (g_activeEvents[eventIndex])
                    LOS_EventDestroy(&g_events[eventIndex]);
                LOS_EventDestroy(&g_events[eventIndex]);
            }
            break;
        }
    }
}

// 模糊测试入口
void FuzzTestLOS_EventDestroy(VOID)
{
    // 初始化任务计数器
    g_taskCount = 0;
    memset(g_activeEvents, 0, sizeof(g_activeEvents));

    // 创建并发任务（覆盖多个线程同时操作）
    UINT32 tasksCreated = 0;
    while (tasksCreated < MAX_TASKS) {
        if (LOS_OK != LOS_TaskCreate((TskHandle_t*)&g_taskIds[tasksCreated], 
                                     (TSK_INIT_PARAM_S*)&TaskParams, 
                                     (TaskEntry_t)TaskEntryConcurrentDestory)) {
            break;
        }
        tasksCreated++;
    }

    // 模拟中断上下文调用
    if (rand() % 2 == 0) {
        // 禁止在中断中销毁事件
        LOS_TaskLock();
        LOS_EventDestroy(&g_events[rand() % MAX_TASKS]);
        LOS_TaskUnlock();
    }

    // 模拟并发销毁场景
    for (int i = 0; i < 100; i++) {
        UINT32 eventIndex = rand() % MAX_TASKS;
        if (g_activeEvents[eventIndex]) {
            // 模拟任务未锁定时销毁
            LOS_EventDestroy(&g_events[eventIndex]); 
        }
    }

    // 检查所有活动事件
    for (int i = 0; i < MAX_TASKS; i++) {
        if (g_activeEvents[i]) {
            LOS_EventDestroy(&g_events[i]); 
        }
    }
}

// 辅助任务参数结构
TSK_INIT_PARAM_S g_taskParams = {
    .uwStackSize = 0x1000,
    .pfnTaskEntry = NULL, // 由FuzzTestLOS_EventDestroy动态设置
    .uwResved = 0,
};

int main()
{
    // 初始化随机种子
    srand((unsigned int)LOS_TickCountGet());

    // 启动模糊测试
    FuzzTestLOS_EventDestroy();

    // 检查内存泄漏（需要适配LOS的内存管理接口）
    if (LOS_MemLeakCheck()) {
        printf("Memory leak detected!\n");
        return -1;
    }

    // 检查事件状态一致性
    for (int i = 0; i < MAX_TASKS; i++) {
        if (g_activeEvents[i]) {
            printf("Inconsistent state detected for event %d\n", i);
            return -1;
        }
    }

    return 0;
}
