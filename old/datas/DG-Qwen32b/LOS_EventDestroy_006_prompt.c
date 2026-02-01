#include "los_event.h"
#include "los_task.h"
#include "securec.h"
#include "los_spm.h"

#define EVENT_WAIT 0x00000001
#define EVENT_MASK1 0x00000002
#define EVENT_MASK2 0x00000004
#define TEST_TASK_NUM 4
#define TEST_TIMEOUT_WAIT 100  // ticks

// 事件控制结构体数组
EVENT_CB_S g_eventArray[TEST_TASK_NUM];
UINT32 g_taskIdArray[TEST_TASK_NUM];
UINT32 g_eventDestroyFlag[TEST_TASK_NUM] = {0};

// 任务入口函数 - 等待事件
VOID TaskEntry_EventWait(VOID *arg)
{
    UINT32 *taskId = (UINT32 *)arg;
    UINT32 ret;
    EVENT_CB_S *event = &g_eventArray[*taskId];
    
    // 模拟异常场景：未初始化就尝试读取
    LOS_EventRead(event, EVENT_WAIT, LOS_WAITMODE_AND, 0);
    
    // 正常读取等待
    while (!g_eventDestroyFlag[*taskId]) {
        ret = LOS_EventRead(event, EVENT_MASK1 | EVENT_MASK2, LOS_WAITMODE_OR, TEST_TIMEOUT_WAIT);
        
        // 模拟并发访问时的竞态条件
        if (LOS_MpCoreNum() > 1) {
            LOS_TaskYield();  // 引导多核竞争
        }
        
        if (ret == (EVENT_MASK1 | EVENT_MASK2)) {
            printf("Task %d got correct event\n", *taskId);
            return;
        } else if (ret != LOS_NOK) {
            printf("Task %d wait timeout, event: 0x%x\n", *taskId, ret);
        }
    }
}

// 模拟事件操作任务
VOID TaskEntry_EventOps(VOID *arg)
{
    UINT32 *taskIndex = (UINT32 *)arg;
    EVENT_CB_S *event = &g_eventArray[*taskIndex];
    
    // 测试未初始化就写入
    LOS_EventWrite(event, EVENT_WAIT);
    
    // 正常初始化
    LOS_EventInit(event);
    
    // 模拟不同模式写入并清除
    for (int i = 0; i < 5; i++) {
        // 写入随机事件
        UINT32 writeEvent = (rand() % 0x00FFFFFF) << 1;  // 避开第25位
        LOS_EventWrite(event, writeEvent);
        
        // 轮流清除
        LOS_EventClear(event, ~writeEvent);
        
        // 模拟异常清除
        if (rand() % 2) {
            LOS_EventClear(event, writeEvent);  // 错误传递非反码
        }
        
        if (LOS_MpCoreNum() > 1) {
            LOS_TaskYield();  // 模拟并发竞争
        }
    }
    
    // 模拟并发销毁
    if (rand() % 2) {
        g_eventDestroyFlag[*taskIndex] = 1;
        LOS_EventDestroy(event);
    }
}

// 模糊测试主任务
UINT32 FuzzTest_MainEntry(VOID)
{
    UINT32 ret;
    TSK_INIT_PARAM_S taskParam;
    
    // 初始化任务参数
    (VOID)memset_s(&taskParam, sizeof(TSK_INIT_PARAM_S), 0, sizeof(TSK_INIT_PARAM_S));
    taskParam.uwStackSize = OS_TSK_DEFAULT_STACK_SIZE;
    taskParam.usTaskPrio = 4;
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)TaskEntry_EventOps;
    
    // 创建测试任务和事件队列
    for (int i = 0; i < TEST_TASK_NUM; i++) {
        // 拜占庭测试：重复初始化
        LOS_EventInit(&g_eventArray[i]);
        LOS_EventInit(&g_eventArray[i]);  // 重复初始化
        
        taskParam.pcName = "FuzzEventTask";
        taskParam.pstArg = (VOID *)&g_taskIdArray[i];
        
        ret = LOS_TaskCreate(&g_taskIdArray[i], &taskParam);
        if (ret != LOS_OK) {
            printf("Task %d create failed! ret=0x%x\n", i, ret);
            return ret;
        }
    }
    
    // 随机触发事件销毁
    if (rand() % 3) {
        for (int i = 0; i < TEST_TASK_NUM; i++) {
            // 测试非法参数销毁
            if (rand() % 2) {
                LOS_EventDestroy(NULL);  // 传递NULL指针
            }
            
            // 模拟并发销毁
            if (rand() % 2) {
                g_eventDestroyFlag[i] = 1;
                LOS_EventDestroy(&g_eventArray[i]);
            }
        }
    }
    
    // 验证资源释放
    for (int i = 0; i < TEST_TASK_NUM; i++) {
        if (!g_eventDestroyFlag[i]) {
            // 强制销毁未销毁的事件
            LOS_EventDestroy(&g_eventArray[i]);
        }
    }
    
    printf("Fuzz test completed, check event operations and memory leaks.\n");
    return LOS_OK;
}

// 为每个核心构建独立测试任务（多核场景）
#if (LOSCFG_KERNEL_SMP == YES)
VOID TaskEntry_CrossCore(VOID *arg)
{
    UINT32 coreId = (UINT32)(UINTPTR)arg % LOS_MpCoreNum();
    UINT32 ret = LOS_TaskSwtchTo(coreId);  // 切换到指定核
    if (ret == LOS_OK)
        FuzzTest_MainEntry();
}
#endif /* LOSCFG_KERNEL_SMP */

INT32 main(INT32 argc, CHAR **argv)
{
    UINT32 ret;
    
    // 多核测试（可选）
    #if (LOSCFG_KERNEL_SMP == YES)
    TSK_INIT_PARAM_S taskCore[LOSCFG_KERNEL_CORE_NUM];
    for (UINT32 i = 0; i < LOSCFG_KERNEL_CORE_NUM; i++) {
        taskCore[i].pfnTaskEntry = (TSK_ENTRY_FUNC)TaskEntry_CrossCore;
        taskCore[i].pstArg = (VOID *)(UINTPTR)i;
        taskCore[i].uarg = NULL;
        taskCore[i].name = "CoreFuzzTask";
        taskCore[i].priority = 3;
        taskCore[i].stackSize = 0x8000;
        ret = LOS_TaskCreate(&g_taskIdArray[i], &taskCore[i]);
        if (ret != LOS_OK) {
            return ret;
        }
    }
    #else
    return FuzzTest_MainEntry();
    #endif
    
    return 0;
}
