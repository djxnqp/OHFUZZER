#include "los_event.h"
#include "los_task.h"
#include "securec.h"
#include "stdarg.h"
#include "string.h"

#define MAX_TEST_CASES 10
#define EVENT_MASK_RESERVED 0x02000000UL  // 25位掩码保留

// 测试用例结构体
typedef struct {
    EVENT_CB_S event;
    UINT32 eventMask;
    UINT32 waitMode;
    UINT32 timeout;
    char *desc;
    UINT32 expectedResult;
} TestCase;

// 全局变量
TestCase testCases[MAX_TEST_CASES];
UINT32 g_testTaskId[MAX_TEST_CASES];
UINT32 g_currentTest = 0;

// 测试结果记录
typedef struct {
    UINT32 tcIdx;
    UINT32 eventStatus;
    UINT32 returnVal;
    UINT32 taskStatus;
} TestResult;

TestResult results[MAX_TEST_CASES];

// 任务入口函数
VOID TestTask(VOID)
{
    UINT32 ret;
    UINT32 currentTest = g_currentTest;
    
    // 获取当前测试用例
    TestCase *tc = &testCases[currentTest];
    
    // 测试事件未初始化状态
    if (currentTest == 0) {
        results[currentTest].eventStatus = tc->event.uwEventID;
        results[currentTest].returnVal = LOS_EventRead(&tc->event, tc->eventMask, tc->waitMode, tc->timeout);
        results[currentTest].taskStatus = LOS_OK;
        return;
    }

    // 正常测试
    ret = LOS_EventRead(&tc->event, tc->eventMask, tc->waitMode, tc->timeout);
    
    results[currentTest].eventStatus = tc->event.uwEventID & ~EVENT_MASK_RESERVED;
    results[currentTest].returnVal = ret;
    
    if (ret == LOS_OK) {
        // 清除事件
        if (tc->event.uwEventID != 0) {
            LOS_EventClear(&tc->event, ~tc->event.uwEventID);
        }
    }

    results[currentTest].taskStatus = LOS_TaskDelete(g_testTaskId[currentTest]);
}

// 模糊测试入口
UINT32 StartEventFuzzerTest(VOID)
{
    UINT32 ret;
    TSK_INIT_PARAM_S taskParam;
    
    // 生成测试用例矩阵
    // 初始化第一个测试用例：未初始化事件
    (void)memset_s(&testCases[0], sizeof(TestCase), 0, sizeof(TestCase));
    testCases[0].eventMask = 0x00000001;
    testCases[0].waitMode = LOS_WAITMODE_AND;
    testCases[0].timeout = 0;
    testCases[0].expectedResult = LOS_EINVAL;
    testCases[0].desc = "Invalid state: event not initialized";
    
    // 其他测试用例（示例）
    testCases[1].eventMask = 0x00000001;     // 普通掩码
    testCases[1].waitMode = LOS_WAITMODE_OR;
    testCases[1].timeout = 0;
    testCases[1].expectedResult = LOS_EWOULDBLOCK;
    testCases[1].desc = "No event set, non-blocking";
    
    testCases[2].eventMask = 0x01000000;     // 触发第25位保留位
    testCases[2].waitMode = LOS_WAITMODE_AND;
    testCases[2].timeout = 0;
    testCases[2].expectedResult = LOS_EINVAL;
    testCases[2].desc = "Invalid mask with reserved bit 25";
    
    testCases[3].eventMask = 0x00000002;     // 有效掩码
    testCases[3].waitMode = LOS_WAITMODE_AND;
    testCases[3].timeout = 0;
    testCases[3].expectedResult = LOS_OK;
    testCases[3].desc = "Event already set, non-blocking";
    
    testCases[4].eventMask = 0x00000001;     // 无限等待
    testCases[4].waitMode = LOS_WAITMODE_OR;
    testCases[4].timeout = LOS_WAIT_FOREVER;
    testCases[4].expectedResult = LOS_OK;
    testCases[4].desc = "Infinite wait with event set";
    
    // 等待任务调度
    (void)LOS_TaskSuspend(LOS_GetCurrTaskID());

    for (g_currentTest = 0; g_currentTest < MAX_TEST_CASES; g_currentTest++) {
        if (g_currentTest == 0) {
            // 不初始化直接测试
            (void)memset_s(&taskParam, sizeof(taskParam), 0, sizeof(taskParam));
            taskParam.uwStackSize = 0x800;
            taskParam.pcName = "TestTask_0";
            taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)TestTask;
            taskParam.usTaskPrio = OS_TASK_PRIORITY_HIGH;
            
            ret = LOS_TaskCreate(&g_testTaskId[g_currentTest], &taskParam);
            if (ret != LOS_OK) return ret;
            continue;
        }
        
        // 初始化事件
        ret = LOS_EventInit(&testCases[g_currentTest].event);
        if (ret != LOS_OK) return ret;
        
        // 设置事件
        testCases[g_currentTest].event.uwEventID = testCases[g_currentTest].eventMask;
        
        (void)memset_s(&taskParam, sizeof(taskParam), 0, sizeof(taskParam));
        taskParam.uwStackSize = 0x800;
        taskParam.pcName = "TestTask";
        taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)TestTask;
        taskParam.usTaskPrio = OS_TASK_PRIORITY_HIGH;
        
        ret = LOS_TaskCreate(&g_testTaskId[g_currentTest], &taskParam);
        if (ret != LOS_OK) return ret;
    }
    
    // 恢复任务执行
    (void)LOS_TaskResume(LOS_GetCurrTaskID());
    
    // 输出结果
    for(int i = 0; i < MAX_TEST_CASES; i++) {
        printf("Test %d(%s): ", i, testCases[i].desc);
        if (results[i].returnVal == testCases[i].expectedResult) {
            printf("PASS, Event:0x%x Return:0x%x Task Status:0x%x\n", 
                  results[i].eventStatus, results[i].returnVal, results[i].taskStatus);
        } else {
            printf("FAIL! Expected 0x%x but got 0x%x, Event:0x%x Task Status:0x%x\n", 
                  testCases[i].expectedResult, results[i].returnVal, 
                  results[i].eventStatus, results[i].taskStatus);
        }
    }
    
    // 清理资源
    for(int i = 0; i < MAX_TEST_CASES; i++) {
        if (testCases[i].event.uwEventID != 0) {
            LOS_EventDestroy(&testCases[i].event);
        }
        if (g_testTaskId[i] != 0) {
            LOS_TaskDelete(g_testTaskId[i]);
        }
    }
    
    return LOS_OK;
}
