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
#define MAX_SOURCE_SIZE 1024
#define MAX_DEST_SIZE 2048

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    unsigned long sourceLen;
    unsigned long destLen;
    unsigned char source[MAX_SOURCE_SIZE];
    unsigned char dest[MAX_DEST_SIZE];
    int sourceLenNullFlag;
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

/* 模拟uncompress2函数，重点关注第73行的解引用操作 */
__attribute__((no_instrument_function))
int uncompress2_simulate(unsigned char *dest, unsigned long *destLen, const unsigned char *source, unsigned long *sourceLen)
{
    /* 模拟z_stream结构 */
    typedef struct {
        const unsigned char *next_in;
        unsigned int avail_in;
        unsigned char *next_out;
        unsigned int avail_out;
        unsigned long total_out;
    } z_stream_sim;
    
    z_stream_sim stream;
    int err = 0;
    const unsigned int max = (unsigned int)-1;
    unsigned long len, left;
    unsigned char buf[1];
    
    /* 第73行：解引用sourceLen指针，如果为NULL会触发崩溃 */
    if (sourceLen == NULL) {
        /* 这里会触发NULL指针解引用，模拟漏洞 */
        len = *sourceLen;  /* 第39行：如果sourceLen为NULL，这里会崩溃 */
    } else {
        len = *sourceLen;
    }
    
    if (*destLen) {
        left = *destLen;
        *destLen = 0;
    } else {
        left = 1;
        dest = buf;
    }
    
    /* 模拟流处理 */
    stream.next_in = source;
    stream.avail_in = 0;
    stream.next_out = dest;
    stream.avail_out = 0;
    stream.total_out = 0;
    
    /* 模拟解压缩过程 */
    do {
        if (stream.avail_out == 0) {
            stream.avail_out = left > (unsigned long)max ? max : (unsigned int)left;
            left -= stream.avail_out;
        }
        if (stream.avail_in == 0) {
            stream.avail_in = len > (unsigned long)max ? max : (unsigned int)len;
            len -= stream.avail_in;
        }
        /* 模拟inflate调用 */
        err = (stream.avail_in > 0) ? 0 : -1;
    } while (err == 0);
    
    /* 第73行：再次解引用sourceLen指针 */
    if (sourceLen != NULL) {
        *sourceLen -= len + stream.avail_in;
    }
    
    if (dest != buf) {
        *destLen = stream.total_out;
    }
    
    return err;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    static FuzzInput temp;  
    int err;
    unsigned long *sourceLenPtr = NULL;
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.sourceLen == 0 && temp.destLen == 0 && temp.sourceLenNullFlag == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    printf("Testing uncompress2 simulation with sourceLenNullFlag: %d\n", temp.sourceLenNullFlag);
    
    /* Execution (required, write based on actual situation) */
    if (temp.sourceLenNullFlag == 1) {
        /* Set sourceLen pointer to NULL to trigger the vulnerability */
        sourceLenPtr = NULL;
        printf("Testing NULL pointer dereference vulnerability...\n");
    } else {
        sourceLenPtr = &temp.sourceLen;
        printf("Testing normal case with valid pointer...\n");
    }
    
    /* Call the simulated vulnerable function */
    err = uncompress2_simulate(temp.dest, &temp.destLen, temp.source, sourceLenPtr);
    
    printf("uncompress2 simulation returned: %d\n", err);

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
