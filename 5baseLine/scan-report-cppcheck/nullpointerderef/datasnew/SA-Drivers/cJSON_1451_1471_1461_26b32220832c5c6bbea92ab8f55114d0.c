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

#define COVERAGE_DATA_BASE 0xE0000

uint32_t FUZZ_INPUT_SIZE;

typedef struct {
    int offset;
    char *buffer;
    size_t buffer_size;
} input_buffer_t;

typedef struct {
    input_buffer_t *input_buffer;
    int null_buffer_flag;
} FuzzInput;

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
int cannot_access_at_index(input_buffer_t *input_buffer, int index)
{
    if (input_buffer == NULL) {
        return 1;
    }
    if (input_buffer->buffer == NULL) {
        return 1;
    }
    if (input_buffer->offset + index < 0) {
        return 1;
    }
    if ((size_t)(input_buffer->offset + index) >= input_buffer->buffer_size) {
        return 1;
    }
    return 0;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if (temp.input_buffer == NULL && temp.null_buffer_flag == 0)
    {
        return 0;
    }
    
    input_buffer_t *input_buffer = temp.input_buffer;
    
    if (temp.null_buffer_flag == 1) {
        input_buffer = NULL;
    }
    
    if (cannot_access_at_index(input_buffer, 0)) {
        if (input_buffer != NULL) {
            input_buffer->offset--;
        }
    }
    
    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    memset(fuzzInput, 0, sizeof(FuzzInput));
    return LOS_OK;
}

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
