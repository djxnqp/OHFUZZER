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
#include "los_membox.h"
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define MEMBOX_SIZE 1024
#define MEMBOX_BLOCK_SIZE 32
#define MEMBOX_BLOCK_COUNT 10

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    VOID *pool;
    VOID *box;
    UINT32 poolType;
    UINT32 boxType;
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
    static FuzzInput temp;  
    UINT32 ret;
    VOID *testPool = NULL;
    VOID *allocatedBox = NULL;
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.pool == NULL && temp.box == NULL && temp.poolType == 0 && temp.boxType == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    printf("Fuzzing LOS_MemboxFree with pool type: %u, box type: %u\n", temp.poolType, temp.boxType);
    
    /* Create a valid memory pool for testing */
    testPool = LOS_MemAlloc(m_aucSysMem0, MEMBOX_SIZE);
    if (testPool != NULL) {
        ret = LOS_MemboxInit(testPool, MEMBOX_SIZE, MEMBOX_BLOCK_SIZE);
        if (ret == LOS_OK) {
            allocatedBox = LOS_MemboxAlloc(testPool);
        }
    }
    
    /* Execution (required, write based on actual situation) */
    /* Test different combinations of pool and box parameters to trigger the NULL check vulnerability */
    if (temp.poolType == 0) {
        /* Use NULL pool to trigger vulnerability */
        printf("Testing with NULL pool...\n");
        ret = LOS_MemboxFree(NULL, temp.boxType == 1 ? allocatedBox : NULL);
        printf("LOS_MemboxFree(NULL, ...) returned: 0x%X\n", ret);
    } else if (temp.poolType == 1) {
        /* Use invalid pool pointer */
        printf("Testing with invalid pool pointer...\n");
        ret = LOS_MemboxFree((VOID *)0xDEADBEEF, temp.boxType == 1 ? allocatedBox : NULL);
        printf("LOS_MemboxFree(invalid, ...) returned: 0x%X\n", ret);
    } else if (temp.poolType == 2 && testPool != NULL) {
        /* Use valid pool but potentially NULL box */
        printf("Testing with valid pool...\n");
        if (temp.boxType == 0) {
            ret = LOS_MemboxFree(testPool, NULL);
            printf("LOS_MemboxFree(valid, NULL) returned: 0x%X\n", ret);
        } else if (temp.boxType == 1 && allocatedBox != NULL) {
            ret = LOS_MemboxFree(testPool, allocatedBox);
            printf("LOS_MemboxFree(valid, valid) returned: 0x%X\n", ret);
        } else if (temp.boxType == 2) {
            ret = LOS_MemboxFree(testPool, (VOID *)0xDEADBEEF);
            printf("LOS_MemboxFree(valid, invalid) returned: 0x%X\n", ret);
        }
    }
    
    /* Cleanup */
    if (testPool != NULL) {
        LOS_MemFree(m_aucSysMem0, testPool);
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
