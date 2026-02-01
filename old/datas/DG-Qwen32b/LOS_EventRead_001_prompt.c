#include "los_event.h"
#include "los_task.h"
#include "los_memory.h"
#include "securec.h"
#include "errno.h"

#define TEST_ITERATIONS 10000
#define MAX_EVENT_MASK 0xFFFFFFFF

// 模糊测试专用事件控制块
EVENT_CB_S g_eventCtrl;
UINT32 g_taskId = 0;

// 事件掩码生成器（排除第25位）
UINT32 GenValidEventMask(UINT32 seed)
{
    return (seed) & (~((UINT32)0x1 << 25));
}

// 模糊测试驱动
UINT32 FuzzEventTest(VOID)
{
    UINT32 ret;
    EVENT_CB_S *pEventCtrl = &g_eventCtrl;
    EVENT_CB_S nullEventCtrl;
    UINT32 invalidMask = 0x20000000; // 保留第25位
   (UINT32)  randomPattern = 0;
    
    // 测试路径1：未初始化控制块直接读取
    printf(">> Test Case: Uninitialized Event Read\n");
    ret = LOS_EventRead(NULL, 0x01, LOS_WAITMODE_AND, 0);
    if (ret != LOS_ERRNO_EVENT_NOT_INITED)
        printf("Error: Should return uninit error (ret=0x%x)\n", ret);

    // 测试路径2：NULL指针测试
    printf(">> Test Case: Null Pointer Event Read\n");
    ret = LOS_EventRead(pEventCtrl, GenValidEventMask(0x01), LOS_WAITMODE_OR, 10);
    if (ret != LOS_ERRNO_EVENT_NULL_POINTER)
        printf("Error: Should return null pointer error (ret=0x%x)\n", ret);

    // 测试路径3：保留位事件掩码测试
    printf(">> Test Case: Reserved Bit Mask\n");
    ret = LOS_EventRead(pEventCtrl, invalidMask, LOS_WAITMODE_CLR, 0);
    if (ret != LOS_ERRNO_EVENT_INVALID_MASK)
        printf("Error: Should return invalid mask error (ret=0x%x)\n", ret);

    // 测试路径4：事件控制块未初始化直接读取
    printf(">> Test Case: No Init First\n");
    ret = LOS_EventRead(pEventCtrl, 0x01, LOS_WAITMODE_AND, 0);
    if (ret != LOS_ERRNO_EVENT_NOT_INITED)
        printf("Error: Should return uninit error (ret=0x%x)\n", ret);

    // 基础初始化
    if (LOS_EventInit(pEventCtrl, FALSE) != LOS_OK) {
        printf("Event Init Failed\n");
        return LOS_NOK;
    }

    // 普通测试循环
    for (int i = 0; i < TEST_ITERATIONS; i++) {
        randomPattern = (randomPattern << 1) | (randomPattern >> 31);

        // 测试路径5：写入后立即读取
       LOS_EventWrite(pEventCtrl, GenValidEventMask(randomPattern & 0x00FFFFFF));
        ret = LOS_EventRead(pEventCtrl, GenValidEventMask(randomPattern & 0xFF000000), LOS_WAITMODE_AND, 0);
        if (ret & ~pEventCtrl->ucEventID) {
            printf("Mismatch: Write mask=0x%x, Read got=0x%x\n", GenValidEventMask(randomPattern), ret);
        }

        // 测试路径6：非阻塞读取
        ret = LOS_EventRead(pEventCtrl, GenValidEventMask(0xA5A5A5A5), LOS_WAITMODE_OR, 0);
        if (ret == pEventCtrl->ucEventID) {
            // 成功读取后清除标志
            LOS_EventWrite(pEventCtrl, 0); 
        }

        // 测试路径7：极端超时值
        ret = LOS_EventRead(pEventCtrl, GenValidEventMask(0x55AA0000), LOS_WAITMODE_CLR, 0xFFFFFFFF);
        if (ret != 0) {
            printf("Unexpected return with timeout=0xFFFFFFFF: 0x%x\n", ret);
        }

        // 测试路径8：不同等待模式混合
        for (int mode = 0; mode < 4; mode++) {
            ret = LOS_EventRead(pEventCtrl, GenValidEventMask(mode << 24), mode, 100);
            if (ret & 0x80000000) // 高位为1表示错误
                printf("Invalid Mode %d returned 0x%x\n", mode, ret);
        }
    }

    // 测试路径9：高密度内存操作
    for (int i = 0; i < 100; i++) {
        EVENT_CB_S *pNewEvent = (EVENT_CB_S*)LOS_MemAlloc(NULL, sizeof(EVENT_CB_S));
        if (pNewEvent != NULL) {
            if (LOS_EventInit(pNewEvent, FALSE) == LOS_OK) {
                LOS_EventWrite(pNewEvent, GenValidEventMask(i));
                ret = LOS_EventRead(pNewEvent, GenValidEventMask(i), LOS_WAITMODE_CLR, 0);
                LOS_EventDestroy(pNewEvent);
                LOS_MemFree(NULL, pNewEvent);
            }
        }
    }

    // 清理资源
    LOS_EventDestroy(pEventCtrl);
    return LOS_OK;
}

// 模糊测试启动函数（模拟主任务）
UINT32 FuzzTestMain(VOID)
{
    // 创建测试任务
    if (LOS_TaskCreate(&g_taskId, "FuzzTest", 
                      LOS_TaskDefaultArg,
                      FuzzEventTest, 0x4000, 20) != LOS_OK)
    {
        printf("Task Create Failed\n");
        return LOS_NOK;
    }

    return LOS_OK;
}
