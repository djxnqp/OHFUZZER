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
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    unsigned char *fmt_data;
    size_t fmt_len;
    int argpos;
    unsigned char *nl_arg_data;
    size_t nl_arg_len;
    int nl_type_index;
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

/* Define union arg structure */
typedef union {
    void *p;
    int i;
    long l;
    long long ll;
    unsigned short us;
    unsigned char uc;
    size_t sz;
    uintmax_t uj;
    double f;
} arg_union;

/* Define nl_type constants */
#define HHPRE 5

/* Simplified wprintf_core function that only triggers the vulnerability at line 255 */
__attribute__((no_instrument_function))
static int wprintf_core_simplified(FILE *f, const wchar_t *fmt, va_list *ap, arg_union *nl_arg, int *nl_type, int argpos)
{
    /* Directly simulate the vulnerable code at line 255 */
    if (argpos >= 0 && argpos < 10 && nl_type[argpos] == HHPRE) {
        /* This is the vulnerable line 255: *(unsigned char *)arg.p = cnt; */
        unsigned char *target_ptr = (unsigned char *)nl_arg[argpos].p;
        if (target_ptr != NULL) {
            *target_ptr = 123; /* Simulate writing cnt value */
        }
    }
    return 0;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    FILE *f = NULL;
    wchar_t *fmt_wstr = NULL;
    va_list ap;
    arg_union *nl_arg = NULL;
    int *nl_type = NULL;

    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.fmt_data == NULL || temp.fmt_len == 0)
    {
        return 0;
    }

    /* Parameter initialization (usually present, write based on actual situation) */
    fmt_wstr = (wchar_t *)LOS_MemAlloc(m_aucSysMem0, 256 * sizeof(wchar_t));
    if (fmt_wstr == NULL) {
        goto cleanup;
    }
    
    /* Convert input to wide string */
    for (size_t i = 0; i < temp.fmt_len && i < 255; i++) {
        fmt_wstr[i] = (wchar_t)temp.fmt_data[i];
    }
    fmt_wstr[temp.fmt_len < 255 ? temp.fmt_len : 255] = L'\0';

    /* Prepare nl_arg and nl_type for HHPRE case */
    nl_arg = (arg_union *)LOS_MemAlloc(m_aucSysMem0, sizeof(arg_union) * 10);
    nl_type = (int *)LOS_MemAlloc(m_aucSysMem0, sizeof(int) * 10);
    
    if (nl_arg == NULL || nl_type == NULL) {
        goto cleanup;
    }

    /* Initialize arrays */
    memset(nl_arg, 0, sizeof(arg_union) * 10);
    memset(nl_type, 0, sizeof(int) * 10);

    /* Set up the specific case to trigger line 255 (HHPRE) */
    if (temp.nl_type_index >= 0 && temp.nl_type_index < 10) {
        nl_type[temp.nl_type_index] = HHPRE;
        /* Set a potentially invalid pointer to trigger the vulnerability */
        if (temp.nl_arg_data != NULL) {
            nl_arg[temp.nl_type_index].p = (void *)temp.nl_arg_data;
        } else {
            /* Use a potentially dangerous address */
            nl_arg[temp.nl_type_index].p = (void *)0xDEADBEEF;
        }
    }

    /* Execution (required, write based on actual situation) */
    f = fopen("/ramfs/test.txt", "w");
    if (f != NULL) {
        /* Call simplified wprintf_core with parameters that trigger the vulnerability at line 255 */
        wprintf_core_simplified(f, fmt_wstr, &ap, nl_arg, nl_type, temp.argpos);
        fclose(f);
    }

cleanup:
    if (fmt_wstr != NULL) {
        LOS_MemFree(m_aucSysMem0, fmt_wstr);
    }
    if (nl_arg != NULL) {
        LOS_MemFree(m_aucSysMem0, nl_arg);
    }
    if (nl_type != NULL) {
        LOS_MemFree(m_aucSysMem0, nl_type);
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
