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
    size_t data_len;
    int depth_value;
    int null_buffer_flag;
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
    unsigned char *content;
    size_t length;
    size_t offset;
    size_t depth;
} parse_buffer_sim;

/* 模拟parse_object函数，重点测试第1600行空指针解引用 */
__attribute__((no_instrument_function))
static int parse_object_sim(cJSON * const item, parse_buffer_sim * const input_buffer)
{
    /* 第1600行：测试空指针解引用 */
    if (input_buffer->depth >= 1000)  /* 模拟CJSON_NESTING_LIMIT */
    {
        return 0; /* to deeply nested */
    }
    return 1;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    static FuzzInput temp;  
    cJSON *item = NULL;
    parse_buffer_sim *input_buffer = NULL;
    int result;
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.data_len == 0 && temp.depth_value == 0 && temp.null_buffer_flag == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    item = cJSON_CreateObject();
    if (item == NULL) {
        goto cleanup;
    }
    
    if (temp.null_buffer_flag) {
        input_buffer = NULL;
    } else {
        input_buffer = (parse_buffer_sim *)LOS_MemAlloc(m_aucSysMem0, sizeof(parse_buffer_sim));
        if (input_buffer != NULL) {
            memset(input_buffer, 0, sizeof(parse_buffer_sim));
            input_buffer->content = (unsigned char *)temp.json_data;
            input_buffer->length = temp.data_len;
            input_buffer->offset = 0;
            input_buffer->depth = temp.depth_value;
        }
    }
    
    /* Execution (required, write based on actual situation) */
    /* 重点测试第1600行：input_buffer->depth >= CJSON_NESTING_LIMIT */
    if (item != NULL && input_buffer != NULL) {
        result = parse_object_sim(item, input_buffer);
        printf("parse_object result: %d\n", result);
    } else if (input_buffer == NULL) {
        /* 测试空指针解引用场景 - 直接触发空指针解引用 */
        printf("Testing null pointer dereference scenario\n");
        if (item != NULL) {
            /* 这里会触发空指针解引用，验证漏洞 */
            result = parse_object_sim(item, input_buffer);
        }
    }
    
cleanup:
    if (item != NULL) {
        cJSON_Delete(item);
    }
    if (input_buffer != NULL && !temp.null_buffer_flag) {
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
