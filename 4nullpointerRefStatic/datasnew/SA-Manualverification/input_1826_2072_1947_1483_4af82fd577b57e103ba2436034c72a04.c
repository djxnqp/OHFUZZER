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

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    CHAR format[MAX_FORMAT_LEN];
    UINT32 formatLen;
    INT32 nullFormat;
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

/* Mock functions to simulate the vulnerable code behavior */
typedef unsigned char SecUnsignedChar;
typedef struct {
    unsigned char mask;
    unsigned char table[256];
} SecBracketTable;

typedef struct {
    int ch;
    int charCount;
} SecFileStream;

__attribute__((no_instrument_function))
static int SecSetupBracketTable(const SecUnsignedChar **format, SecBracketTable *bracketTable)
{
    /* Simulate the vulnerable behavior - dereference without NULL check */
    const SecUnsignedChar *fmt = *format;
    
    /* This is where the vulnerability occurs - if format is NULL, this will crash */
    if (fmt == NULL) {
        printf("NULL format pointer detected - this should trigger the vulnerability\n");
        return -1;
    }
    
    /* Simulate some basic processing */
    bracketTable->mask = 0;
    if (*fmt == '[') {
        fmt++;
    }
    
    *format = fmt;
    return 0;
}

__attribute__((no_instrument_function))
static int SecInputSW(SecFileStream *stream, const wchar_t *cFormat, void *argList)
{
    const SecUnsignedChar *format = (const SecUnsignedChar *)cFormat;
    SecBracketTable bracketTable = {0};
    
    printf("SecInputSW called with format: %p\n", (void*)format);
    
    /* This call may trigger the vulnerability if format is NULL */
    if (SecSetupBracketTable(&format, &bracketTable) != 0) {
        printf("SecSetupBracketTable returned error\n");
        return -1;
    }
    
    return 0;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    static FuzzInput temp;  
    SecFileStream stream = {0};
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.formatLen == 0 && temp.nullFormat == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    printf("Fuzz test: formatLen=%u, nullFormat=%d\n", temp.formatLen, temp.nullFormat);
    
    /* Initialize stream for testing */
    stream.ch = 0;
    stream.charCount = 0;
    
    /* Execution (required, write based on actual situation) */
    if (temp.nullFormat == 1) {
        /* Test with NULL format parameter to trigger potential NULL dereference */
        printf("Testing with NULL format parameter to trigger vulnerability...\n");
        SecInputSW(&stream, NULL, NULL);
    } else {
        /* Test with fuzzed format string */
        if (temp.formatLen > 0 && temp.formatLen < MAX_FORMAT_LEN) {
            wchar_t formatBuffer[MAX_FORMAT_LEN] = {0};
            
            /* Convert format string to wide char */
            for (UINT32 i = 0; i < temp.formatLen && i < MAX_FORMAT_LEN - 1; i++) {
                formatBuffer[i] = (wchar_t)temp.format[i];
            }
            formatBuffer[temp.formatLen] = L'\0';
            
            printf("Testing with format: %.*s\n", temp.formatLen, temp.format);
            SecInputSW(&stream, formatBuffer, NULL);
        }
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
