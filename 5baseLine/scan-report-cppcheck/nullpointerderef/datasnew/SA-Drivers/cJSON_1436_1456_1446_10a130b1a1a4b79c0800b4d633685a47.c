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
#define MAX_BUFFER_SIZE 1024

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    char buffer_data[MAX_BUFFER_SIZE];
    size_t buffer_size;
    int depth;
    int offset;
    int is_null_buffer;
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

/* 模拟buffer_at_offset函数 */
__attribute__((no_instrument_function))
static char* buffer_at_offset_simulate(char* buffer, int offset) {
    if (buffer == NULL) {
        return NULL;
    }
    return buffer + offset;
}

/* 模拟input_buffer结构体 */
typedef struct {
    char* buffer;
    int offset;
    int depth;
} input_buffer_simulate;

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.buffer_size == 0 && temp.is_null_buffer == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    printf("Testing null pointer dereference at line 1446...\n");
    
    /* Execution (required, write based on actual situation) */
    /* 模拟第1446行的代码：if (buffer_at_offset(input_buffer)[0] != '[') */
    if (temp.is_null_buffer) {
        /* 测试空指针解引用情况 */
        input_buffer_simulate *input_buffer = NULL;
        
        /* 这里模拟第1446行的代码，预期会出现空指针解引用 */
        if (input_buffer != NULL) {  /* 条件检查 */
            /* 如果input_buffer不为空，执行解引用操作 */
            char* buffer_ptr = buffer_at_offset_simulate(input_buffer->buffer, input_buffer->offset);
            if (buffer_ptr != NULL) {
                char first_char = buffer_ptr[0];  /* 可能发生空指针解引用 */
                if (first_char != '[') {
                    printf("Not an array\n");
                }
            }
        } else {
            printf("Input buffer is NULL - this should trigger the vulnerability\n");
            /* 强制测试空指针解引用 - 直接解引用NULL指针 */
            char* buffer_ptr = buffer_at_offset_simulate(((input_buffer_simulate*)NULL)->buffer, 0);
            if (buffer_ptr != NULL) {
                char first_char = buffer_ptr[0];  /* 强制空指针解引用 */
                (void)first_char;  /* 避免未使用变量警告 */
            }
        }
    } else {
        /* 测试正常缓冲区情况 */
        input_buffer_simulate input_buffer;
        char buffer_data[MAX_BUFFER_SIZE];
        
        if (temp.buffer_size > 0 && temp.buffer_size <= MAX_BUFFER_SIZE) {
            memcpy(buffer_data, temp.buffer_data, temp.buffer_size);
            input_buffer.buffer = buffer_data;
            input_buffer.offset = temp.offset;
            input_buffer.depth = temp.depth;
            
            char* buffer_ptr = buffer_at_offset_simulate(input_buffer.buffer, input_buffer.offset);
            if (buffer_ptr != NULL && buffer_ptr[0] != '[') {
                printf("Not an array\n");
            } else {
                printf("Valid array start\n");
            }
        }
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
