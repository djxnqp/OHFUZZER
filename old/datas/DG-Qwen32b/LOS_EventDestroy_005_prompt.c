#include "los_event.h"
#include "los_task.h"
#include "securec.h"
#include <stdio.h>

#define TASK_STACK_SIZE 0x2000
#define EVENT_DESTROY_TEST_CASES 1000
EVENT_CB_S g_eventPool[128]; // 模拟事件控制块池，防止随机地址越出堆栈
UINT32 g_testTaskId;

// 模拟任务执行 LOS_EventDestroy 的不同场景
VOID FuzzEventDestroyTask(VOID)
{
    for (UINT32 i = 0; i < EVENT_DESTROY_TEST_CASES; ++i) {
        EVENT_CB_S *pEvent = NULL;

        // 场景1: 无效指针（NULL、越界、非法地址）
        UINT32 idx = (i % (sizeof(g_eventPool)/sizeof(g_eventPool[0])));

        if (i % 2 == 0) {
            // 场景2: 有效但未初始化
            LOS_EventDestroy(&g_eventPool[idx]);
            continue;
        }

        if (i % 3 == 0) {
            // 场景3: 初始化后销毁
            UINT32 ret = LOS_EventInit(&g_eventPool[idx]);
            if (ret != LOS_OK) {
                printf("LOS_EventInit failed!\n");
                continue;
            }

            LOS_EventDestroy(&g_eventPool[idx]);
            continue;
        }

        if (i % 5 == 0) {
            // 场景4: 初始化后重置再销毁
            LOS_EventInit(&g_eventPool[idx]);
            LOS_EventWrite(&g_eventPool[idx], 0x01);  // 触发写操作
            LOS_EventDestroy(&g_eventPool[idx]);       // 销毁时存在已写事件
            continue;
        }

        if (i % 7 == 0) {
            // 场景5: 初始化后任务阻塞在读事件中
            LOS_EventInit(&g_eventPool[idx]);
            // 等待任务阻塞
            (VOID)LOS_EventRead(g_eventPool[idx], 0x01, LOS_WAITMODE_AND, 100);
            LOS_EventDestroy(&g_eventPool[idx]); // 销毁时任务阻塞在读事件
            continue;
        }

        if (i % 11 == 0) {
            // 场景6: 野指针（地址越界）
            pEvent = (EVENT_CB_S *)((UINT32)&g_eventPool[idx] + 0x8);
            LOS_EventDestroy(pEvent);
            continue;
        }

        if (i % 13 == 0) {
            // 场景7: 重复销毁
            LOS_EventInit(&g_eventPool[idx]);
            LOS_EventDestroy(&g_eventPool[idx]);
            LOS_EventDestroy(&g_eventPool[idx]); // 二次销毁
            continue;
        }

        if (i % 17 == 0) {
            // 场景8: NULL指针
            LOS_EventDestroy(NULL); // 期望无异常
            continue;
        }
    }

    // 任务结束（避免阻塞测试）
    (VOID)LOS_TaskDelete(g_testTaskId);
}

// 创建并运行模糊测试任务
UINT32 CreateFuzzEventDestroyTask(VOID)
{
    TSK_INIT_PARAM_S taskParam = {0};
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)FuzzEventDestroyTask;  // 任务入口
    taskParam.usTaskPrio = 5;                                       // 优先级
    taskParam.uwStackSize = TASK_STACK_SIZE;                        // 堆栈大小
    taskParam.pcName = "FuzzEventDestroyTask";
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;

    return LOS_TaskCreate(&g_testTaskId, &taskParam);
}

// 主函数入口（适用于测试场景）
VOID MainFuzzEventDestroy(VOID)
{
    (VOID)CreateFuzzEventDestroyTask(); // 启动测试任务
}
