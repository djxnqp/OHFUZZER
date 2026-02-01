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
#include "los_memory_pri.h"
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define MAX_POOL_SIZE 0x10000
#define MIN_POOL_SIZE 0x100

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    UINT32 poolSize;
    UINT8 poolData[MAX_POOL_SIZE];
    UINT32 useNullPoolStatus;
    UINT32 corruptPoolMagic;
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
static VOID create_test_pool(FuzzInput *config)
{
    LosMemPoolInfo *poolInfo = (LosMemPoolInfo *)config->poolData;
    
    if (config->poolSize < sizeof(LosMemPoolInfo) + 0x100) {
        config->poolSize = sizeof(LosMemPoolInfo) + 0x100;
    }
    
    poolInfo->pool = config->poolData;
    poolInfo->poolSize = config->poolSize;
    
    if (config->corruptPoolMagic) {
        UINT8 *endAddr = (UINT8 *)poolInfo + poolInfo->poolSize - sizeof(UINT32);
        *((UINT32 *)endAddr) = 0xDEADBEEF;
    }
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if (temp.poolSize == 0 && temp.useNullPoolStatus == 0 && temp.corruptPoolMagic == 0) {
        return 0;
    }
    
    if (temp.poolSize > MAX_POOL_SIZE) {
        temp.poolSize = MAX_POOL_SIZE;
    }
    if (temp.poolSize < MIN_POOL_SIZE) {
        temp.poolSize = MIN_POOL_SIZE;
    }
    
    create_test_pool(&temp);
    
    if (temp.useNullPoolStatus) {
        OsMemInfoPrint(temp.poolData);
    } else {
        LOS_MEM_POOL_STATUS status = {0};
        LOS_MemInfoGet(temp.poolData, &status);
        printf("LOS_MemInfoGet called: used=%u, free=%u\n", 
               status.uwTotalUsedSize, status.uwTotalFreeSize);
    }
    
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
