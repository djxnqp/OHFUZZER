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
#include "los_queue.h"
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define MAX_QUEUE_NAME_LEN 16
#define MAX_BUFFER_SIZE 1024

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    UINT32 queueId;
    VOID *bufferAddr;
    UINT32 bufferSize;
    UINT32 timeout;
    CHAR queueName[MAX_QUEUE_NAME_LEN];
    UINT32 queueLen;
    UINT32 queueSize;
    UINT16 flags;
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

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    UINT32 ret;
    static FuzzInput temp;  
    VOID *testBuffer = NULL;
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.queueId == 0 && temp.bufferSize == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    printf("Fuzz queue write test: QueueID=%u, BufferSize=%u, Timeout=%u\n", 
           temp.queueId, temp.bufferSize, temp.timeout);
    
    /* Create queue if needed */
    if (temp.queueId == 0) {
        ret = LOS_QueueCreate(temp.queueName, temp.queueLen, &temp.queueId, temp.flags, temp.queueSize);
        if (ret != LOS_OK) {
            printf("Create queue failed: 0x%X\n", ret);
            goto CLEANUP;
        }
        printf("Queue created: ID=%u\n", temp.queueId);
    }
    
    /* Prepare buffer */
    if (temp.bufferSize > 0 && temp.bufferSize <= MAX_BUFFER_SIZE) {
        testBuffer = LOS_MemAlloc(m_aucSysMem0, temp.bufferSize);
        if (testBuffer == NULL) {
            printf("Buffer allocation failed for size %u\n", temp.bufferSize);
            ret = LOS_NOK;
            goto CLEANUP;
        }
        
        /* Fill buffer with test data */
        memset(testBuffer, 0xAA, temp.bufferSize);
    }
    
    /* Execution (required, write based on actual situation) */
    /* This is the key test - call LOS_QueueWriteCopy which internally calls OsQueueOperate */
    /* The vulnerability is that bufferSize parameter might be NULL when passed to OsQueueOperate */
    ret = LOS_QueueWriteCopy(temp.queueId, testBuffer, temp.bufferSize, temp.timeout);
    
    printf("LOS_QueueWriteCopy returned: 0x%X\n", ret);

CLEANUP:
    /* Cleanup */
    if (testBuffer != NULL) {
        LOS_MemFree(m_aucSysMem0, testBuffer);
    }
    
    if (temp.queueId != 0) {
        LOS_QueueDelete(temp.queueId);
        printf("Queue deleted: ID=%u\n", temp.queueId);
    }
    
    /*At any time when ending, the following two lines of code must be executed to notify the test case generator that the current test has ended*/
    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    memset(fuzzInput, 0, sizeof(FuzzInput));
    
    return ret;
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
