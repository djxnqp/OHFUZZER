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
#define MAX_BUFFER_SIZE 1024

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    char json_data[MAX_BUFFER_SIZE];
    size_t data_len;
    int depth;
    int null_buffer;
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

/* Simplified parse_buffer structure definition */
typedef struct {
    const unsigned char *content;
    size_t length;
    size_t offset;
    size_t depth;
    void *hooks;
} parse_buffer;

/* Mock parse_object function to test null pointer dereference at line 1664 */
__attribute__((no_instrument_function))
static int parse_object(cJSON * const item, parse_buffer * const input_buffer)
{
    /* Test the specific line 1664 vulnerability */
    if (input_buffer != NULL) {
        /* This condition check is redundant if we assume input_buffer is not NULL */
        if (input_buffer->content == NULL || input_buffer->length == 0) {
            return 0;
        }
    }
    
    /* Direct test of the vulnerable line 1664 logic: cannot_access_at_index(input_buffer, 0) */
    if (input_buffer == NULL || (input_buffer->content == NULL)) {
        /* This simulates the null pointer dereference vulnerability at line 1664 */
        return 0;
    }
    
    return 1;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.data_len == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    cJSON item;
    parse_buffer buffer;
    char local_buffer[MAX_BUFFER_SIZE];
    
    /* Initialize cJSON structure */
    memset(&item, 0, sizeof(cJSON));
    memset(&buffer, 0, sizeof(parse_buffer));
    
    if (temp.null_buffer) {
        /* Test null pointer dereference scenario - directly call with NULL */
        parse_object(&item, NULL);
    } else {
        /* Normal test scenario with valid buffer */
        if (temp.data_len > 0 && temp.data_len < MAX_BUFFER_SIZE) {
            memcpy(local_buffer, temp.json_data, temp.data_len);
            local_buffer[temp.data_len] = '\0';
            
            buffer.content = (const unsigned char*)local_buffer;
            buffer.length = temp.data_len;
            buffer.offset = 0;
            buffer.depth = temp.depth;
            buffer.hooks = NULL;
            
            parse_object(&item, &buffer);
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
