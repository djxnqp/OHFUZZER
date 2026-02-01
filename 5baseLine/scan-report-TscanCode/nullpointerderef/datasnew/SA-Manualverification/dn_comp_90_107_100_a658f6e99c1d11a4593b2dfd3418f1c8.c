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
#define MAX_DST_SIZE 1024
#define MAX_PTR_DEPTH 10

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    UINT8 dst[MAX_DST_SIZE];
    UINT32 dst_size;
    UINT32 bestlen;
    UINT32 bestoff;
    UINT32 i;
    VOID *lastdnptr;
    VOID *dnptrs;
    VOID *p;
    UINT8 p_null_flag;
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
    if(temp.dst_size == 0 && temp.i == 0)
    {
        return 0;
    }

    /* Parameter initialization (usually present, write based on actual situation) */
    UINT8 *dst = temp.dst;
    UINT32 i = temp.i;
    UINT32 bestlen = temp.bestlen;
    UINT32 bestoff = temp.bestoff;
    VOID *lastdnptr = temp.lastdnptr;
    VOID *dnptrs = temp.dnptrs;
    VOID **p_ptr = (VOID **)&temp.p;

    /* add tail */
    if (bestlen) {
        dst[i++] = 0xc0 | bestoff>>8;
        dst[i++] = bestoff;
    } else {
        dst[i++] = 0;
    }

    /* save dst pointer */
    if (i>2 && lastdnptr && dnptrs && *((VOID **)dnptrs)) {
        /* 模拟第100行的空指针解引用漏洞 */
        if (temp.p_null_flag) {
            *p_ptr = NULL;  /* 强制设置p为NULL */
        }
        
        /* 第100行：while (*p) p++; 可能解引用空指针 */
        while (*p_ptr) {
            p_ptr = (VOID **)((UINT8 *)p_ptr + 1);
        }
        
        if (p_ptr + 1 < (VOID **)lastdnptr) {
            *p_ptr++ = dst;
            *p_ptr = 0;
        }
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
