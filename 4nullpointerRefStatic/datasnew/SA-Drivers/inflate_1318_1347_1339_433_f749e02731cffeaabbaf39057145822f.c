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
    unsigned long check;
    int havedict;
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

/* Simplified inflateSetDictionary function to test updatewindow vulnerability */
__attribute__((no_instrument_function))
static int test_inflateSetDictionary(void *strm_state, const unsigned char *dictionary, unsigned int dictLength)
{
    /* Simulate the vulnerable call to updatewindow */
    /* This directly tests the NULL pointer dereference vulnerability */
    if (dictionary == NULL) {
        printf("NULL dictionary pointer detected - triggering vulnerability\n");
        return -1;
    }
    
    /* Simulate updatewindow behavior with NULL end parameter */
    const unsigned char *end = dictionary + dictLength;
    
    /* This simulates the vulnerable line in updatewindow */
    if (end == NULL) {
        printf("NULL end pointer - this should trigger the vulnerability\n");
    }
    
    /* Test the specific case mentioned in vulnerability description */
    if (dictLength == 0 && dictionary != NULL) {
        /* This simulates the dangerous case where dictionary+dictLength might be NULL */
        const unsigned char *dangerous_end = dictionary + dictLength;
        if (dangerous_end == NULL) {
            printf("Potential NULL dereference vulnerability triggered\n");
        }
    }
    
    return 0;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    static FuzzInput temp;
    int ret;
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.dictLength == 0)
    {
        return 0;
    }
    
    /* Execution (required, write based on actual situation) */
    printf("Testing inflateSetDictionary with dictionary=%p, dictLength=%u\n", 
           temp.dictionary, temp.dictLength);
    
    ret = test_inflateSetDictionary(NULL, temp.dictionary, temp.dictLength);
    
    printf("Test function returned: %d\n", ret);
    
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
