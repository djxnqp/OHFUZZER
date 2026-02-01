#include "los_event.h"
#include <stdlib.h>
#include <time.h>

#define MAX_EVENTS 0x3FFFFFFF  // 禁用第25位

// 随机事件掩码生成函数
UINT32 genEventMask() {
    unsigned int mask = rand() & MAX_EVENTS;
    // 确保不设置第25位
    mask &= ~(1 << 25);
    return mask;
}

void FuzzEventTest(EVENT_CB_S *eventCB) {
    UINT32 retVal;
    UINT32 eventMask;
    UINT32 timeout;
    UINT32 waitMode;

    // 测试非法指针情况
    retVal = LOS_EventRead(NULL, 0x1, LOS_WAITMODE_AND, 0);
    (void)retVal; // 避免编译警告

    // 有效测试用例
    eventMask = genEventMask();
    waitMode = (rand() % 2) ? LOS_WAITMODE_AND : LOS_WAITMODE_OR;
    timeout = (rand() % 1000);  // 随机超时时间

    // 不同读取模式测试
    retVal = LOS_EventRead(eventCB, eventMask, waitMode, timeout);
    if (retVal != eventMask && (retVal & MAX_EVENTS) != 0) {
        // 处理异常返回值
    }

    // 超时测试场景
    timeout = 0;  // 无超时
    retVal = LOS_EventRead(eventCB, eventMask, waitMode, timeout);
    
    // 边界值测试
    for (int i = 0; i < 5; i++) {
        retVal = LOS_EventRead(eventCB, (1 << (rand() % 31)), waitMode, 
                              (rand() % 100));
    }

    // 位组合测试
    UINT32 bits[3] = {rand() % 32, rand() % 32, rand() % 32};
    eventMask = (1 << bits[0]) | (1 << bits[1]) | (1 << bits[2]);
    
    retVal = LOS_EventRead(eventCB, eventMask, waitMode, 100);
    
    // 事件清除后验证
    LOS_EventClear(eventCB, eventMask, &retVal);
    retVal = LOS_EventRead(eventCB, eventMask, waitMode, 0);
}

void FuzzEventStress(EVENT_CB_S *eventCB) {
    UINT32 taskID;
    TASK_DESC_T taskDesc;

    // 创建多个任务进行并发测试
    for (int i = 0; i < 3; i++) {
        taskDesc.pfnTaskEntry = FuzzEventTest;
        taskDesc.usTaskPrio = i + 1;
        taskDesc.uwStackSize = 0x1000;
        taskDesc.vpParam = eventCB;
        taskDesc.uwResved = 0;
        
        LOS_TaskCreate(&taskID, &taskDesc);
    }

    // 模拟系统锁任务状态
    LOS_SemaphoreCreate(0);
    LOS_SemaphoreWait();  // 锁住调度
   (UINT32)LOS_EventRead(eventCB, 0x1, LOS_WAITMODE_AND, 0);  // 预期阻塞失败
    LOS_SemaphoreDelete();  // 解锁

    // 大规模事件组合测试
    for (int i = 0; i < 10000; i++) {
        FuzzEventTest(eventCB);
    }
}

int main() {
    EVENT_CB_S event;
    srand((unsigned int)time(NULL));  // 初始化随机种子
    
    // 初始化事件对象
    LOS_EventInit(&event);

    // 执行基础测试
    FuzzEventTest(&event);

    // 执行压力测试
    FuzzEventStress(&event);

    // 清理资源
    LOS_EventDelete(&event);

    return 0;
}
