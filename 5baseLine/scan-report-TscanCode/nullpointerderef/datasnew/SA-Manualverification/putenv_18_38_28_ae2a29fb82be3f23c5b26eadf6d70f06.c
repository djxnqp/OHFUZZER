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
    char *environ_data;
    size_t environ_size;
    char *oldenv_data;
    size_t oldenv_size;
    char *s_data;
    size_t s_size;
    int i_value;
    int r_value;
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
    extern char **__environ;
    char **oldenv = NULL;
    char **newenv = NULL;
    char *s = NULL;
    int i = 0;
    int r = 0;

    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.environ_data == NULL && temp.oldenv_data == NULL && temp.s_data == NULL)
    {
        return 0;
    }

    /* Parameter initialization (usually present, write based on actual situation) */
    if (temp.environ_data != NULL) {
        __environ = (char **)temp.environ_data;
    } else {
        __environ = NULL;  // 设置__environ为NULL以触发漏洞
    }
    
    if (temp.oldenv_data != NULL) {
        oldenv = (char **)temp.oldenv_data;
    }
    
    if (temp.s_data != NULL) {
        s = temp.s_data;
    }
    
    i = temp.i_value;
    r = temp.r_value;

    /* Execution (required, write based on actual situation) */
    // 模拟漏洞代码中的第28行：memcpy(newenv, __environ, sizeof *newenv * i);
    // 当__environ为NULL时，这里会解引用空指针
    if (__environ == oldenv) {
        newenv = realloc(oldenv, sizeof(*newenv) * (i+2));
        if (!newenv) goto oom;
    } else {
        newenv = malloc(sizeof(*newenv) * (i+2));
        if (!newenv) goto oom;
        if (i) {
            // 第28行：当__environ为NULL时，这里会解引用空指针
            memcpy(newenv, __environ, sizeof(*newenv) * i);
        }
        free(oldenv);
    }
    
    if (newenv) {
        newenv[i] = s;
        newenv[i+1] = 0;
        __environ = oldenv = newenv;
        if (r) {
            // 模拟__env_rm_add函数调用
        }
    }

oom:
    if (r) {
        free((void *)r);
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
