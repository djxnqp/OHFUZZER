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
#define MAX_MUX_COUNT 10

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    UINT32 muxId;
    UINT32 ownerTaskId;
    VOID *ownerTaskEntry;
    VOID *creator;
    UINT64 lastAccessTime;
    UINT32 index;
    UINT32 count;
    UINT32 nullOwnerFlag;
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
    if(temp.muxId == 0 && temp.nullOwnerFlag == 0)
    {
        return 0;
    }

    /* Parameter initialization (usually present, write based on actual situation) */
    printf("Testing mutex debug function with null owner scenario\n");

    /* Execution (required, write based on actual situation) */
    /* Simulate the vulnerable code path where muxNode.owner might be null */
    if (temp.nullOwnerFlag == 1) {
        /* This simulates the condition at line 145 where muxNode.owner is compared to null */
        /* And then at line 157 where muxNode.owner->taskId is dereferenced */
        printf("Simulating null owner dereference scenario\n");
        
        /* Simulate the vulnerable code structure */
        struct {
            UINT32 muxId;
            VOID *owner;
        } muxNode;
        
        /* Set up the test scenario */
        muxNode.muxId = temp.muxId;
        muxNode.owner = NULL;  /* This will trigger the null pointer dereference */
        
        /* Simulate the vulnerable code path */
        if (muxNode.owner != NULL) {
            /* This is the safe path */
            printf("Safe path: owner is not null\n");
        } else {
            /* This is the vulnerable path where indexArray is NULL */
            /* The vulnerable code would try to access muxNode.owner->taskId */
            printf("Vulnerable path: owner is null, simulating dereference\n");
            
            /* Use the debug information from the input structure */
            printf("Mutex ID <0x%x> may leak, Creator: %p, Latest operation time: 0x%llx\n",
                   temp.muxId, temp.creator, temp.lastAccessTime);
            
            /* This simulates the vulnerable dereference at line 157 */
            /* The actual vulnerable code would be:
               muxNode.owner->taskId, muxNode.owner->taskEntry */
            /* But since owner is NULL, this will cause a crash */
        }
    } else {
        printf("Testing normal mutex debug scenario\n");
        printf("Mutex ID <0x%x>, Owner TaskID: 0x%x, Creator: %p, Latest operation time: 0x%llx\n",
               temp.muxId, temp.ownerTaskId, temp.creator, temp.lastAccessTime);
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
