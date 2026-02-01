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

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    UINT8 is_null;
    UINT32 depth;
    UINT32 offset;
    UINT8 buffer_data[256];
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

typedef struct {
    UINT32 depth;
    UINT32 offset;
    UINT8 *buffer;
} input_buffer_t;

__attribute__((no_instrument_function))
static UINT8* buffer_at_offset(input_buffer_t *input_buffer)
{
    if (input_buffer == NULL || input_buffer->buffer == NULL) {
        return NULL;
    }
    return &input_buffer->buffer[input_buffer->offset];
}

__attribute__((no_instrument_function))
static void buffer_skip_whitespace(input_buffer_t *input_buffer)
{
    if (input_buffer == NULL) return;
    // Simplified whitespace skipping
    while (input_buffer->offset < 256 && 
           (input_buffer->buffer[input_buffer->offset] == ' ' || 
            input_buffer->buffer[input_buffer->offset] == '\t' || 
            input_buffer->buffer[input_buffer->offset] == '\n' || 
            input_buffer->buffer[input_buffer->offset] == '\r')) {
        input_buffer->offset++;
    }
}

__attribute__((no_instrument_function))
static BOOL can_access_at_index(input_buffer_t *input_buffer, UINT32 index)
{
    if (input_buffer == NULL || input_buffer->buffer == NULL) {
        return FALSE;
    }
    return (input_buffer->offset + index < 256);
}

__attribute__((no_instrument_function))
static BOOL cannot_access_at_index(input_buffer_t *input_buffer, UINT32 index)
{
    return !can_access_at_index(input_buffer, index);
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if(temp.is_null == 0 && temp.depth == 0 && temp.offset == 0)
    {
        return 0;
    }
    
    input_buffer_t *input_buffer = NULL;
    if (temp.is_null == 0) {
        input_buffer = (input_buffer_t *)LOS_MemAlloc(m_aucSysMem0, sizeof(input_buffer_t));
        if (input_buffer != NULL) {
            input_buffer->depth = temp.depth;
            input_buffer->offset = temp.offset;
            input_buffer->buffer = (UINT8 *)LOS_MemAlloc(m_aucSysMem0, 256);
            if (input_buffer->buffer != NULL) {
                memcpy(input_buffer->buffer, temp.buffer_data, 256);
            }
        }
    }
    
    if (input_buffer != NULL) {
        input_buffer->depth++;
    }
    
    if (input_buffer != NULL && buffer_at_offset(input_buffer) != NULL && 
        buffer_at_offset(input_buffer)[0] != '[') {
        goto cleanup;
    }
    
    if (input_buffer != NULL) {
        input_buffer->offset++;
        buffer_skip_whitespace(input_buffer);
        
        if (can_access_at_index(input_buffer, 0) && 
            buffer_at_offset(input_buffer) != NULL && 
            buffer_at_offset(input_buffer)[0] == ']') {
            goto cleanup;
        }
        
        if (cannot_access_at_index(input_buffer, 0)) {
            goto cleanup;
        }
    }

cleanup:
    if (input_buffer != NULL) {
        if (input_buffer->buffer != NULL) {
            LOS_MemFree(m_aucSysMem0, input_buffer->buffer);
        }
        LOS_MemFree(m_aucSysMem0, input_buffer);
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
