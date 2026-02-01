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
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    wchar_t fmt[256];
    int arg_count;
    long arg_values[10];
    int nl_type_values[10];
    int use_nl_arg;
    int arg_pos;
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

/* Mock union arg definition */
typedef union {
    int i;
    long l;
    long long ll;
    void *p;
    double f;
} arg_union;

/* Mock flags */
#define LPRE 2
#define NL_ARGMAX 9

/* Function declaration for wprintf_core */
static int wprintf_core(FILE *f, const wchar_t *fmt, va_list *ap, arg_union *nl_arg, int *nl_type);

/* Simplified wprintf_core implementation focusing only on line 252 vulnerability */
__attribute__((no_instrument_function))
static int wprintf_core(FILE *f, const wchar_t *fmt, va_list *ap, arg_union *nl_arg, int *nl_type)
{
    (void)f; (void)fmt; (void)ap; // Mark parameters as unused
    
    /* Focus only on the vulnerable code path around line 252 */
    if (nl_arg != NULL && nl_type != NULL) {
        /* Simulate the vulnerable code from line 252 */
        for (int i = 1; i <= NL_ARGMAX; i++) {
            if (nl_type[i] == LPRE) {
                /* This is the vulnerable line 252: *(long *)arg.p = cnt; */
                long *ptr = (long *)nl_arg[i].p;
                if (ptr != NULL) {
                    *ptr = 100; /* Simulate cnt value */
                }
                break;
            }
        }
    }
    
    return 0;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    va_list ap;
    arg_union nl_arg[10];
    int nl_type[10] = {0};
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.fmt[0] == 0 && temp.arg_count == 0)
    {
        return 0;
    }

    /* Parameter initialization */
    for(int i = 0; i < 10; i++) {
        nl_arg[i].i = temp.arg_values[i];
        nl_type[i] = temp.nl_type_values[i];
    }

    /* Execution - focus on line 252 which dereferences arg.p */
    if(temp.use_nl_arg && temp.arg_pos >= 0 && temp.arg_pos < 10) {
        /* Set up the scenario to trigger line 252: LPRE case for 'n' format */
        nl_type[temp.arg_pos] = LPRE;
        /* Test with various pointer values to trigger the vulnerability */
        if (temp.arg_values[temp.arg_pos] == 0) {
            nl_arg[temp.arg_pos].p = NULL;  // Null pointer
        } else if (temp.arg_values[temp.arg_pos] == 1) {
            nl_arg[temp.arg_pos].p = (void*)0xDEADBEEF;  // Invalid pointer
        } else {
            nl_arg[temp.arg_pos].p = (void*)0x12345678;  // Another invalid pointer
        }
        
        /* Call wprintf_core with parameters that will trigger the vulnerable path */
        wprintf_core(NULL, temp.fmt, &ap, nl_arg, nl_type);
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
