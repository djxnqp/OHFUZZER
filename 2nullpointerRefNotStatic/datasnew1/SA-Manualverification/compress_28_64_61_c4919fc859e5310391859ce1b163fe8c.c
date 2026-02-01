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
#define MAX_SOURCE_SIZE 1024
#define MAX_DEST_SIZE 2048

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    int level;
    unsigned long sourceLen;
    unsigned char source[MAX_SOURCE_SIZE];
    unsigned long destLen;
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

/* Simulate compress2 function to test NULL pointer dereference vulnerability */
__attribute__((no_instrument_function))
int compress2_simulate(unsigned char *dest, unsigned long *destLen, 
                      const unsigned char *source, unsigned long sourceLen, int level)
{
    /* Simulate the vulnerability: dereference destLen without NULL check */
    unsigned long left;
    
    left = *destLen;  /* This line will crash if destLen is NULL */
    *destLen = 0;
    
    /* Simulate minimal compression logic for testing */
    if (sourceLen > 0 && dest != NULL) {
        *destLen = sourceLen / 2; /* Simple compression ratio */
        if (*destLen > left) {
            *destLen = left;
        }
        return 0; /* Z_OK */
    }
    
    return -1; /* Error */
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    unsigned char dest[MAX_DEST_SIZE];
    unsigned long destLen = MAX_DEST_SIZE;
    
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if (temp.sourceLen == 0 && temp.level == 0) {
        return 0;
    }
    
    if (temp.sourceLen > MAX_SOURCE_SIZE) {
        temp.sourceLen = MAX_SOURCE_SIZE;
    }

    printf("Testing compress2 simulation with level=%d, sourceLen=%lu\n", temp.level, temp.sourceLen);
    
    /* Test case 1: Normal operation */
    int result1 = compress2_simulate(dest, &destLen, temp.source, temp.sourceLen, temp.level);
    printf("Normal test result: %d, compressed size: %lu\n", result1, destLen);
    
    /* Test case 2: Vulnerability test - NULL pointer dereference */
    if (temp.level % 2 == 0) { /* Condition to trigger vulnerability test */
        printf("Testing NULL pointer dereference vulnerability...\n");
        compress2_simulate(dest, NULL, temp.source, temp.sourceLen, temp.level);
        printf("Vulnerability test completed\n");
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
