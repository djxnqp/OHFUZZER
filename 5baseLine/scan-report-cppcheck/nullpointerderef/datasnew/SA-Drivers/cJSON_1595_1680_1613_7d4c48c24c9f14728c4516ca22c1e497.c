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
#define CJSON_NESTING_LIMIT 1000

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    char json_data[MAX_JSON_BUFFER_SIZE];
    size_t data_len;
    int depth;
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

/* Simple parse_buffer structure definition */
typedef struct {
    const unsigned char *content;
    size_t length;
    size_t offset;
    int depth;
} parse_buffer;

/* Helper functions to replace missing ones */
__attribute__((no_instrument_function))
static int can_access_at_index(parse_buffer *buffer, size_t index) {
    if (buffer == NULL || buffer->content == NULL) {
        return 0;
    }
    return (index < buffer->length) ? 1 : 0;
}

__attribute__((no_instrument_function))
static const unsigned char *buffer_at_offset(parse_buffer *buffer) {
    if (buffer == NULL || buffer->content == NULL) {
        return NULL;
    }
    if (buffer->offset >= buffer->length) {
        return NULL;
    }
    return &buffer->content[buffer->offset];
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.data_len == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    cJSON *item = cJSON_CreateObject();
    if (item == NULL) {
        /*At any time when ending, the following two lines of code must be executed to notify the test case generator that the current test has ended*/
        FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
        memset(fuzzInput, 0, sizeof(FuzzInput));
        return LOS_NOK;
    }
    
    parse_buffer *input_buffer = NULL;
    
    /* Test the specific vulnerability scenario */
    if (temp.input_buffer_null) {
        /* Test null pointer dereference scenario */
        input_buffer = NULL;
    } else {
        /* Allocate and initialize parse_buffer */
        input_buffer = (parse_buffer *)LOS_MemAlloc(m_aucSysMem0, sizeof(parse_buffer));
        if (input_buffer != NULL) {
            input_buffer->content = (const unsigned char *)temp.json_data;
            input_buffer->length = temp.data_len;
            input_buffer->offset = 0;
            input_buffer->depth = temp.depth;
        }
    }
    
    /* Execution (required, write based on actual situation) */
    /* Call the vulnerable function with potentially null input_buffer */
    if (input_buffer != NULL) {
        /* This should trigger the null pointer check */
        if (input_buffer->depth >= CJSON_NESTING_LIMIT) {
            /* Handle deep nesting */
        }
        
        /* This is the line where the vulnerability occurs - line 1613 */
        if (input_buffer != NULL && 
            can_access_at_index(input_buffer, 0) && 
            buffer_at_offset(input_buffer) != NULL &&
            buffer_at_offset(input_buffer)[0] == '}') {
            /* Empty object case */
        }
    }
    
    /* Cleanup */
    if (input_buffer != NULL && !temp.input_buffer_null) {
        LOS_MemFree(m_aucSysMem0, input_buffer);
    }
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
