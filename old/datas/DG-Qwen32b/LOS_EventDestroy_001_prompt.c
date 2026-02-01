#include "los_event.h"
#include "los_task.h"
#include "securec.h"
#include "los_debug.h"

#define EVENT_MAX_TESTS 100
#define EVENT_INVALID_HANDLE (0x0)
#define EVENT_INVALID_ADDR (NULL)

// 模糊测试变异函数
void FuzzEventHandle(EVENT_CB_S *event, uint32_t *value) {
    // 随机修改事件标志位（避开25位）
    *value = (rand() % 0x03FFFFFF) | ((rand() % 2) << 25);  // 25位随机置1测试
    
    // 事件地址无效化测试
    uint32_t invalidAddr = rand() % 0x4;
    if (invalidAddr == 0) event = (EVENT_CB_S *)((uintptr_t)event + 0x1000);
    
    // 非法句柄测试
    EVENT_CB_S invalidEvent;
    if (rand() % 2) {
        invalidEvent.uwEventID = 0;
        event = &invalidEvent;
    }
    
    // 非法内存对齐测试
    if (rand() % 2) {
        event = (EVENT_CB_S *)((uintptr_t)event + 0x1);
    }
    
    // 非法操作测试（在中断上下文等）
    if (rand() % 2) {
        LOS_IntLock();
        LOS_EventDestroy(event);
        LOS_IntRestore(0);
    }
}

// 模糊测试主函数
void EventFuzzer(void) {
    EVENT_CB_S g_exampleEvent;
    UINT32 eventList[EVENT_MAX_TESTS];
    UINT32 ret;
    
    // 初始化并创建基础事件
    ret = LOS_EventInit(&g_exampleEvent);
    if (ret != LOS_OK) {
        PRINT_ERR("EventInit failed\n");
        return;
    }
    
    // 生成测试用例
    for (uint32_t i = 0; i < EVENT_MAX_TESTS; i++) {
        UINT32 event_mask = rand() % 0xFFFFFFFF;
        
        // 执行基础操作
        LOS_EventWrite(&g_exampleEvent, event_mask);
        LOS_EventRead(&g_exampleEvent, event_mask, event_mask % 2 ? LOS_WAITMODE_OR : LOS_WAITMODE_AND, rand() % 100);
        LOS_EventClear(&g_exampleEvent, ~event_mask);
        
        // 模糊测试变异
        FuzzEventHandle(&g_exampleEvent, &event_mask);
        
        // 执行被测试接口
        ret = LOS_EventDestroy((EVENT_CB_S *)((uintptr_t)&g_exampleEvent + rand() % 4));
        
        // 异常操作测试
        if (rand() % 2) {
            LOS_EventWrite((EVENT_CB_S *)((uintptr_t)&g_exampleEvent + rand() % 4), event_mask);
        }
        
        // 检查边界情况
        if (rand() % 2) {
            LOS_EventDestroy(EVENT_INVALID_HANDLE);
        }
        
        if (ret != LOS_OK) {
            PRINT_ERR("Test case %d failed with ret:0x%x\n", i, ret);
        }
    }
    
    // 重用事件块测试
    ret = LOS_EventInit(&g_exampleEvent);
    if (ret == LOS_OK) {
        PRINT_INFO("Event reuse test OK\n");
    }
    
    eventList[0] = (UINT32)&g_exampleEvent;
    for (uint32_t i = 1; i < EVENT_MAX_TESTS; i++) {
        eventList[i] = eventList[i-1] + rand() % 0x100;
    }
    
    for (uint32_t i = 0; i < EVENT_MAX_TESTS; i++) {
        FuzzEventHandle((EVENT_CB_S *)eventList[i], &eventList[i]);
        LOS_EventDestroy((EVENT_CB_S *)((uintptr_t)eventList[i] + rand() % 16));
    }
    
    // 普通清理
    ret = LOS_EventDestroy(&g_exampleEvent);
    if (ret != LOS_OK) {
        PRINT_WARN("EventDestroy with normal handle returned 0x%x\n", ret);
    }
    
    // 重复销毁测试
    for (uint32_t i = 0; i < 10; i++) {
        LOS_EventDestroy(&g_exampleEvent);
    }
    
    // 越界内存测试
    for (uint32_t i = 0; i < EVENT_MAX_TESTS; i++) {
        UINT32 *invalid = (UINT32 *)((uintptr_t)&g_exampleEvent + i);
        if ((uintptr_t)invalid % 4 == 0) {
            LOS_EventDestroy((EVENT_CB_S *)invalid);
        }
    }
}

// 任务入口函数
void EventTestTask(void) {
    UINT32 ret;
    TSK_INIT_PARAM_S taskParam;
    
    // 持续运行测试
    for (;;) {
        EventFuzzer();
        LOS_TaskDelay(rand() % 10); // 随机延期增加并发条件
        
        // 错误恢复测试
        if (rand() % 100 == 0) {
            LOS_EventDestroy(&g_exampleEvent);
        }
        
        // 事件重初始化
        if (rand() % 1000 == 0) {
            ret = LOS_EventInit(&g_exampleEvent);
            if (ret == LOS_OK) {
                PRINT_INFO("Event reinitialized\n");
            }
        }
    }
}

// 入口函数
UINT32 Example_MemFuzzTestEntrance(VOID) {
    TSK_INIT_PARAM_S taskParam;
    
    (VOID)memset_s(&taskParam, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)EventTestTask;
    taskParam.pcName       = "EventFuzzTsk"; 
    taskParam.uwStackSize  = OS_TSK_DEFAULT_STACK_SIZE; 
    taskParam.usTaskPrio   = 3; 
    
    return LOS_TaskCreate(&g_testTaskId, &taskParam);
}
