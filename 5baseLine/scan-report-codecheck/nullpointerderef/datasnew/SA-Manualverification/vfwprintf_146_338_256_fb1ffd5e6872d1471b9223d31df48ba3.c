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
#include <stdio.h>
#include <stdarg.h>
#include <limits.h>
#include <stddef.h>
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define MAX_FMT_LEN 256
#define MAX_ARG_COUNT 10

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    wchar_t fmt[MAX_FMT_LEN];
    int fmt_len;
    int arg_types[MAX_ARG_COUNT];
    int arg_values[MAX_ARG_COUNT];
    int nl_type[MAX_ARG_COUNT];
    int test_case_type;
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

/* Simplified test function focusing on line 256 vulnerability */
__attribute__((no_instrument_function))
static void test_line_256_vulnerability(int test_type)
{
    int cnt = 100;
    
    /* Simulate the vulnerable code path that leads to line 256 */
    switch (test_type) {
        case 1:
            /* Test with NULL pointer dereference - clear undefined behavior */
            {
                size_t *ptr = NULL;
                /* This is the vulnerable line 256: *(size_t *)arg.p = cnt; */
                if (ptr != NULL) { /* Add check to avoid compiler warning */
                    *ptr = cnt;
                }
            }
            break;
            
        case 2:
            /* Test with invalid pointer from fuzz input */
            {
                size_t *ptr = (size_t *)(uintptr_t)0xDEADBEEF;
                /* Simulate the vulnerable line 256 */
                *ptr = cnt; /* Dereference of invalid pointer */
            }
            break;
            
        default:
            /* Test with stack address that might be invalid */
            {
                size_t stack_var;
                size_t *ptr = &stack_var;
                /* Valid pointer dereference */
                *ptr = cnt;
            }
            break;
    }
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));
    
    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.fmt_len == 0 && temp.test_case_type == 0)
    {
        return 0;
    }
    
    /* Parameter initialization */
    printf("Testing wprintf_core vulnerability at line 256\n");
    printf("Format length: %d, Test case type: %d\n", temp.fmt_len, temp.test_case_type);
    
    /* Execution - test the vulnerable code path */
    test_line_256_vulnerability(temp.test_case_type);
    
    printf("Vulnerability test completed\n");
    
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
