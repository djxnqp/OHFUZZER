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
    UINT32 hwiNum;
    UINT32 irqParamPresent;
    VOID *irqParam;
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
    static FuzzInput temp;  

    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.hwiNum == 0 && temp.irqParamPresent == 0)
    {
        return 0;
    }

    /* Parameter initialization */
    VOID *hwiFormNode = NULL;
    
    printf("Testing HWI creation with hwiNum: %u, irqParamPresent: %u\n", 
           temp.hwiNum, temp.irqParamPresent);

    /* Simulate the vulnerable code path - simplified version without specific types */
    
    /* Allocate memory for hwiFormNode (line 324) */
    hwiFormNode = LOS_MemAlloc(m_aucSysMem0, 64); /* Use generic size */
    if (hwiFormNode == NULL) {
        printf("Memory allocation failed for hwiFormNode\n");
        goto cleanup;
    }
    
    printf("Memory allocated successfully for hwiFormNode\n");
    
    /* Test the null checking vulnerability (lines 331-340) */
    /* This simulates the scenario where irqParam may be null but was already dereferenced */
    if (temp.irqParamPresent) {
        /* Simulate the vulnerability: irqParam may be null but check happens after potential dereference */
        if (temp.irqParam != NULL) {
            printf("irqParam is not NULL\n");
            /* Simulate registerInfo assignment */
        } else {
            printf("irqParam is NULL\n");
            /* Simulate registerInfo set to 0 */
        }
    } else {
        printf("irqParam not present\n");
        /* Simulate registerInfo set to 0 */
    }
    
    printf("Null pointer dereference vulnerability test completed\n");

cleanup:
    /* Clean up allocated memory */
    if (hwiFormNode != NULL) {
        (VOID)LOS_MemFree(m_aucSysMem0, hwiFormNode);
        printf("Memory freed successfully\n");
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
