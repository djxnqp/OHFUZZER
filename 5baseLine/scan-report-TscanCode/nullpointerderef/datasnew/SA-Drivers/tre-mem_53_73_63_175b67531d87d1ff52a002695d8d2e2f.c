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
#define MEM_POOL_SIZE 1024

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    int provided;
    void *provided_block;
    size_t block_size;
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

/* Memory allocator structure definition */
typedef struct tre_mem_t {
    void *blocks;
} *tre_mem_t;

/* Function prototypes */
tre_mem_t tre_mem_new_impl(int provided, void *provided_block);
void *xcalloc(size_t nmemb, size_t size);

/* Mock implementation of xcalloc */
__attribute__((no_instrument_function))
void *xcalloc(size_t nmemb, size_t size)
{
    void *ptr = LOS_MemAlloc(m_aucSysMem0, nmemb * size);
    if (ptr != NULL) {
        memset(ptr, 0, nmemb * size);
    }
    return ptr;
}

/* Target function to test */
__attribute__((no_instrument_function))
tre_mem_t tre_mem_new_impl(int provided, void *provided_block)
{
    tre_mem_t mem;
    if (provided)
    {
        mem = provided_block;
        memset(mem, 0, sizeof(*mem));
    }
    else
        mem = xcalloc(1, sizeof(*mem));
    if (mem == NULL)
        return NULL;
    return mem;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    tre_mem_t result = NULL;

    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.provided == 0 && temp.provided_block == NULL && temp.block_size == 0)
    {
        return 0;
    }

    /* Parameter initialization */
    void *test_block = NULL;
    if (temp.provided) {
        if (temp.block_size > 0 && temp.block_size <= MEM_POOL_SIZE) {
            test_block = LOS_MemAlloc(m_aucSysMem0, temp.block_size);
            if (test_block != NULL) {
                /* Initialize with specific pattern to test memset behavior */
                memset(test_block, 0xAA, temp.block_size);
            }
        }
    }

    /* Execution - test the target function */
    printf("Testing tre_mem_new_impl: provided=%d, block=%p, size=%zu\n", 
           temp.provided, test_block, temp.block_size);
    
    result = tre_mem_new_impl(temp.provided, test_block);
    
    if (result != NULL) {
        printf("Memory allocator created successfully at %p\n", result);
        /* Clean up */
        if (!temp.provided) {
            LOS_MemFree(m_aucSysMem0, result);
        } else if (test_block != NULL) {
            LOS_MemFree(m_aucSysMem0, test_block);
        }
    } else {
        printf("Memory allocator creation failed\n");
        if (test_block != NULL) {
            LOS_MemFree(m_aucSysMem0, test_block);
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
