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
#define MAX_TASK_NAME_LEN  16

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    UINT32 taskId;          
    UINT32 stackSize;       
    UINT16 taskPriority;    
    CHAR taskName[MAX_TASK_NAME_LEN];        
    UINT32 nameLen;        
    UINT32 testCaseType;    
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
static VOID *FuzzTaskEntry(UINT32 arg)
{ 
    printf("FuzzTaskEntry running...\n");
    LOS_TaskDelay(100);
    
    printf("FuzzTaskEntry completed, self-deleting...\n");
    LOS_TaskDelete(LOS_CurTaskIDGet());
    
    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    memset(fuzzInput, 0, sizeof(FuzzInput));
    
    return NULL;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    UINT32 ret;
    TSK_INIT_PARAM_S taskParam = {0};
    static FuzzInput temp;  
    
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if(temp.taskId == 0 && temp.stackSize == 0 && temp.testCaseType == 0)
    {
        return 0;
    }
    
    printf("Testing LOS_TaskCreateOnly with test case type: %u\n", temp.testCaseType);
    
    CHAR taskName[MAX_TASK_NAME_LEN] = "FuzzTask";
    if (temp.nameLen > 0 && temp.nameLen < MAX_TASK_NAME_LEN) {
        memcpy(taskName, temp.taskName, temp.nameLen);
        taskName[temp.nameLen] = '\0';
    }
    
    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)FuzzTaskEntry;
    taskParam.usTaskPrio = (temp.taskPriority > 0) ? temp.taskPriority : 10;
    taskParam.uwStackSize = (temp.stackSize > 0) ? temp.stackSize : 0x1000;
    taskParam.pcName = taskName;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED;
    
    ret = LOS_TaskCreateOnly(&temp.taskId, &taskParam);
    
    printf("LOS_TaskCreateOnly returned: 0x%X\n", ret);
    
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
