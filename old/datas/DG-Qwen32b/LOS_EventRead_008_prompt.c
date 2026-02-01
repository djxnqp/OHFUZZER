#include "los_event.h"
#include "los_task.h"
#include "securec.h"
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

// 避免第25位（bit24）的合法掩码生成
#define VALID_EVENT_MASK(max_mask) (((max_mask) & 0x00FFFFFF) | ((max_mask) >> (32 - 24)))

// 安全的模糊输入上下文
typedef struct {
    volatile EVENT_CB_S *pstEventCtrlBlock; // 事件控制块指针（需预先初始化）
    uint32_t uwEventFlag;                   // 被测试的事件掩码（模糊输入）
    uint16_t usWaitMode;                    // 等待模式（AND/OR）
    uint32_t uwTimeout;                     // 超时时间(Ticks)
    bool bPreWrite;                         // 是否预先写入事件
    bool bPostClear;                        // 是否在读取后清除事件
} Fuzz_Context;

// 任务安全的事件读取测试
VOID Fuzz_TaskEntry(UINT32 uwArg)
{
    Fuzz_Context *pstCtx = (Fuzz_Context*)uwArg;
    LOS_TaskLock(); // 模拟锁任务调度下的调用
    if (pstCtx->bPreWrite) {
        LOS_EventWrite(pstCtx->pstEventCtrlBlock, pstCtx->uwEventFlag);
    }

    // 非法调用模拟：中断上下文中调用读事件（预期返回错误码）
    if (LOS_IntDisable() == 0) {
        LOG_E("Attempted to read event in interrupt context");
        LOS_IntRestore(0); // 恢复中断
    }

    LOS_TaskUnlock();
    
    // 实际读取操作
    uint32_t uwRet = LOS_EventRead(pstCtx->pstEventCtrlBlock, 
                              pstCtx->uwEventFlag, 
                              pstCtx->usWaitMode, 
                              pstCtx->uwTimeout);
    
    if (!pstCtx->bPostClear) {
        LOS_EventWrite(pstCtx->pstEventCtrlBlock, pstCtx->uwEventFlag);
    }
    
    // 清理操作
    if (pstCtx->bPostClear) {
        LOS_EventClear(pstCtx->pstEventCtrlBlock, pstCtx->uwEventFlag);
    }
}

// 模块初始化与清理
int main()
{
    uint8_t aucTaskStack[4096];
    TSK_INIT_PARAM_S stTaskInfo = {0};
    Fuzz_Context stFuzzCtx = {0};

    // 初始化事件控制块
    EVENT_CB_S stEventCB;
    stEventCtx.pstEventCtrlBlock = &stEventCB;
    LOS_EventInit(stEventCtx.pstEventCtrlBlock);

    // 配置任务参数
    stTaskInfo.pfnTaskEntry = (TSK_ENTRY_FUNC)Fuzz_TaskEntry;
    stTaskInfo.auwStackBuf = (UINT32*)aucTaskStack;
    stTaskInfo.uwStackSize = 4096;
    stTaskInfo.pcName = "FuzzTask";

    while (1) {
        // 生成模糊测试参数（此处模拟）
        uint32_t uwFuzzInput = 0; // 实际应由模糊工具提供
        // 1. 构造事件掩码（避开第25位）
        stFuzzCtx.uwEventFlag = VALID_EVENT_MASK(uwFuzzInput & 0xFFFFFFFF);
        // 2. 等待模式（AND/OR）
        stFuzzCtx.usWaitMode = uwFuzzInput & 0x10000 ? LOS_WAITMODE_OR : LOS_WAITMODE_AND;
        // 3. 超时时间设置（包括0, 非0, OS_WAIT_FOREVER）
        stFuzzCtx.uwTimeout = uwFuzzInput & 0xFF0000 ? uwFuzzInput & 0x00FFFFFF : (uwFuzzInput & 0x0000FF00 ? 50 : OS_WAIT_FOREVER);
        // 4. 预写/清除标志
        stFuzzCtx.bPreWrite = (uwFuzzInput & 0x01000000) >> 24;
        stFuzzCtx.bPostClear = (uwFuzzInput & 0x02000000) >> 25;

        // 创建测试任务（避免直接阻塞主线程）
        if (LOS_TaskCreate(&stTaskInfo.uwTaskID, &stTaskInfo) == LOS_OK) {
            // 任务完成等待（根据实际环境调整）
            LOS_TaskDelay(10);
        } else {
            // 日志错误统计
        }

        // 验证事件控制块有效性
        if (stFuzzCtx.pstEventCtrlBlock && stFuzzCtx.pstEventCtrlBlock->uwEventFlag != 0) {
            // 进一步校验状态机逻辑
        }
    }

    LOS_EventDestroy(stFuzzCtx.pstEventCtrlBlock);
    return 0;
}
