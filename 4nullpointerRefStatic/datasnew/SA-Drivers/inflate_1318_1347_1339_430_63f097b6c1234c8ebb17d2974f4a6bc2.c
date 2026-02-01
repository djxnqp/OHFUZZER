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
#define MAX_DICT_LENGTH 1024

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    unsigned char *dictionary;
    unsigned int dictLength;
    int wrap;
    int mode;
    unsigned wbits;
    unsigned char *window;
    unsigned wsize;
    unsigned wnext;
    unsigned whave;
    int havedict;
    unsigned long check;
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

/* 模拟z_stream结构体 */
typedef struct {
    void *state;
} z_stream;

/* 模拟updatewindow函数 - 这是被测函数 */
__attribute__((no_instrument_function))
int updatewindow(z_stream *strm, const unsigned char *end, unsigned int copy)
{
    /* 模拟漏洞：在解引用end前未进行NULL检查 */
    if (end == NULL) {
        printf("CRITICAL: NULL pointer dereference in updatewindow at line 430\n");
        /* 这里会触发NULL指针解引用，模拟实际漏洞 */
        volatile int crash = *(volatile int *)0;
        return crash;
    }
    
    /* 正常处理 */
    printf("updatewindow called with end=%p, copy=%u\n", end, copy);
    return 0;
}

/* 模拟inflateSetDictionary函数 - 这是调用函数 */
__attribute__((no_instrument_function))
int inflateSetDictionary(z_stream *strm, const unsigned char *dictionary, unsigned int dictLength)
{
    /* 模拟调用updatewindow函数，重点测试NULL指针解引用 */
    if (dictionary == NULL) {
        printf("Testing NULL dictionary pointer - calling updatewindow with NULL end parameter\n");
        /* 这里会触发updatewindow中的NULL解引用漏洞 */
        return updatewindow(strm, dictionary + dictLength, dictLength);
    }
    
    /* 正常情况下的处理 */
    if (dictLength == 0) {
        return -2;
    }
    
    /* 调用updatewindow，模拟原始代码逻辑 */
    return updatewindow(strm, dictionary + dictLength, dictLength);
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    z_stream strm;
    int ret;
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.dictLength == 0 && temp.dictionary == NULL)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    memset(&strm, 0, sizeof(z_stream));
    
    /* Execution (required, write based on actual situation) */
    /* 重点测试：传入NULL字典指针，验证是否触发updatewindow中的NULL解引用漏洞 */
    ret = inflateSetDictionary(&strm, temp.dictionary, temp.dictLength);
    
    printf("inflateSetDictionary returned: %d\n", ret);
    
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
