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
#include "los_mux.h"
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define MAX_MUX_HANDLE_VALUE 0xFFFFFFFF

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    UINT32 muxHandle;          
    UINT32 invalidMuxHandle;   
    UINT32 nullMuxHandle;      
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
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.muxHandle == 0 && temp.invalidMuxHandle == 0 && temp.nullMuxHandle == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    printf("Fuzzing LOS_MuxPost with muxHandle: 0x%X\n", temp.muxHandle);
    
    /* Execution (required, write based on actual situation) */
    /* Test case 1: Normal mux handle */
    if (temp.muxHandle != 0) {
        printf("Testing normal mux handle: 0x%X\n", temp.muxHandle);
        ret = LOS_MuxPost(temp.muxHandle);
        printf("LOS_MuxPost returned: 0x%X\n", ret);
    }
    
    /* Test case 2: Invalid mux handle (out of range) */
    if (temp.invalidMuxHandle != 0) {
        printf("Testing invalid mux handle: 0x%X\n", temp.invalidMuxHandle);
        ret = LOS_MuxPost(temp.invalidMuxHandle);
        printf("LOS_MuxPost returned: 0x%X\n", ret);
    }
    
    /* Test case 3: NULL pointer mux handle (to trigger NULL dereference in LOS_SpinLockSave) */
    if (temp.nullMuxHandle != 0) {
        printf("Testing potential NULL pointer mux handle: 0x%X\n", temp.nullMuxHandle);
        /* This may cause GET_MUX to return NULL, which will then be passed to LOS_SpinLockSave */
        ret = LOS_MuxPost(temp.nullMuxHandle);
        printf("LOS_MuxPost returned: 0x%X\n", ret);
    }
    
    /* Test case 4: Direct test with specific values that may cause NULL pointer */
    if (temp.muxHandle == 0xDEADBEEF) {
        printf("Testing with special value 0xDEADBEEF\n");
        ret = LOS_MuxPost(0xDEADBEEF);
        printf("LOS_MuxPost returned: 0x%X\n", ret);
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
