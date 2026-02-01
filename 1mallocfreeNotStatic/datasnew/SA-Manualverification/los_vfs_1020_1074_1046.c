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
#include "los_vfs.h"

#define COVERAGE_DATA_BASE 0xE0000
#define MAX_FSNAME_LEN 32
#define MAX_PATH_LEN 64

uint32_t FUZZ_INPUT_SIZE;

typedef struct {
    CHAR fsname[MAX_FSNAME_LEN];
    CHAR path[MAX_PATH_LEN];
    UINT32 fsname_len;
    UINT32 path_len;
    VOID *data;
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
    int ret;
    
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if(temp.fsname_len == 0 && temp.path_len == 0)
    {
        return 0;
    }
    
    CHAR fsname_buf[MAX_FSNAME_LEN] = {0};
    CHAR path_buf[MAX_PATH_LEN] = {0};
    
    if (temp.fsname_len > 0) {
        UINT32 copyLen = (temp.fsname_len < MAX_FSNAME_LEN - 1) ? temp.fsname_len : MAX_FSNAME_LEN - 1;
        memcpy(fsname_buf, temp.fsname, copyLen);
        fsname_buf[copyLen] = '\0';
    }
    
    if (temp.path_len > 0) {
        UINT32 copyLen = (temp.path_len < MAX_PATH_LEN - 1) ? temp.path_len : MAX_PATH_LEN - 1;
        memcpy(path_buf, temp.path, copyLen);
        path_buf[copyLen] = '\0';
        
        if (path_buf[0] != '/') {
            path_buf[0] = '/';
        }
    }
    
    printf("Testing LOS_FsMount with fsname: %s, path: %s\n", fsname_buf, path_buf);
    
    ret = LOS_FsMount(fsname_buf, path_buf, temp.data);
    printf("LOS_FsMount returned: %d\n", ret);
    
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
