/*****************************Header File Area (Generally required, all the following header files are included)***************************************/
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
#include <stdio.h>
#include <stdlib.h>
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define MAX_FORMAT_LEN 256
#define MAX_STRING_LEN 1024

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    CHAR formatString[MAX_FORMAT_LEN];
    UINT32 formatLen;
    CHAR testString[MAX_STRING_LEN];
    UINT32 stringLen;
    INT32 expectedResult;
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
int custom_vasprintf(char **s, const char *fmt, ...)
{
    va_list ap;
    __builtin_va_start(ap, fmt);
    
    va_list ap2;
    va_copy(ap2, ap);
    int l = vsnprintf(0, 0, fmt, ap2);
    va_end(ap2);
    
    if (l<0 || !(*s=malloc(l+1U))) {
        __builtin_va_end(ap);
        return -1;
    }
    
    int result = vsnprintf(*s, l+1U, fmt, ap);
    __builtin_va_end(ap);
    return result;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.formatLen == 0 && temp.stringLen == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    char *result_string = NULL;
    
    /* Ensure null termination */
    if (temp.formatLen < MAX_FORMAT_LEN) {
        temp.formatString[temp.formatLen] = '\0';
    } else {
        temp.formatString[MAX_FORMAT_LEN - 1] = '\0';
    }
    
    if (temp.stringLen < MAX_STRING_LEN) {
        temp.testString[temp.stringLen] = '\0';
    } else {
        temp.testString[MAX_STRING_LEN - 1] = '\0';
    }
    
    /* Execution (required, write based on actual situation) */
    printf("Testing vasprintf with format: %s\n", temp.formatString);
    
    /* Test vasprintf with simple format that doesn't require arguments */
    if (temp.formatLen > 0) {
        int ret_val = custom_vasprintf(&result_string, temp.formatString);
        
        printf("vasprintf returned: %d\n", ret_val);
        
        if (ret_val >= 0 && result_string != NULL) {
            printf("Generated string: %s\n", result_string);
            /* Intentionally NOT freeing the allocated memory to test the memory leak */
            /* free(result_string); - This line is commented out to reproduce the vulnerability */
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
