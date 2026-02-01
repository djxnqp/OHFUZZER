#include "los_event.h"
#include "los_task.h"
#include "los_sem.h"
#include "los_interrupt.h"
#include <stdio.h>
#include <string.h>

#define MAX_EVENTS 5     // 最大测试事件控制块数量
#define TEST_TASKS 3     // 测试任务数量
#define BUF_SIZE 1024

// 全局变量
EVENT_CB_S g_events[MAX_EVENTS];       // 多个事件控制块
UINT32 g_eventsInit[MAX_EVENTS];       // 标记事件是否已初始化
UINT32 g_eventIndex = 0;               // 当前操作的事件索引
UINT32 g_taskSem;                      // 用于任务同步的信号量
UINT32 g_irqSem;                       // 中断上下文同步信号量

// 中断上下文模拟（需绑定到真实中断号）
extern UINT32 TestIrqHandler(UINT32 args);

// 任务函数：随机触发事件销毁逻辑
static VOID TestEventDestroyTask(VOID *arg) {
    UINT32 index = (UINT32)arg;
    EVENT_CB_S *event;
    UINT32 result;

    while (1) {
        // 随机选择操作模式
        switch (index % 3) {
            // 模式1: 销毁已初始化的事件块
            case 0:
                event = &g_events[g_eventIndex];
                if (g_eventsInit[g_eventIndex]) {
                    result = LOS_EventDestroy(event);
                    if (result == LOS_OK) {
                        g_eventsInit[g_eventIndex] = 0;
                        LOS_EventDestroy(event);
                    }
                }
                break;

            // 模式2: 销毁未初始化的事件块
            case 1:
                event = &g_events[g_eventIndex];
                if (!g_eventsInit[g_eventIndex]) {
                    result = LOS_EventDestroy(event);
                }
                break;

            // 模式3: 使用非法指针（随机无效内存）
            case 2:
                result = LOS_EventDestroy((EVENT_CB_S *)0x00010000);
                break;
        }

        g_eventIndex = (g_eventIndex + 1) % MAX_EVENTS;  // 轮询事件块
        delayrand();  // 随机延迟（模拟竞态）
    }
}

// 中断上下文中调用 LOS_EventDestroy（错误场景）
VOID TestIrqHandler(UINT32 args) {
    // 注意：中断中调用可能违反安全规则
    // 此处强制调用以测试异常行为
    LOS_EventDestroy((EVENT_CB_S *)0x00010000);
    LOS_SemPost(g_irqSem);  // 通知任务完成
}

// 初始化测试环境
static VOID SetupEnvironment(VOID) {
    UINT32 i;

    // 初始化事件控制块
    for (i = 0; i < MAX_EVENTS; i++) {
        g_eventsInit[i] = 0;
        memset(&g_events[i], 0, sizeof(EVENT_CB_S));
    }
    g_eventIndex = 0;

    // 信号量初始化
    g_taskSem = LOS_SemCreate(0);
    g_irqSem  = LOS_SemCreate(0);

    // 创建测试任务（模拟并发销毁）
    for (i = 0; i < TEST_TASKS; i++) {
        UINT32 taskID;
        VOID *taskParam = (VOID *)((UINT32)i);
        LOS_TaskCreate(&taskID, NULL, TestEventDestroyTask, taskParam);
    }

    // 注册中断处理器（绑定到任意中断）
    LOS_InterruptRegister(TEST_IRQ_NUM, TestIrqHandler, 0, NULL);
}

// 主测试逻辑
INT32 main(VOID) {
    SetupEnvironment();

    // 模拟中断触发（调用 TestIrqHandler）
    LOS_InterruptHandle(TEST_IRQ_NUM);

    // 资源释放（测试结束）
    LOS_SemDelete(g_taskSem);
    LOS_SemDelete(g_irqSem);

    return 0;
}
