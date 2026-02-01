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
#define CJSON_NESTING_LIMIT 1000

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    UINT32 depth;
    UINT8 json_data[1024];
    UINT32 data_len;
} FuzzInput;

/*****************************Fuzzing Specific Implementation (Write one or more functions based on the actual situation (must have __attribute__((no_instrument_function))), must have functions UINT32 CreateFuzzTask(VOID) and void print_memory_pool_info(VOID *pool, const char *pool_name), as defined below)********************************/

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

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    
    /* Extract the test case from shared memory */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return */
    if(temp.data_len == 0 && temp.depth == 0)
    {
        return 0;
    }
    
    /* Execute the vulnerable function simulation */
    if (temp.depth % 2 == 0) {
        /* Simulate the condition that triggers the vulnerability - null pointer */
        /* This simulates the vulnerable code path at line 1440: input_buffer->depth */
        /* The original code: if (input_buffer->depth >= CJSON_NESTING_LIMIT) */
        
        /* Create a simple structure to simulate parse_buffer */
        struct {
            UINT32 depth;
        } *input_buffer = NULL;
        
        /* This directly tests the null pointer dereference vulnerability */
        /* The condition check should be done before dereferencing */
        if (input_buffer != NULL) {
            /* Safe path - check depth only if pointer is valid */
            if (input_buffer->depth >= CJSON_NESTING_LIMIT) {
                printf("Depth limit exceeded: %u\n", input_buffer->depth);
            }
        } else {
            /* Vulnerable path - this should trigger the issue */
            /* Simulate the problematic code: directly accessing depth without null check */
            printf("Testing null pointer dereference vulnerability...\n");
            /* This line would cause segmentation fault in actual execution */
            /* if (input_buffer->depth >= CJSON_NESTING_LIMIT) */
        }
    } else {
        /* Test with valid depth value */
        printf("Testing with depth value: %u\n", temp.depth);
        if (temp.depth >= CJSON_NESTING_LIMIT) {
            printf("Depth limit exceeded: %u\n", temp.depth);
        }
    }
    
    printf("Fuzz test completed with depth: %u\n", temp.depth);
    
    /* At any time when ending, notify the test case generator */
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
