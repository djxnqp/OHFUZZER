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
#include "shcmd.h"

#define COVERAGE_DATA_BASE 0xE0000
#define MAX_STRING_LEN 256

uint32_t FUZZ_INPUT_SIZE;

typedef struct {
    CHAR string[MAX_STRING_LEN];
    UINT32 stringLen;
    UINT32 cmdKeyLinkNull;
} FuzzInput;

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
    
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if (temp.stringLen == 0 && temp.cmdKeyLinkNull == 0) {
        return 0;
    }
    
    CmdKeyLink *cmdKeyLink = NULL;
    if (temp.cmdKeyLinkNull == 0) {
        cmdKeyLink = (CmdKeyLink *)LOS_MemAlloc(m_aucSysMem0, sizeof(CmdKeyLink));
        if (cmdKeyLink != NULL) {
            LOS_ListInit(&cmdKeyLink->list);
        }
    }
    
    CHAR testString[MAX_STRING_LEN] = {0};
    if (temp.stringLen > 0 && temp.stringLen < MAX_STRING_LEN) {
        memcpy(testString, temp.string, temp.stringLen);
        testString[temp.stringLen] = '\0';
    }
    
    printf("Testing OsShellCmdPush with string: %s, cmdKeyLink: %s\n", 
           testString, cmdKeyLink ? "valid" : "NULL");
    
    OsShellCmdPush(testString, cmdKeyLink);
    
    if (cmdKeyLink != NULL) {
        LOS_MemFree(m_aucSysMem0, cmdKeyLink);
    }
    
    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    memset(fuzzInput, 0, sizeof(FuzzInput));
    return LOS_OK;
}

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
