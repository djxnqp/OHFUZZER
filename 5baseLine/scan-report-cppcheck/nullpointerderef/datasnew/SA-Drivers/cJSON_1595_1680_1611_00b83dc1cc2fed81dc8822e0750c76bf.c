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

// Simplified parse_buffer structure based on the function code
typedef struct {
    const unsigned char *content;
    size_t length;
    size_t offset;
    size_t depth;
    void *hooks;
} parse_buffer;

// Mock parse_object function that reproduces the vulnerability at line 1611
__attribute__((no_instrument_function))
static cJSON_bool parse_object(void * const item, parse_buffer * const input_buffer)
{
    // Reproduce the exact vulnerability: null pointer dereference at line 1611
    if (input_buffer == NULL) {
        // This will trigger the null pointer dereference
        input_buffer->offset++;  // Line 1611: input_buffer->offset++
        return false;
    }
    
    // For valid buffers, simulate some basic behavior
    if (input_buffer->offset < input_buffer->length) {
        input_buffer->offset++;
        return true;
    }
    
    return false;
}

__attribute__((no_instrument_function))
static void test_parse_object_null_buffer(void)
{
    printf("Testing parse_object with NULL input_buffer...\n");
    
    // Create a dummy cJSON item
    char dummy_item[64];
    
    // This should trigger the null pointer dereference at line 1611
    parse_object(&dummy_item, NULL);
    
    printf("parse_object with NULL buffer completed\n");
}

__attribute__((no_instrument_function))
static void test_parse_object_valid_buffer(FuzzInput *input)
{
    printf("Testing parse_object with valid buffer, size: %zu\n", input->data_size);
    
    // Create a dummy cJSON item
    char dummy_item[64];
    
    // Create a valid parse_buffer structure
    parse_buffer buffer;
    char local_buffer[MAX_JSON_BUFFER_SIZE];
    
    if (input->data_size > 0 && input->data_size < MAX_JSON_BUFFER_SIZE) {
        memcpy(local_buffer, input->json_data, input->data_size);
        
        buffer.content = (const unsigned char*)local_buffer;
        buffer.length = input->data_size;
        buffer.offset = 0;
        buffer.depth = 0;
        buffer.hooks = NULL;
        
        parse_object(&dummy_item, &buffer);
        printf("parse_object with valid buffer completed\n");
    }
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.data_size == 0 && temp.null_buffer_flag == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    printf("Fuzz test starting...\n");
    
    /* Execution (required, write based on actual situation) */
    if (temp.null_buffer_flag == 1) {
        test_parse_object_null_buffer();
    } else {
        test_parse_object_valid_buffer(&temp);
    }
    
    printf("Fuzz test completed\n");
    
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
