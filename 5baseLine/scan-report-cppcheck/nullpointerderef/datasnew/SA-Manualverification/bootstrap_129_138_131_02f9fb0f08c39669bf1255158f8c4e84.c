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
    UINT8 sessionH_null;           // 控制serverP->sessionH是否为NULL
    UINT8 block1Data_null;         // 控制serverP->block1Data是否为NULL
    UINT8 serverP_null;            // 控制serverP是否为NULL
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

// 模拟lwm2m_server_t结构体
typedef struct {
    VOID *sessionH;
    VOID *block1Data;
} lwm2m_server_t;

// 模拟相关函数
__attribute__((no_instrument_function))
void lwm2m_close_connection(VOID *sessionH, VOID *userData)
{
    // 模拟关闭连接操作
    printf("Closing connection: sessionH=%p\n", sessionH);
}

__attribute__((no_instrument_function))
void free_block1_buffer(VOID *block1Data)
{
    // 模拟释放缓冲区操作
    printf("Freeing block1 buffer: block1Data=%p\n", block1Data);
}

// 被测试函数
__attribute__((no_instrument_function))
static void prv_resetBootstrapServer(lwm2m_server_t *serverP, void *userData)
{
    if (serverP->sessionH != NULL) //131
    {
        lwm2m_close_connection(serverP->sessionH, userData);
        serverP->sessionH = NULL;
    }
    free_block1_buffer(serverP->block1Data);
    serverP->block1Data = NULL;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.sessionH_null == 0 && temp.block1Data_null == 0 && temp.serverP_null == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    lwm2m_server_t server;
    lwm2m_server_t *serverP = NULL;
    VOID *userData = NULL;
    
    // 根据模糊测试输入设置serverP
    if (temp.serverP_null == 0) {
        serverP = &server;
        // 设置sessionH
        if (temp.sessionH_null == 0) {
            server.sessionH = (VOID *)0x12345678; // 非NULL值
        } else {
            server.sessionH = NULL;
        }
        // 设置block1Data
        if (temp.block1Data_null == 0) {
            server.block1Data = (VOID *)0x87654321; // 非NULL值
        } else {
            server.block1Data = NULL;
        }
    } else {
        serverP = NULL; // 测试serverP为NULL的情况
    }
    
    /* Execution (required, write based on actual situation) */
    printf("Testing prv_resetBootstrapServer: serverP=%p\n", serverP);
    
    if (serverP != NULL) {
        printf("Before: sessionH=%p, block1Data=%p\n", serverP->sessionH, serverP->block1Data);
    }
    
    // 调用被测试函数，重点关注第131行的空指针解引用
    prv_resetBootstrapServer(serverP, userData);
    
    if (serverP != NULL) {
        printf("After: sessionH=%p, block1Data=%p\n", serverP->sessionH, serverP->block1Data);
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
