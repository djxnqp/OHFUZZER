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
#include "los_sortlink_pri.h"
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present


/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    UINT32 sortIndex;
    UINT32 idxRollNum;
    LOS_DL_LIST sortLinkNode;
    BOOL nullListNode;
    BOOL nullListHead;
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
    SortLinkAttribute sortLinkHeader;
    SortLinkList sortList;
    LOS_DL_LIST sortLinkArray[10];
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.idxRollNum == 0 && temp.sortIndex == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    memset(&sortLinkHeader, 0, sizeof(SortLinkAttribute));
    memset(&sortList, 0, sizeof(SortLinkList));
    memset(sortLinkArray, 0, sizeof(sortLinkArray));
    
    sortLinkHeader.sortLink = sortLinkArray;
    sortList.idxRollNum = temp.idxRollNum;
    
    /* Setup sort link node based on fuzz input */
    if (temp.nullListNode) {
        sortList.sortLinkNode.pstPrev = NULL;
        sortList.sortLinkNode.pstNext = NULL;
    } else {
        sortList.sortLinkNode.pstPrev = &sortLinkArray[0];
        sortList.sortLinkNode.pstNext = &sortLinkArray[1];
    }
    
    /* Setup list object based on fuzz input */
    if (temp.nullListHead) {
        sortLinkArray[temp.sortIndex % 10].pstPrev = NULL;
        sortLinkArray[temp.sortIndex % 10].pstNext = NULL;
    } else {
        sortLinkArray[temp.sortIndex % 10].pstPrev = &sortList.sortLinkNode;
        sortLinkArray[temp.sortIndex % 10].pstNext = &sortList.sortLinkNode;
    }
    
    /* Execution (required, write based on actual situation) */
    /* Call OsDeleteSortLink to trigger potential NULL pointer dereference in OsCheckSortLink */
    OsDeleteSortLink(&sortLinkHeader, &sortList);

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
