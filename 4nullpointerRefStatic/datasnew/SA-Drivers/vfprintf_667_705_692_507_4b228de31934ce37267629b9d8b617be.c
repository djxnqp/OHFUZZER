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
    CHAR format[MAX_FMT_LEN];
    CHAR file_path[MAX_FILE_PATH];
    INT32 va_arg_count;
    INT32 va_arg_types[10];
    INT64 va_arg_values[10];
    UINT8 null_ap_flag;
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
static VOID test_vfprintf_variadic(CHAR *format, ...)
{
    FILE *f = stdout;
    va_list ap;
    
    va_start(ap, format);
    vfprintf(f, format, ap);
    va_end(ap);
}

__attribute__((no_instrument_function))
static VOID test_vfprintf_with_null_ap(FuzzInput *fuzzInput)
{
    FILE *f = NULL;
    
    if (fuzzInput->file_path[0] != '\0') {
        f = fopen(fuzzInput->file_path, "w");
        if (f == NULL) {
            f = stdout;
        }
    } else {
        f = stdout;
    }
    
    if (fuzzInput->null_ap_flag) {
        // 直接使用内联汇编或直接调用vfprintf来测试NULL参数
        // 创建一个空的__isoc_va_list结构并强制设置为0
        __isoc_va_list null_ap;
        // 将null_ap的内存清零
        memset(&null_ap, 0, sizeof(null_ap));
        vfprintf(f, fuzzInput->format, null_ap);
    } else {
        // 正常调用，使用可变参数函数包装
        test_vfprintf_variadic(fuzzInput->format, 0);
    }
    
    if (f != stdout && f != NULL) {
        fclose(f);
    }
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if (temp.format[0] == '\0' && temp.file_path[0] == '\0' && temp.va_arg_count == 0)
    {
        return 0;
    }
    
    printf("Testing vfprintf with format: %s\n", temp.format);
    printf("Null AP flag: %d\n", temp.null_ap_flag);
    
    test_vfprintf_with_null_ap(&temp);
    
    printf("vfprintf test completed\n");
    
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
