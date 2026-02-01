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
#include "MQTTPacket.h"
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define MAX_BUFFER_SIZE 1024

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    char *buffer_ptr;
    unsigned int buffer_size;
    unsigned int string_len;
    char string_data[256];
    char *cstring_ptr;
    unsigned int test_type;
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
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.buffer_size == 0 && temp.string_len == 0 && temp.test_type == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    char *buffer = NULL;
    char **pptr = NULL;
    MQTTString mqttstring = {0};
    
    /* Setup test scenario based on test_type */
    if (temp.test_type == 1) {
        /* Test case 1: pptr is NULL */
        pptr = NULL;
    } else if (temp.test_type == 2) {
        /* Test case 2: *pptr is NULL */
        buffer = NULL;
        pptr = &buffer;
    } else if (temp.test_type == 3) {
        /* Test case 3: Valid buffer but with NULL pptr */
        buffer = (char *)LOS_MemAlloc(m_aucSysMem0, temp.buffer_size);
        if (buffer) {
            memset(buffer, 0, temp.buffer_size);
        }
        pptr = NULL;
    } else {
        /* Default test case: Normal operation */
        buffer = (char *)LOS_MemAlloc(m_aucSysMem0, temp.buffer_size);
        if (buffer) {
            memset(buffer, 0, temp.buffer_size);
            pptr = &buffer;
        }
    }
    
    /* Setup MQTTString structure */
    if (temp.string_len > 0) {
        mqttstring.lenstring.len = temp.string_len;
        mqttstring.lenstring.data = temp.string_data;
        mqttstring.cstring = NULL;
    } else if (temp.cstring_ptr) {
        mqttstring.lenstring.len = 0;
        mqttstring.lenstring.data = NULL;
        mqttstring.cstring = temp.cstring_ptr;
    } else {
        mqttstring.lenstring.len = 0;
        mqttstring.lenstring.data = NULL;
        mqttstring.cstring = NULL;
    }
    
    /* Execution (required, write based on actual situation) */
    printf("Testing writeMQTTString with test_type=%u\n", temp.test_type);
    
    /* This call may trigger the NULL pointer dereference vulnerability */
    writeMQTTString((unsigned char **)pptr, mqttstring);
    
    /* Cleanup */
    if (buffer && temp.test_type != 2) {
        LOS_MemFree(m_aucSysMem0, buffer);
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
