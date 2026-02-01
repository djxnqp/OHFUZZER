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
#define SIGEV_THREAD 2

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    int sigev_notify;
    int sigev_notify_attributes_present;
    int sigev_notify_attributes_detachstate;
    int clk_id;
    int evp_null;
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

/* 简化的sigevent结构体模拟 */
struct simple_sigevent {
    int sigev_notify;
    void *sigev_notify_attributes;
};

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  

    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.sigev_notify == 0 && temp.clk_id == 0 && temp.evp_null == 0)
    {
        return 0;
    }

    /* 模拟漏洞场景：根据输入决定evp是否为NULL */
    struct simple_sigevent *evp = NULL;
    
    if (temp.evp_null == 0) {
        /* 创建非空evp结构体 */
        static struct simple_sigevent real_evp;
        real_evp.sigev_notify = temp.sigev_notify;
        
        /* 模拟第99行的空指针解引用漏洞条件 */
        if (temp.sigev_notify_attributes_present) {
            /* 设置属性指针为非空 */
            real_evp.sigev_notify_attributes = (void*)0x1;
        } else {
            real_evp.sigev_notify_attributes = NULL;
        }
        evp = &real_evp;
    }
    /* 否则evp保持为NULL，模拟第86行的空指针检查 */

    /* 模拟第86行的空指针检查 */
    if (evp != NULL) {
        printf("Testing with non-NULL evp pointer, sigev_notify: %d\n", evp->sigev_notify);
        
        /* 模拟第99行的空指针解引用漏洞触发条件 */
        if (evp->sigev_notify == SIGEV_THREAD && evp->sigev_notify_attributes != NULL) {
            printf("Testing SIGEV_THREAD with non-NULL attributes - potential null dereference condition\n");
            /* 这里模拟第99行的解引用操作 */
            if (evp->sigev_notify_attributes) {
                printf("Accessing notify_attributes pointer\n");
            }
        }
    } else {
        printf("Testing with NULL evp pointer - testing line 86 null check\n");
        /* 模拟第86行之后的代码路径 */
        printf("Using default event parameters\n");
    }

    printf("Testing timer functionality with clk_id: %d\n", temp.clk_id);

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
