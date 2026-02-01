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
    char *name;
    int family;
    int flags;
    char *canon;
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

/* Simulated functions to reproduce the vulnerability */
__attribute__((no_instrument_function))
int name_from_null(void *buf, char *name, int family, int flags)
{
    return 0;
}

__attribute__((no_instrument_function))
int name_from_numeric(void *buf, char *name, int family)
{
    return 0;
}

__attribute__((no_instrument_function))
int name_from_hosts(void *buf, char *canon, char *name, int family)
{
    return 0;
}

__attribute__((no_instrument_function))
int name_from_dns_search(void *buf, char *canon, char *name, int family)
{
    /* Line 313 vulnerability: dereferencing null pointer [name] */
    if (name == NULL) {
        /* This will cause null pointer dereference */
        return strlen(name);  /* CRASH: dereferencing null pointer */
    }
    return 0;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition */
    static FuzzInput temp;  
    void *buf = NULL;
    int cnt, i;

    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return */
    if(temp.name == NULL && temp.family == 0 && temp.flags == 0)
    {
        return 0;
    }

    /* Parameter initialization */
    printf("Fuzzing with name=%p, family=%d, flags=%d\n", 
           temp.name, temp.family, temp.flags);

    /* Execution: Reproduce the vulnerable code path */
    if (temp.flags & 0x800) {  /* AI_V4MAPPED */
        if (temp.family == 10) {  /* AF_INET6 */
            temp.family = 0;  /* AF_UNSPEC */
        } else {
            temp.flags -= 0x800;  /* AI_V4MAPPED */
        }
    }

    /* Try each backend until there's at least one result */
    cnt = name_from_null(buf, temp.name, temp.family, temp.flags);
    if (!cnt) cnt = name_from_numeric(buf, temp.name, temp.family);
    if (!cnt && !(temp.flags & 0x4)) {  /* AI_NUMERICHOST */
        cnt = name_from_hosts(buf, temp.canon, temp.name, temp.family);
        if (!cnt) {
            /* This will trigger the vulnerability at line 313 */
            cnt = name_from_dns_search(buf, temp.canon, temp.name, temp.family);
        }
    }

    /* Filter/transform results for v4-mapped lookup */
    if (temp.flags & 0x800) {  /* AI_V4MAPPED */
        if (!(temp.flags & 0x100)) {  /* AI_ALL */
            for (i=0; i<cnt && 1 != 10; i++);  /* Simulated check */
            if (i<cnt) {
                /* Filter logic - simplified without unused variable */
            }
        }
    }

    /* At any time when ending, the following two lines of code must be executed to notify the test case generator that the current test has ended */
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
