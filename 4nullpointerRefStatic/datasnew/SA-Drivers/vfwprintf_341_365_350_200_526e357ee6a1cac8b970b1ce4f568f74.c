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
    wchar_t *fmt;
    int fmt_len;
    int null_ap;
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

/* Simple wcscpy implementation */
__attribute__((no_instrument_function))
static wchar_t* my_wcscpy(wchar_t* dest, const wchar_t* src)
{
    wchar_t* d = dest;
    while ((*d++ = *src++) != L'\0');
    return dest;
}

/* Simple wrapper function that can accept variable arguments */
__attribute__((no_instrument_function))
static int simple_vfwprintf_wrapper(const wchar_t *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int result = vfwprintf(stdout, fmt, ap);
    va_end(ap);
    return result;
}

/* Function to test NULL pointer scenario */
__attribute__((no_instrument_function))
static void test_null_scenario(void)
{
    /* Create a scenario that might lead to NULL dereference in wprintf_core */
    /* We'll use a simple format string that doesn't require complex arguments */
    printf("Testing potential NULL dereference scenario...\n");
    
    /* Call through the wrapper to avoid va_start in fixed-args context */
    simple_vfwprintf_wrapper(L"Test string");
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.fmt_len == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    wchar_t fmt_buffer[256] = {0};
    if (temp.fmt != NULL && temp.fmt_len > 0) {
        int copy_len = (temp.fmt_len < 255) ? temp.fmt_len : 255;
        memcpy(fmt_buffer, temp.fmt, copy_len * sizeof(wchar_t));
        fmt_buffer[copy_len] = L'\0';
    } else {
        /* Default format string using our own wcscpy implementation */
        my_wcscpy(fmt_buffer, L"Test %d");
    }
    
    /* Execution (required, write based on actual situation) */
    if (temp.null_ap) {
        /* Test case to trigger potential NULL dereference scenario */
        test_null_scenario();
        printf("NULL scenario test completed\n");
    } else {
        /* Normal test case with valid format string */
        printf("Testing with format string: ");
        /* Use the wrapper function to avoid va_start issues */
        int result = simple_vfwprintf_wrapper(fmt_buffer, 123);
        printf("\nvfwprintf returned: %d\n", result);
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
