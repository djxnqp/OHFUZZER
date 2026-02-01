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
    CHAR json_data[MAX_JSON_BUFFER_SIZE];
    UINT32 json_length;
    UINT32 depth_value;
    UINT32 offset_value;
    UINT8 null_buffer_flag;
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

// 模拟parse_buffer结构体
typedef struct {
    UINT32 depth;
    UINT32 offset;
    CHAR *content;
    UINT32 length;
} test_parse_buffer;

// 模拟parse_array函数，重点关注第1444行的空指针解引用
__attribute__((no_instrument_function)) 
static cJSON_bool test_parse_array(cJSON * const item, test_parse_buffer * const input_buffer)
{
    // 模拟原始函数中的第1444行：input_buffer->depth++;
    if (input_buffer != NULL) {
        input_buffer->depth++;  // 正常情况
    } else {
        // 这里会触发空指针解引用，模拟原始漏洞
        input_buffer->depth++;  // 第1444行：空指针解引用
    }
    return false;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    static FuzzInput temp;  
    cJSON *item = NULL;
    test_parse_buffer *input_buffer = NULL;
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.json_length == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    item = cJSON_CreateObject();
    if (item == NULL) {
        goto cleanup;
    }
    
    if (temp.null_buffer_flag) {
        input_buffer = NULL;  // 测试空指针情况
    } else {
        input_buffer = (test_parse_buffer *)LOS_MemAlloc(m_aucSysMem0, sizeof(test_parse_buffer));
        if (input_buffer != NULL) {
            input_buffer->depth = temp.depth_value;
            input_buffer->offset = temp.offset_value;
            input_buffer->content = temp.json_data;
            input_buffer->length = temp.json_length;
        }
    }
    
    /* Execution (required, write based on actual situation) */
    // 调用模拟的parse_array函数测试第1444行的空指针解引用
    test_parse_array(item, input_buffer);
    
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
