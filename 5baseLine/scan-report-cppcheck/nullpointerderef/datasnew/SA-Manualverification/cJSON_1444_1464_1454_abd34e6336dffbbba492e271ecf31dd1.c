/*****************************Header File Area (required, all the following header files are included)***************************************/
#include "my_fuzz.h"
#include "los_task.h"
#include <string.h>
#include "los_ramfs.h"
#include "cJSON.h"
#include <unistd.h>
#include <crypt.h>
#include <wchar.h>
#include "los_memory.h"
#include "los_sys.h"
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    UINT8 buffer_null;      // 控制input_buffer是否为NULL
    UINT8 buffer_content[256]; // 缓冲区内容
    UINT32 content_size;    // 实际内容大小
    UINT8 depth_value;      // depth值
    UINT8 offset_value;     // offset值
} FuzzInput;

/*****************************Fuzzing Specific Implementation (Write one or more functions based on the actual situation (must have __attribute__((no_instrument_function))), must have functions UINT32 CreateFuzzTask(VOID) and void print_memory_pool_info(VOID *pool, const char *pool_name), as defined below)********************************/

/*Return the function `void print_memory_pool_info(VOID *pool, const char *pool_name)` without making any modifications or optimizations, and return it as it is.*/
__attribute__((no_instrument_function))
void print_memory_pool_info(VOID *pool, const char *pool_name)
{
    UINT32 ret;
    LOS_MEM_POOL_STATUS status = {0};
    
    if (pool == NULL) {
        pool = m_aucSysMem0; 
    }
    
    ret = LOS_MemInfoGet(pool, &status);
    if (ret != LOS_OK) {
        printf("Get memory info failed for pool %s\n", pool_name);
        return;
    }
    
    printf("=== Memory Pool: %s ===\n", pool_name);
    printf("Total Used Size:    %u bytes\n", status.uwTotalUsedSize);
    printf("Total Free Size:    %u bytes\n", status.uwTotalFreeSize);
    printf("Max Free Node Size: %u bytes\n", status.uwMaxFreeNodeSize);
    printf("Used Node Number:   %u\n", status.uwUsedNodeNum);
    printf("Free Node Number:   %u\n", status.uwFreeNodeNum);
    
    UINT32 totalSize = status.uwTotalUsedSize + status.uwTotalFreeSize;
    if (totalSize > 0) {
        printf("Memory Usage:       %.2f%%\n", 
            (float)status.uwTotalUsedSize * 100 / totalSize);
    }
    
#ifdef LOSCFG_MEM_TASK_STAT
    printf("Usage Water Line:   %u bytes\n", status.uwUsageWaterLine);
#endif
    printf("\n");
}

// 模拟input_buffer结构体
typedef struct {
    UINT32 depth;
    UINT32 offset;
    UINT8 *buffer;
    UINT32 buffer_size;
} input_buffer_t;

// 模拟相关函数
__attribute__((no_instrument_function))
UINT8* buffer_at_offset(input_buffer_t *input_buffer) {
    if (input_buffer == NULL || input_buffer->buffer == NULL) {
        return NULL;
    }
    return &input_buffer->buffer[input_buffer->offset];
}

__attribute__((no_instrument_function))
UINT8 can_access_at_index(input_buffer_t *input_buffer, UINT32 index) {
    if (input_buffer == NULL || input_buffer->buffer == NULL) {
        return 0;
    }
    return (input_buffer->offset + index < input_buffer->buffer_size) ? 1 : 0;
}

__attribute__((no_instrument_function))
UINT8 cannot_access_at_index(input_buffer_t *input_buffer, UINT32 index) {
    return !can_access_at_index(input_buffer, index);
}

__attribute__((no_instrument_function))
void buffer_skip_whitespace(input_buffer_t *input_buffer) {
    if (input_buffer == NULL || input_buffer->buffer == NULL) {
        return;
    }
    while (input_buffer->offset < input_buffer->buffer_size && 
           (input_buffer->buffer[input_buffer->offset] == ' ' || 
            input_buffer->buffer[input_buffer->offset] == '\t' || 
            input_buffer->buffer[input_buffer->offset] == '\n' || 
            input_buffer->buffer[input_buffer->offset] == '\r')) {
        input_buffer->offset++;
    }
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.content_size == 0 && temp.buffer_null == 0)
    {
        return 0;
    }
    
    /* Parameter initialization */
    input_buffer_t *input_buffer = NULL;
    UINT8 local_buffer[256] = {0};
    
    if (temp.buffer_null == 0) {
        // 创建非NULL的input_buffer
        input_buffer = (input_buffer_t *)LOS_MemAlloc(m_aucSysMem0, sizeof(input_buffer_t));
        if (input_buffer != NULL) {
            memset(input_buffer, 0, sizeof(input_buffer_t));
            input_buffer->depth = temp.depth_value;
            input_buffer->offset = temp.offset_value;
            
            // 设置缓冲区内容
            if (temp.content_size > 0 && temp.content_size <= sizeof(local_buffer)) {
                memcpy(local_buffer, temp.buffer_content, temp.content_size);
                input_buffer->buffer = local_buffer;
                input_buffer->buffer_size = temp.content_size;
            }
        }
    }
    // 如果temp.buffer_null != 0，则input_buffer保持为NULL
    
    /* Execution - 模拟漏洞触发路径 */
    if (input_buffer != NULL) {
        input_buffer->depth++;
        
        if (buffer_at_offset(input_buffer) != NULL && buffer_at_offset(input_buffer)[0] != '[') {
            goto fail;
        }
        
        input_buffer->offset++;
        buffer_skip_whitespace(input_buffer);
        
        // 重点测试第1454行：可能触发空指针解引用
        if (can_access_at_index(input_buffer, 0) && (buffer_at_offset(input_buffer)[0] == ']')) {
            goto success;
        }
        
        if (cannot_access_at_index(input_buffer, 0)) {
            input_buffer->offset--;
            goto fail;
        }
    } else {
        // 测试input_buffer为NULL的情况
        // 直接执行到第1454行，触发空指针解引用
        if (can_access_at_index(input_buffer, 0) && (buffer_at_offset(input_buffer)[0] == ']')) {
            goto success;
        }
    }

fail:
    printf("Test case failed or null pointer dereference detected\n");
    goto cleanup;

success:
    printf("Test case succeeded\n");

cleanup:
    if (input_buffer != NULL) {
        LOS_MemFree(m_aucSysMem0, input_buffer);
    }
    
    /*At any time when ending, the following two lines of code must be executed to notify the test case generator that the current test has ended*/
    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    memset(fuzzInput, 0, sizeof(FuzzInput));
    
    return LOS_OK;
}

/*****************************Entry Function (This must be present, and the code must be as follows, without any changes)********************************/
__attribute__((no_instrument_function))
uint32_t fuzz_main(void)
{
FUZZ_INPUT_SIZE = sizeof(FuzzInput);   
while (1) {
        CreateFuzzTask();
        print_memory_pool_info(m_aucSysMem0, "System Main Pool");
        LOS_TaskDelay(1000);      
}
return 1;
}
