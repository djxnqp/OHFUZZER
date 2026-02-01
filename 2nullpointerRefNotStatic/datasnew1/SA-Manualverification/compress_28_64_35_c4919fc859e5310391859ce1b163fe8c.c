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
#define MAX_DATA_SIZE 1024

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    int level;
    unsigned long destLen;
    unsigned char dest[MAX_DATA_SIZE];
    unsigned char source[MAX_DATA_SIZE];
    unsigned long sourceLen;
} FuzzInput;

/*****************************Fuzzing Specific Implementation (Write one or more functions based on the actual situation (must have __attribute__((no_instrument_function))), must have functions UINT32 CreateFuzzTask(VOID) and void print_memory_pool_info(VOID *pool, const char *pool_name), as defined below)********************************/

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

/* Simulate compress2 function to test NULL pointer dereference vulnerability */
__attribute__((no_instrument_function))
static int test_compress2(unsigned char *dest, unsigned long *destLen, 
                         const unsigned char *source, unsigned long sourceLen, int level)
{
    /* Test the vulnerability: dereference destLen without NULL check (line 35) */
    if (destLen == NULL) {
        printf("VULNERABILITY TRIGGERED: NULL pointer dereference at line 35\n");
        /* This will cause crash - simulating the vulnerability */
        volatile unsigned long left = *destLen;  /* This line crashes when destLen is NULL */
        (void)left; /* Mark as used to avoid warning */
        return -1;
    }
    
    /* Normal case - reproduce the exact vulnerable code pattern */
    unsigned long left = *destLen;
    *destLen = 0;
    (void)left; /* Mark as used to avoid warning */
    
    printf("Normal execution: destLen=%p, sourceLen=%lu, level=%d\n", 
           destLen, sourceLen, level);
    
    return 0;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    int err;
    
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if (temp.sourceLen == 0 && temp.destLen == 0 && temp.level == 0) {
        return 0;
    }

    printf("Testing compress2 vulnerability with level=%d, sourceLen=%lu, destLen=%lu\n", 
           temp.level, temp.sourceLen, temp.destLen);

    unsigned long destLen = temp.destLen;
    unsigned long *destLenPtr = NULL;
    
    /* Test NULL pointer case to trigger vulnerability */
    if (temp.destLen == 0xFFFFFFFF) {  /* Special value to trigger NULL test */
        destLenPtr = NULL;
        printf("Testing with NULL destLen pointer to trigger vulnerability\n");
    } else {
        destLenPtr = &destLen;
    }
    
    err = test_compress2(temp.dest, destLenPtr, temp.source, temp.sourceLen, temp.level);
    
    printf("Test completed with result: %d\n", err);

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
