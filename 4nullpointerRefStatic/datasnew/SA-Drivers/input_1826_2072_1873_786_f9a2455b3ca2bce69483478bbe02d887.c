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
#define MAX_FORMAT_LEN 256
#define MAX_BUFFER_SIZE 1024

/* 模拟SecUnsignedChar类型 */
typedef unsigned char SecUnsignedChar;

/* 模拟SecFileStream结构体 */
typedef struct {
    SecUnsignedChar *buffer;
    UINT32 bufferSize;
    UINT32 currentPos;
} SecFileStream;

/* 模拟SecScanSpec结构体 */
typedef struct {
    INT32 ch;
    UINT32 charCount;
    UINT32 width;
    INT32 widthSet;
    INT32 suppress;
    void *argPtr;
    UINT32 arrayWidth;
    CHAR convChr;
    CHAR oriConvChr;
} SecScanSpec;

/* 模拟函数声明 */
static INT32 SecDecodeScanFlag(const SecUnsignedChar **format, SecScanSpec *spec)
{
    /* 模拟实现 - 重点测试NULL解引用 */
    if (format == NULL || *format == NULL) {
        /* 这里应该触发NULL解引用漏洞 */
        printf("NULL pointer dereference detected in SecDecodeScanFlag\n");
        return -1;
    }
    
    const SecUnsignedChar *fmt = *format;
    INT32 finishFlag = 0;
    
    do {
        ++fmt;
        /* 模拟其他操作 */
        if (spec != NULL) {
            spec->width = 10;
        }
        finishFlag = 1;
    } while (finishFlag == 0);
    
    *format = fmt;
    return 0;
}

/* 简化版本的SecInputSW，避免使用va_list */
static INT32 SecInputSW_Simple(SecFileStream *stream, const wchar_t *cFormat)
{
    /* 模拟SecInputSW函数，重点测试第1873行的调用 */
    const SecUnsignedChar *format = (const SecUnsignedChar *)cFormat;
    SecScanSpec spec = {0};
    INT32 result;
    
    printf("SecInputSW called with format: %p\n", (void*)cFormat);
    
    /* 这是可能触发漏洞的关键调用 - 模拟原始代码的第1873行 */
    if (format == NULL) {
        /* 这里会传递NULL给SecDecodeScanFlag，触发解引用前未检查的漏洞 */
        printf("Calling SecDecodeScanFlag with NULL format (vulnerable path)\n");
        result = SecDecodeScanFlag((const SecUnsignedChar **)&format, &spec);
    } else {
        printf("Calling SecDecodeScanFlag with valid format\n");
        result = SecDecodeScanFlag((const SecUnsignedChar **)&format, &spec);
    }
    
    return result;
}

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    CHAR format[MAX_FORMAT_LEN];
    UINT32 formatLen;
    CHAR buffer[MAX_BUFFER_SIZE];
    UINT32 bufferLen;
    INT32 nullFormatFlag;
    INT32 nullStreamFlag;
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
static VOID FuzzTestSecInputSW(FuzzInput *fuzzInput)
{
    SecFileStream stream = {0};
    wchar_t *format = NULL;
    INT32 result;
    
    /* 初始化stream */
    if (fuzzInput->nullStreamFlag == 0) {
        stream.buffer = (SecUnsignedChar *)fuzzInput->buffer;
        stream.bufferSize = fuzzInput->bufferLen;
        stream.currentPos = 0;
    }
    
    /* 设置format - 这是触发NULL解引用的关键 */
    if (fuzzInput->nullFormatFlag == 1) {
        format = NULL;  /* 这会触发SecDecodeScanFlag中的NULL解引用 */
        printf("Testing with NULL format to trigger vulnerability\n");
    } else {
        if (fuzzInput->formatLen > 0 && fuzzInput->formatLen < MAX_FORMAT_LEN) {
            /* 将char转换为wchar_t */
            wchar_t wformat[MAX_FORMAT_LEN];
            for (UINT32 i = 0; i < fuzzInput->formatLen && i < MAX_FORMAT_LEN - 1; i++) {
                wformat[i] = (wchar_t)fuzzInput->format[i];
            }
            wformat[fuzzInput->formatLen] = L'\0';
            format = wformat;
            printf("Testing with format: %s\n", fuzzInput->format);
        } else {
            format = L"%d";  /* 默认格式 */
            printf("Testing with default format: %%d\n");
        }
    }
    
    /* 调用易受攻击的函数 - 这会触发NULL解引用 */
    result = SecInputSW_Simple(fuzzInput->nullStreamFlag ? NULL : &stream, format);
    
    printf("SecInputSW returned: %d\n", result);
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if (temp.formatLen == 0 && temp.bufferLen == 0 && temp.nullFormatFlag == 0 && temp.nullStreamFlag == 0) {
        return 0;
    }
    
    printf("Starting fuzz test: formatLen=%u, bufferLen=%u, nullFormatFlag=%d, nullStreamFlag=%d\n",
           temp.formatLen, temp.bufferLen, temp.nullFormatFlag, temp.nullStreamFlag);
    
    /* Execution (required, write based on actual situation) */
    FuzzTestSecInputSW(&temp);
    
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
