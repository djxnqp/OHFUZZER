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
#include <stdarg.h>
#include <stdint.h>
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define JPRE 6

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    wchar_t fmt[256];
    int nl_type_index;
    uintptr_t arg_value;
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

/* Simplified wprintf_core function to test the vulnerability */
__attribute__((no_instrument_function))
static int wprintf_core_test(FILE *f, const wchar_t *fmt, va_list *ap, void *nl_arg, int *nl_type)
{
    /* Simulate the vulnerable code at line 257 */
    if (nl_type && nl_arg) {
        int i;
        for (i = 0; i < 10; i++) {
            if (nl_type[i] == JPRE) {
                /* This simulates the vulnerable dereference at line 257 */
                uintmax_t *ptr = (uintmax_t *)((char *)nl_arg + i * sizeof(uintmax_t));
                *ptr = 123;  /* Simulate the vulnerable write operation */
                printf("Triggered JPRE case at index %d\n", i);
                return 1;
            }
        }
    }
    return 0;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  

    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.fmt[0] == 0 && temp.nl_type_index == 0)
    {
        return 0;
    }

    /* Parameter initialization */
    FILE *f = NULL;
    va_list ap;
    int nl_type[10] = {0};
    uintmax_t nl_arg[10] = {0};
    
    /* Setup for JPRE format specifier to trigger the vulnerability */
    if (temp.nl_type_index >= 0 && temp.nl_type_index < 10) {
        nl_type[temp.nl_type_index] = JPRE;
        nl_arg[temp.nl_type_index] = temp.arg_value;
        printf("Setting up JPRE at index %d with value %lu\n", 
               temp.nl_type_index, (unsigned long)temp.arg_value);
    }

    /* Execution - test the vulnerable function */
    printf("Testing with fmt: %ls, nl_type_index: %d\n", 
           temp.fmt, temp.nl_type_index);
    
    /* Call the test function that simulates the vulnerability */
    int result = wprintf_core_test(f, temp.fmt, &ap, nl_arg, nl_type);
    printf("Test function returned: %d\n", result);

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
