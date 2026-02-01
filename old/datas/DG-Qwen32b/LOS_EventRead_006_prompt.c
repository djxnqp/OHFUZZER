#include "los_event.h"
#include "los_task.h"
#include "securec.h"
#include <stdarg.h>

#define MAX_EVENT_ID 0x7FFFFFFF  // 禁用第25位
#define INVALID_EVENT_ID 0x80000000

/* 事件控制结构体数组 */
EVENT_CB_S g_eventArray[5];

/* 测试用例编号计数器 */
int g_testCaseCount = 0;

/*****************************************************************************
 * Function:    fuzz_event_read
 * Description: 模拟用户对LOS_EventRead的调用，覆盖各种边界条件和错误情况
 * Input:      argc, argv - 从fuzzer获取的参数，包含事件掩码等参数
 *****************************************************************************/
void fuzz_event_read(int argc, char *argv[]) {
    int testCase = g_testCaseCount++;
    
    // 提取参数（实际fuzzer会动态提供参数）
    unsigned int eventID = argc > 1 ? (unsigned int)strtol(argv[1], NULL, 16) : 0;
    uint32_t eventMask = argc > 2 ? (uint32_t)strtol(argv[2], NULL, 16) : 0;
    uint8_t waitMode = argc > 3 ? (uint8_t)strtol(argv[3], NULL, 16) : LOS_WAITMODE_OR;
    uint32_t timeout = argc > 4 ? (uint32_t)strtol(argv[4], NULL, 16) : 0;

    // 不同测试用例场景
    switch (testCase % 12) {
        case 0: // 正常读取
            if (LOS_EventInit(&g_eventArray[0]) == LOS_OK) {
                (void)LOS_EventWrite(&g_eventArray[0], eventMask);
                (void)LOS_EventRead(&g_eventArray[0], eventMask & MAX_EVENT_ID, waitMode, timeout);
                (void)LOS_EventDestroy(&g_eventArray[0]);
            }
            break;
        
        case 1: // 事件掩码包含非法位(第25位)
            (void)LOS_EventRead(&g_eventArray[0], eventMask | INVALID_EVENT_ID, waitMode, timeout);
            break;
            
        case 2: // 未初始化的event控制块
            (void)LOS_EventRead(&g_eventArray[0], eventMask & MAX_EVENT_ID, waitMode, timeout);
            break;
            
        case 3: // 使用已销毁的event控制块
            if (LOS_EventInit(&g_eventArray[0]) == LOS_OK) {
                (void)LOS_EventDestroy(&g_eventArray[0]);
                (void)LOS_EventRead(&g_eventArray[0], eventMask & MAX_EVENT_ID, waitMode, timeout);
            }
            break;
            
        case 4: // 非法指针访问
            (void)LOS_EventRead(NULL, eventMask & MAX_EVENT_ID, waitMode, timeout);
            break;
            
        case 5: // 在中断上下文中调用(模拟)
            // 实际测试需要中断处理函数
            if (LOS_EventInit(&g_eventArray[0]) == LOS_OK) {
                (void)LOS_EventRead(&g_eventArray[0], eventMask & MAX_EVENT_ID, waitMode, timeout);
                (void)LOS_EventDestroy(&g_eventArray[0]);
            }
            break;
            
        case 6: // 任务调度锁定时读取
            LOS_TaskLock(); 
            if (LOS_EventInit(&g_eventArray[0]) == LOS_OK) {
                (void)LOS_EventRead(&g_eventArray[0], eventMask & MAX_EVENT_ID, waitMode, 0); // 立即返回
                (void)LOS_EventDestroy(&g_eventArray[0]);
            }
            LOS_TaskUnlock();
            break;
        
        case 7: // 大量event控制块测试
            for (int i=0; i<5; i++) {
                if (LOS_EventInit(&g_eventArray[i]) == LOS_OK) {
                    (void)LOS_EventRead(&g_eventArray[i], eventMask & MAX_EVENT_ID, waitMode, timeout);
                }
            }
            break;
        
        case 8: // 高频事件操作
            for (int i=0; i<100; i++) {
                (void)LOS_EventInit(&g_eventArray[0]);
                (void)LOS_EventRead(&g_eventArray[0], eventMask & MAX_EVENT_ID, waitMode, timeout);
                (void)LOS_EventDestroy(&g_eventArray[0]);
            }
            break;
            
        case 9: // 极端事件掩码值测试
            if (LOS_EventInit(&g_eventArray[0]) == LOS_OK) {
                (void)LOS_EventRead(&g_eventArray[0], 0xFFFFFFFF, waitMode, timeout);
                (void)LOS_EventRead(&g_eventArray[0], 0x00000000, waitMode, timeout);
                (void)LOS_EventDestroy(&g_eventArray[0]);
            }
            break;
            
        case 10: // 锁竞争测试
            for (int i=0; i<5; i++) {
                if (LOS_EventInit(&g_eventArray[i]) == LOS_OK) {
                    (void)LOS_EventWrite(&g_eventArray[i], 0x01);
                }
            }
            for (int i=0; i<5; i++) {
                (void)LOS_EventRead(&g_eventArray[i], 0x01, waitMode, timeout);
                (void)LOS_EventDestroy(&g_eventArray[i]);
            }
            break;
            
        case 11: // 内存泄漏测试
            while(1) {
                (void)LOS_EventInit(&g_eventArray[0]);
                (void)LOS_EventRead(&g_eventArray[0], eventMask & MAX_EVENT_ID, waitMode, timeout);
            }
            break;
    }
}

/*****************************************************************************
 * Function:    fuzz_test_task_entry
 * Description: 模糊测试任务入口函数
 *****************************************************************************/
void fuzz_test_task_entry(void) {
    // 实际使用中，应从fuzzer获取参数
    char *fuzzerInput[] = {"0x10000000", "0xA5A5A5A5", "0x02", "0xFFFFFFFF"};
    
    while (1) {
        fuzz_event_read(5, fuzzerInput);
        
        // 模拟随机参数变化
        fuzzerInput[1] = (char *)((unsigned int)strtol(fuzzerInput[1], NULL, 16) + 0x10000000) + "";
        fuzzerInput[2] = (char *)((unsigned int)strtol(fuzzerInput[2], NULL, 16) + 0x01) + "";
        
        LOS_TaskDelay(10); // 模拟并发环境
    }
}

/*****************************************************************************
 * Function:    fuzz_test_init
 * Description: 模糊测试初始化函数
 *****************************************************************************/
void fuzz_test_init(void) {
    TSK_INIT_PARAM_S task;
    
    (void)memset(&task, 0, sizeof(TSK_INIT_PARAM_S));
    task.pfnTaskEntry = fuzz_test_task_entry;
    task.ulStackSize = LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE;
    task.pcName = "FuzzTestTask";
    task.usTaskPrio = 5;
    
    if (LOS_TaskCreate(&task) != LOS_OK) {
        // 处理任务创建失败
    }
}
