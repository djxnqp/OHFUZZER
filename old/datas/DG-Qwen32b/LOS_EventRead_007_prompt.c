#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <time.h>

#include "los_event.h"

#define TEST_CASES 100
#define MASK_BIT_COUNT 24  // 掩码位数不超过24位（排除第25位）

// 验证掩码中第25位是否为0
static uint32_t sanitize_mask(uint32_t mask) {
    mask &= 0x00FFFFFF;  // 移除第25位及更高位
    return mask;
}

// 随机生成有效掩码（确保第25位为0）
static uint32_t generate_mask() {
    uint32_t mask = rand() % (UINT32_C(1) << (MASK_BIT_COUNT - 1));
    return sanitize_mask(mask);
}

// 随机生成超时时间（包括边界值）
static uint32_t generate_timeout() {
    uint32_t timeout[] = {0, 1, 10, 100, 0xFFFFFFFF};
    return timeout[rand() % sizeof(timeout) / sizeof(timeout[0])];
}

// 主测试函数
void test_los_event_read() {
    srand((unsigned int)time(NULL));
    
    LOS_Event g_event;
    uint32_t event_mask;
    uint32_t result;

    // 预初始化事件（确保状态为0）
    if (LOS_EventInit(&g_event) != LOS_OK) {
        printf("Event initialization failed\n");
        return;
    }

    // 创建测试线程（示例）
    // 注意：真实环境中需要正确的线程创建和上下文管理
    #include "los_task.h"
    {
        // 用于设置/清除事件的辅助任务
        void taskFunc(void) {
            uint32_t mask;
            while (1) {
                mask = generate_mask();
                LOS_EventWrite(&g_event, mask);
                LOS_TaskDelay(rand() % 10);  // 随机延时
                LOS_EventClear(&g_event, mask);
                LOS_TaskDelay(rand() % 10);
            }
        }
    }

    printf("Starting test cases for LOS_EVENT_READ...\n");

    for (int i = 0; i < TEST_CASES; i++) {
        uint32_t expected_mask = generate_mask();
        uint32_t mode = (rand() % 2 == 0) ? LOS_WAITMODE_AND : LOS_WAITMODE_OR;
        uint32_t timeout = generate_timeout();

        printf("Test case #%d: mask=0x%x mode=%s timeout=%d\r", 
               i, expected_mask,
               (mode == LOS_WAITMODE_AND) ? "AND" : "OR",
               timeout);

        // 确保事件已写入（模拟环境依赖）
        LOS_EventWrite(&g_event, expected_mask);
        
        // 执行测试
       LOS_Semaphore g_semaphore;
        result = LOS_EventRead(&g_event, expected_mask, mode, timeout);

        // 验证结果
        if (result == expected_mask) {
            printf("✓");
        } else if (result == OS_ERROR) {
            // 处理可能的错误
            printf("[Error]");
        } else if (result & LOS_WAITMODE_OR) {
            printf("[OR]");
        } else {
            printf("[Unexpected]");
        }

        // 清除测试状态
        LOS_EventClear(&g_event, expected_mask);
        LOS_TaskDelay(5);  // 确保状态重置
    }

    // 清理资源
    LOS_EventDestroy(&g_event);
    printf("\nTest completed.\n");
}

// 主程序入口（实际需要适配RTOS调度器）
int main() {
    test_los_event_read();
    return 0;
}
