#include "los_event.h"
#include "los_task.h"
#include "securec.h"
#include "randutils.h"  // 模糊测试用的随机数头文件

// 测试用事件控制块
EVENT_CB_S g_testEvent[16];  // 使用数组模拟多个事件
UINT32 g_testTaskId[4];      // 多任务测试数组

// 事件掩码有效范围检查宏（排除第25位使用）
#define IS_INVALID_MASK(mask) (((mask) & 0x2000000) != 0 || (mask) > 0x0FFFFFFF)

// 模糊测试参数结构体
typedef struct {
    EVENT_CB_S *pEventCB;
    UINT32 eventMask;          // 要写入的事件掩码
    UINT32 waitMode;           // 等待模式（LOS_WAITMODE_AND/or）
    UINT32 timeout;            // 超时时间（Tick）
    UINT32 taskPrio;           // 需要创建的任务优先级
} FuzzTestParam;

// 随机参数生成函数
FuzzTestParam GenerateRandomTestParam(EVENT_CB_S *pEventCB) {
    FuzzTestParam param;
    param.pEventCB = pEventCB;
    
    // 随机生成有效/无效事件掩码（包含特殊情况）
    do {
        param.eventMask = (rand() % 0x40000000);  // 保留位25
        if (rand() % 8 == 0) {  // 12.5%概率生成无效掩码
            param.eventMask |= 0x2000000;  // 设置保留位25
        }
    } while (!IS_INVALID_MASK(param.eventMask) && (rand() % 100) < 50);  // 50%概率重复生成

    // 参数随机化
    param.waitMode = (rand() % 3) * (0x30000000 >> 28);  // AND/OFF模式
    param.timeout = rand() % (LOS_WAIT_FOREVER + 1);
    param.taskPrio = (rand() % 15) + 1;  // 优先级1-15

    return param;
}

// 安全的事件销毁回调函数
void SafeEventDestroy(EVENT_CB_S *pEventCB) {
    // 检查事件是否已初始化
    if (pEventCB->u32EventValue == 0 && 
        pEventCB->eventList.pstTail == NULL && 
        pEventCB->eventList.pstHead == NULL) {
        LOS_EventDelete(pEventCB);
    } else {
        // 记录未完成清理状态
        LOGE("Event not fully deinitialized: 0x%p", pEventCB);
    }
}

// 多任务竞争测试
void TaskEntryFuzz(UINT32 arg) {
    FuzzTestParam *pParam = (FuzzTestParam *)arg;
    
    // 任务内随机执行事件操作
    switch (rand() % 4) {
    case 0:
        LOS_EventWrite(pParam->pEventCB, pParam->eventMask & 0xFFFFFF00);  // 随机清除某些位
        break;
    case 1:
        // 随机阻塞/非阻塞等待
        if (rand() % 2) {
            (void)LOS_EventWait(pParam->pEventCB, pParam->eventMask, pParam->waitMode, 0);
        } else {
            (void)LOS_EventWait(pParam->pEventCB, pParam->eventMask, pParam->waitMode, 
                               pParam->timeout + (rand() % 100));
        }
        break;
    case 2:
        SafeEventDestroy(pParam->pEventCB);
        break;
    case 3:
        // 尝试无效操作
        if (rand() % 2) {
            (void)LOS_EventWait(NULL, pParam->eventMask, pParam->waitMode, 0);
        }
        (void)LOS_EventDelete(NULL);
        break;
    }
}

// 主测试函数
void FuzzEventDestroyTest(void) {
    for (int i = 0; i < 1000; i++) {
        FuzzTestParam testParam = GenerateRandomTestParam(&g_testEvent[i % 16]);
        
        // 销毁前事件状态检查
        if (testParam.pEventCB->u32EventValue != 0 || 
            testParam.pEventCB->eventList.pstHead != NULL) {
            LOGI("Destroy non-empty event: 0x%p", testParam.pEventCB);
        }
        
        // 多线程竞争条件测试
        UINT32 taskCount = rand() % 4;
        for (int j = 0; j < taskCount; j++) {
            if ((rand() % 2) && j < 4) {
                UINT32 errCode;
                errCode = LOS_TaskCreate(&g_testTaskId[j], NULL, 
                                       OS_TASK_TEST2_NAME, 
                                       0x8000, testParam.taskPrio,
                                       TaskEntryFuzz, (UINT32)testParam.pEventCB);
                if(errCode != LOS_OK) {
                    LOGE("Task create failed: 0x%x", errCode);
                }
            }
        }
        
        // 调用被测接口
        if (!IS_INVALID_MASK(testParam.eventMask)) {
            // 有效参数执行正常流程
            UINT32 errCode = LOS_EventDelete(testParam.pEventCB);
            if (errCode != LOS_OK) {
                LOGE("Destroy failed with valid param: 0x%p", testParam.pEventCB);
            }
        } else {
            // 无效参数测试
            UINT32 errCode = LOS_EventDelete(testParam.pEventCB);
            if (errCode == LOS_OK) {
                LOGE("Destroyed with invalid mask: 0x%x", testParam.eventMask);
            }
        }
        
        // 销毁后验证残留状态
        if (testParam.pEventCB->u32EventValue != 0 || 
            testParam.pEventCB->eventList.pstHead != NULL) {
            LOGE("Memory leak detected in: 0x%p", testParam.pEventCB);
        }
        
        // 随机触发任务销毁后的残留检查
        if (rand() % 10 == 0) {
            (void)LOS_EventWait(testParam.pEventCB, testParam.eventMask, 
                              testParam.waitMode, 0);
        }
    }
    
    // 最终内存泄漏检查
    for (int k = 0; k < 16; k++) {
        if (g_testEvent[k].u32EventValue != 0 || 
            g_testEvent[k].eventList.pstHead != NULL) {
            LOGI("Uncleared event at index %d", k);
        }
    }
}

// 模糊测试入口
void FuzzEventTesterMain(void) {
    // 初始化种子
    srand(OS_GetTickCount());
    
    // 创建测试任务
    UINT32 errCode;
    for (int i = 0; i < 4; i++) {
        errCode = LOS_TaskCreate(&g_testTaskId[i], NULL, 
                               OS_TASK_TEST_NAME, 
                               0x40000, i+1,
                               FuzzEventDestroyTest, NULL);
        if (errCode != LOS_OK) {
            LOGE("Main task create failed: 0x%x", errCode);
        }
    }
}
