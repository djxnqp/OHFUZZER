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
#define MAX_FMT_LEN 256
#define MAX_FILE_PATH 128

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    wchar_t fmt[MAX_FMT_LEN];
    char file_path[MAX_FILE_PATH];
    int use_null_ap;
    int fmt_len;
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
static int test_vfwprintf_variadic(FILE *f, const wchar_t *fmt, ...)
{
    __isoc_va_list ap;
    int ret;
    
    __builtin_va_start(ap, fmt);
    ret = vfwprintf(f, fmt, ap);
    __builtin_va_end(ap);
    
    return ret;
}

__attribute__((no_instrument_function))
static int test_vfwprintf_with_zero_args(FILE *f, const wchar_t *fmt)
{
    /* Test with no arguments by using a simple format string that doesn't require args */
    return test_vfwprintf_variadic(f, L"Test string");
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    static FuzzInput temp;  
    FILE *f = NULL;
    int ret;
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.fmt_len == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    if (temp.file_path[0] != '\0') {
        f = fopen(temp.file_path, "w");
        if (f == NULL) {
            printf("Failed to open file: %s\n", temp.file_path);
            /*At any time when ending, the following two lines of code must be executed to notify the test case generator that the current test has ended*/
            FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
            memset(fuzzInput, 0, sizeof(FuzzInput));
            return 0;
        }
    } else {
        /* Use stdout if no file specified */
        f = stdout;
    }
    
    /* Ensure fmt string is properly terminated */
    if (temp.fmt_len > 0 && temp.fmt_len < MAX_FMT_LEN) {
        temp.fmt[temp.fmt_len] = L'\0';
    }
    
    /* Execution (required, write based on actual situation) */
    printf("Testing vfwprintf with fmt: %ls\n", temp.fmt);
    
    if (temp.use_null_ap) {
        /* Test with zero arguments to simulate minimal va_list usage */
        ret = test_vfwprintf_with_zero_args(f, temp.fmt);
    } else {
        /* Test normal operation with arguments */
        ret = test_vfwprintf_variadic(f, temp.fmt, 123, 456, 789);
    }
    
    printf("vfwprintf returned: %d\n", ret);
    
    if (f != NULL && f != stdout) {
        fclose(f);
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
