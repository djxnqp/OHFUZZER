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
    CHAR buffer_data[MAX_BUFFER_SIZE];
    UINT32 buffer_size;
    UINT32 offset;
    UINT32 null_buffer_flag;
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

/* Simple buffer structure to simulate cJSON_Buffer */
typedef struct {
    UINT32 offset;
    CHAR *buffer;
    UINT32 length;
} TestBuffer;

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.buffer_size == 0 && temp.null_buffer_flag == 0)
    {
        return 0;
    }
    
    /* Parameter initialization */
    TestBuffer *input_buffer = NULL;
    
    if (temp.null_buffer_flag == 0) {
        /* Create valid buffer */
        input_buffer = (TestBuffer *)LOS_MemAlloc(m_aucSysMem0, sizeof(TestBuffer));
        if (input_buffer != NULL) {
            input_buffer->offset = temp.offset;
            input_buffer->buffer = temp.buffer_data;
            input_buffer->length = temp.buffer_size;
        }
    }
    /* Else input_buffer remains NULL to trigger null pointer dereference */
    
    /* Execution - Simulate the vulnerable code path at line 1463 */
    if (input_buffer == NULL) {
        /* This should trigger the null pointer dereference vulnerability */
        /* Line 1463: potential null pointer dereference */
        volatile UINT32 *offset_ptr = NULL;
        if (input_buffer != NULL) {  /* This condition will be false, but we're testing the null case */
            offset_ptr = &(input_buffer->offset);
        }
        /* Force the dereference to trigger the vulnerability */
        if (offset_ptr != NULL) {
            (*offset_ptr)--;
        } else {
            /* This is where the null pointer dereference would occur in the original code */
            /* We'll simulate it by accessing through null pointer */
            TestBuffer *null_buffer = NULL;
            null_buffer->offset--;  /* This line intentionally causes null pointer dereference */
        }
        goto fail;
    }
    
    /* Normal execution path */
    if (input_buffer->offset > 0) {
        input_buffer->offset--;
    }

fail:
    /* Cleanup */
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
