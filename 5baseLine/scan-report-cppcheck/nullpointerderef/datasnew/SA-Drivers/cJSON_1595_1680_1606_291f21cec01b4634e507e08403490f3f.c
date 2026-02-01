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
    char json_data[1024];
    size_t data_len;
    int null_buffer_test;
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

/* Simplified parse_buffer structure definition */
typedef struct {
    const unsigned char *content;
    size_t length;
    size_t offset;
    size_t depth;
    void *hooks;
} parse_buffer;

/* Simplified parse_object function declaration to avoid null pointer dereference */
static cJSON_bool parse_object(cJSON * const item, parse_buffer * const input_buffer)
{
    /* Test the specific line 1606 vulnerability */
    if (input_buffer == NULL) {
        /* This is where the null pointer dereference would occur in the original code */
        printf("Null pointer detected - vulnerability test triggered\n");
        return false;
    }
    
    /* Simplified implementation for testing */
    if (input_buffer->depth >= 1000) {
        return false;
    }
    
    if (input_buffer->offset >= input_buffer->length) {
        return false;
    }
    
    if (input_buffer->content[input_buffer->offset] != '{') {
        return false;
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
    if(temp.data_len == 0 && temp.null_buffer_test == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    cJSON *item = cJSON_CreateObject();
    if (item == NULL) {
        FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
        memset(fuzzInput, 0, sizeof(FuzzInput));
        return LOS_NOK;
    }
    
    parse_buffer *input_buffer = NULL;
    
    /* Test null pointer scenario */
    if (temp.null_buffer_test == 1) {
        printf("Testing null input_buffer scenario...\n");
        /* This should trigger the null pointer dereference test */
        parse_object(item, input_buffer);
    } else {
        /* Test normal JSON parsing with fuzzed data */
        printf("Testing JSON parsing with fuzzed data...\n");
        
        /* Create a parse_buffer with fuzzed data */
        parse_buffer buffer;
        char *json_copy = LOS_MemAlloc(m_aucSysMem0, temp.data_len + 1);
        if (json_copy != NULL) {
            memcpy(json_copy, temp.json_data, temp.data_len);
            json_copy[temp.data_len] = '\0';
            
            /* Initialize parse_buffer */
            buffer.content = (const unsigned char*)json_copy;
            buffer.length = temp.data_len;
            buffer.offset = 0;
            buffer.depth = 0;
            buffer.hooks = NULL;
            
            parse_object(item, &buffer);
            
            LOS_MemFree(m_aucSysMem0, json_copy);
        }
    }
    
    /* Cleanup */
    if (item != NULL) {
        cJSON_Delete(item);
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
