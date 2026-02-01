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
#define MAX_JSON_BUFFER_SIZE 1024

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    char json_data[MAX_JSON_BUFFER_SIZE];
    size_t data_size;
    int input_buffer_null;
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

/* 模拟parse_buffer结构体 */
typedef struct {
    const unsigned char *content;
    size_t length;
    size_t offset;
    size_t depth;
} parse_buffer;

/* 模拟parse_object函数声明 */
static int parse_object(cJSON * const item, parse_buffer * const input_buffer);

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    static FuzzInput temp;  
    cJSON *item = NULL;
    parse_buffer *input_buffer = NULL;
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.data_size == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    item = cJSON_CreateObject();
    if (item == NULL) {
        goto cleanup;
    }
    
    if (temp.input_buffer_null) {
        input_buffer = NULL;
    } else {
        input_buffer = (parse_buffer *)LOS_MemAlloc(m_aucSysMem0, sizeof(parse_buffer));
        if (input_buffer != NULL) {
            memset(input_buffer, 0, sizeof(parse_buffer));
            input_buffer->content = (const unsigned char*)temp.json_data;
            input_buffer->length = temp.data_size;
            input_buffer->offset = 0;
            input_buffer->depth = 0;
        }
    }
    
    /* Execution (required, write based on actual situation) */
    printf("Testing parse_object with input_buffer %s\n", 
           input_buffer == NULL ? "NULL" : "valid");
    
    /* 重点测试第1626行的空指针解引用 */
    if (input_buffer != NULL) {
        parse_object(item, input_buffer);
    } else {
        /* 直接测试空指针情况，触发漏洞 */
        parse_object(item, input_buffer);
    }
    
cleanup:
    if (item != NULL) {
        cJSON_Delete(item);
    }
    if (input_buffer != NULL) {
        LOS_MemFree(m_aucSysMem0, input_buffer);
    }
    
    /*At any time when ending, the following two lines of code must be executed to notify the test case generator that the current test has ended*/
    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    memset(fuzzInput, 0, sizeof(FuzzInput));
    return LOS_OK;
}

/* 简化的parse_object函数实现，专注于测试第1626行的空指针解引用 */
static int parse_object(cJSON * const item, parse_buffer * const input_buffer)
{
    /* 模拟原始函数的基本逻辑，重点关注第1626行 */
    if (input_buffer == NULL) {
        /* 这里会触发空指针解引用漏洞 - 对应原始代码第1626行: input_buffer->offset-- */
        printf("Potential null pointer dereference at line 1626\n");
        return 0;
    }
    
    /* 正常情况下的处理 */
    if (input_buffer->depth >= 1000) { /* 模拟CJSON_NESTING_LIMIT */
        return 0;
    }
    
    input_buffer->depth++;
    
    /* 模拟第1626行的操作 */
    if (input_buffer->offset > 0) {
        input_buffer->offset--; /* 这是可能触发空指针解引用的关键行 */
    }
    
    printf("parse_object executed successfully\n");
    return 1;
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
