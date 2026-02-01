#include "los_event.h"
#include "los_task.h"
#include "los_mux.h"
#include "los_hwi.h"
#include "stdio.h"
#include "string.h"
#include "stdlib.h"

#define TASK_STACK_SIZE   0x1000
#define TASK_PRIO         5
#define INVALID_EVENT_PTR ((LOS_Event_t*)0x12345678)

LOS_Event_t g_event;
LOSCfgS g_taskHandle;
UINT32 g_mutexId = 0;

// 模拟中断上下文调用
void SimulateHWICallback(void) {
    // 直接调用 LOS_EventRead 会触发约束校验 (中断中不允许调用)
    LOS_EventRead(&g_event, 0xFFFFFF00, LOS_WAITMODE_AND, 0);
}

// 测试非法参数场景
void TestInvalidParam(UINT32 arg) {
    // 场景1: 未初始化的事件
    LOS_EventRead(NULL, 0x000000FF, LOS_WAITMODE_AND, 0);

    // 场景2: 事件掩码包含第25位 (1 << 25)
    LOS_EventRead(&g_event, (1 << 25) | 0x00FF0000, LOS_WAITMODE_AND, 0);

    // 场景3: 系统未初始化就调用 LOS_EventWrite
    LOS_EventWrite(&g_event, 0x000000FF);
}

// 任务1: 不同模式、超时值和掩码的读取
void Task1Entry(UINT32 arg) {
    // 超时值边界测试 (0 和 LOS_WAIT_FOREVER)
    for (int timeout = 0; timeout <= 3; timeout++) {
        for (int mode = 0; mode <= 2; mode++) {
            for (UINT32 mask = 0x00000001; mask <= 0xFFFFFFFF; mask <<= 1) {
                if (mask & (1 << 25)) continue; // 避免第25位
                LOS_EventRead(&g_event, mask, mode, timeout);
            }
        }
    }
}

// 任务2: 模拟并发读写
void Task2Entry(UINT32 arg) {
    for (int i = 0; i < 100; i++) {
        LOS_EventWrite(&g_event, 0x000000FF);  // 写入
        LOS_EventRead(&g_event, 0x0000000F, LOS_WAITMODE_OR, 1); // 读取部分位
    }
}

// 任务3: 禁用调度时的阻塞读取
void Task3Entry(UINT32 arg) {
    // 在锁任务调度下执行阻塞读取
    LOS_TaskLock();
    LOS_EventRead(&g_event, 0x000000FF, LOS_WAITMODE_AND, LOS_WAIT_FOREVER);
    LOS_TaskUnlock();
}

// 任务4: 非法事件指针测试
void Task4Entry(UINT32 arg) {
    for (int i = 0; i < 10; i++) {
        LOS_EventRead(INVALID_EVENT_PTR, 0xFFFFFFFF, LOS_WAITMODE_AND, 0);
    }
}

// 任务5: 调用SimulateHWICallback模拟中断中读取
void Task5Entry(UINT32 arg) {
    LOS_HwiCreate(HWI_HANDLE_TEST, 5, 0, (HWI_PROC_FUNC)SimulateHWICallback, 0);
    while (1) {
        LOS_TaskDelay(10);
    }
}

// 多线程测试
void FuzzEventReadTest(void) {
    // 初始化事件对象
    LOS_EventInit(&g_event);

    // 创建测试任务
    UINT32 taskId1, taskId2, taskId3, taskId4, taskId5;
    LOS_TaskCreate(&taskId1, &(TskParam)test1, sizeof(TskParam), Task1Entry, 0);
    LOS_TaskCreate(&taskId2, &(TskParam)test2, sizeof(TskParam), Task2Entry, 0);
    LOS_TaskCreate(&taskId3, &(TskParam)test3, sizeof(TskParam), Task3Entry, 0);
    LOS_TaskCreate(&taskId4, &(TskParam)test4, sizeof(TskParam), Task4Entry, 0);
    LOS_TaskCreate(&taskId5, &(TskParam)test5, sizeof(TskParam), Task5Entry, 0);

    // 非法参数测试
    TestInvalidParam(0);

    // 锁资源测试
    LOS_MuxCreate(&g_mutexId);
    LOS_MuxPend(g_mutexId, LOS_WAIT_FOREVER); // 模拟资源占用
    LOS_TaskDelay(1); 
    LOS_MuxPend(g_mutexId, 0); // 未初始化等待资源失败

    // 等待测试任务结束
    while (1) {
        if (LosTaskExit(taskId1) && LosTaskExit(taskId2) && LosTaskExit(taskId3) && LosTaskExit(taskId4) && LosTaskExit(taskId5)) {
            break;
        }
        // 添加退出条件或计数器
    }

    // 清理资源
    LOS_EventDestroy(&g_event);
    LOS_MuxDelete(g_mutexId);
}

// 主函数入口
void SystemInitHook(void) {
    // 每次系统初始化后执行测试
    FuzzEventReadTest();
}
