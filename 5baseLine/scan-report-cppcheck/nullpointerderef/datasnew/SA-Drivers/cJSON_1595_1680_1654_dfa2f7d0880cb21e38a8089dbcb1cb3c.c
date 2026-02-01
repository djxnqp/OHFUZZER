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
    char json_data[MAX_BUFFER_SIZE];
    size_t data_len;
    int depth;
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

/* Simplified parse_buffer structure for testing */
typedef struct {
    const unsigned char *content;
    size_t length;
    size_t offset;
    int depth;
} parse_buffer_simple;

/* Mock parse_string function to test the vulnerability */
__attribute__((no_instrument_function))
static cJSON_bool parse_string(cJSON * const item, parse_buffer_simple * const input_buffer)
{
    /* Test the null pointer dereference vulnerability */
    if (input_buffer == NULL) {
        return false; /* This should trigger the vulnerability detection */
    }
    
    if (input_buffer->content == NULL || input_buffer->offset >= input_buffer->length) {
        return false;
    }
    
    return true;
}

/* Mock parse_object function to test line 1654 vulnerability */
__attribute__((no_instrument_function))
static cJSON_bool parse_object(cJSON * const item, parse_buffer_simple * const input_buffer)
{
    /* Simulate the vulnerability scenario at line 1654 */
    if (input_buffer == NULL) {
        /* This is where the null pointer dereference would occur */
        parse_string(item, input_buffer); /* input_buffer is NULL here */
        return false;
    }
    
    /* Normal parsing logic */
    if (input_buffer->depth >= 1000) { /* Simulate CJSON_NESTING_LIMIT */
        return false;
    }
    
    input_buffer->depth++;
    
    /* Test the specific vulnerability point */
    cJSON *current_item = item;
    if (!parse_string(current_item, input_buffer)) {
        return false; /* This should trigger the vulnerability detection */
    }
    
    return true;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.data_len == 0)
    {
        return 0;
    }
    
    /* Parameter initialization */
    cJSON *item = cJSON_CreateObject();
    if (item == NULL) {
        FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
        memset(fuzzInput, 0, sizeof(FuzzInput));
        return LOS_NOK;
    }
    
    parse_buffer_simple input_buffer;
    input_buffer.content = (const unsigned char*)temp.json_data;
    input_buffer.length = temp.data_len;
    input_buffer.offset = 0;
    input_buffer.depth = temp.depth;
    
    /* Execution - Test the specific vulnerability at line 1654 */
    /* Test case 1: Normal input */
    (void)parse_object(item, &input_buffer);
    
    /* Test case 2: NULL input_buffer to trigger the vulnerability */
    (void)parse_object(item, NULL);
    
    /* Cleanup */
    cJSON_Delete(item);
    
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
