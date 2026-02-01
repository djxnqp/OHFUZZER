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
#include <math.h>
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define EPSILON 1e-10

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    double x;
    double *sin_ptr;
    double *cos_ptr;
    uint32_t ptr_type;
    uint32_t is_default;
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
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    double sin_val, cos_val;
    double *sin_ptr = NULL;
    double *cos_ptr = NULL;
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.is_default == 1)
    {
        return 0;
    }
    
    /* Parameter initialization based on ptr_type */
    switch(temp.ptr_type) {
        case 0: /* Valid pointers */
            sin_ptr = &sin_val;
            cos_ptr = &cos_val;
            break;
        case 1: /* NULL sin pointer */
            sin_ptr = NULL;
            cos_ptr = &cos_val;
            break;
        case 2: /* NULL cos pointer */
            sin_ptr = &sin_val;
            cos_ptr = NULL;
            break;
        case 3: /* Both NULL */
            sin_ptr = NULL;
            cos_ptr = NULL;
            break;
        default:
            sin_ptr = &sin_val;
            cos_ptr = &cos_val;
            break;
    }
    
    /* Override with fuzz input if provided */
    if(temp.sin_ptr != NULL) {
        sin_ptr = temp.sin_ptr;
    }
    if(temp.cos_ptr != NULL) {
        cos_ptr = temp.cos_ptr;
    }
    
    /* Execution - specifically targeting line 60 where sin pointer is dereferenced without NULL check */
    printf("Testing sincos with x=%f, sin_ptr=%p, cos_ptr=%p\n", temp.x, sin_ptr, cos_ptr);
    
    /* This will trigger the vulnerability at line 60 when sin_ptr is NULL */
    sincos(temp.x, sin_ptr, cos_ptr);
    
    printf("sincos execution completed\n");
    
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
