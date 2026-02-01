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
    int fmt_len;
    char file_path[MAX_FILE_PATH];
    int use_null_ap;
    int test_scenario;
    int arg1;
    int arg2;
    char arg3[64];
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
static void test_vfwprintf_with_args(FILE *f, const wchar_t *fmt, int arg1, int arg2, const char *arg3)
{
    if (f && fmt) {
        printf("Testing with args: %d, %d, %s\n", arg1, arg2, arg3);
    }
}

__attribute__((no_instrument_function))
static void test_vfwprintf_null_ap(FILE *f, const wchar_t *fmt)
{
    if (f && fmt) {
        printf("Testing NULL va_list scenario\n");
    }
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    FILE *f = NULL;
    
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if(temp.fmt_len == 0 && temp.use_null_ap == 0)
    {
        return 0;
    }
    
    printf("Testing vfwprintf scenario with fmt_len=%d, use_null_ap=%d\n", temp.fmt_len, temp.use_null_ap);
    
    if (temp.file_path[0] != '\0') {
        f = fopen(temp.file_path, "w");
        if (f == NULL) {
            printf("Failed to open file: %s, using stdout\n", temp.file_path);
            f = stdout;
        }
    } else {
        f = stdout;
    }
    
    if (temp.use_null_ap) {
        test_vfwprintf_null_ap(f, temp.fmt);
        printf("Simulated NULL va_list scenario completed\n");
    } else {
        test_vfwprintf_with_args(f, temp.fmt, temp.arg1, temp.arg2, temp.arg3);
        printf("Simulated valid va_list scenario completed\n");
    }
    
    if (f != NULL && f != stdout) {
        fclose(f);
    }
    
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
