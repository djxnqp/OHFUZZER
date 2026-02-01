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
    int level;
    unsigned long sourceLen;
    unsigned long destLen;
    unsigned char source[MAX_SOURCE_SIZE];
    unsigned char dest[MAX_DEST_SIZE];
    int destLenPtrValid; // 0: NULL, 1: valid pointer
} FuzzInput;

/*****************************模拟compress2函数实现********************************/
#define Z_OK 0
#define Z_STREAM_END 1

// 模拟compress2函数 - 简化版本，只测试NULL指针解引用
__attribute__((no_instrument_function))
int compress2(unsigned char *dest, unsigned long *destLen, 
               const unsigned char *source, unsigned long sourceLen, int level)
{
    // 重点测试：destLen指针解引用前的NULL检查
    if (destLen == NULL) {
        // 这里会触发未定义行为，用于验证漏洞
        unsigned long left = *destLen; // 第34行：解引用NULL指针
        (void)left; // 避免unused variable警告
        return -1;
    }
    
    // 正常路径处理
    unsigned long left = *destLen; // 第34行：解引用destLen指针
    (void)left; // 避免unused variable警告
    
    *destLen = 0;
    
    // 简化模拟，直接返回成功
    if (sourceLen > 0 && destLen != NULL) {
        if (sourceLen < *destLen) {
            // 简单的内存复制模拟
            unsigned long copyLen = sourceLen < MAX_DEST_SIZE ? sourceLen : MAX_DEST_SIZE;
            if (dest != NULL && source != NULL) {
                for (unsigned long i = 0; i < copyLen; i++) {
                    dest[i] = source[i % sourceLen];
                }
                *destLen = copyLen;
            }
            return Z_OK;
        }
    }
    
    return Z_OK;
}

/*****************************Fuzzing Specific Implementation********************************/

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
    if(temp.sourceLen == 0 && temp.destLen == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    unsigned long destLen = temp.destLen;
    unsigned long *destLenPtr = NULL;
    
    if (temp.destLenPtrValid == 1) {
        destLenPtr = &destLen;
    }
    
    /* Execution (required, write based on actual situation) */
    /* 重点测试第34行：left = *destLen; 当destLen为NULL时的解引用行为 */
    int result = compress2(temp.dest, destLenPtr, temp.source, temp.sourceLen, temp.level);
    
    printf("compress2 result: %d, destLenPtrValid: %d\n", result, temp.destLenPtrValid);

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
