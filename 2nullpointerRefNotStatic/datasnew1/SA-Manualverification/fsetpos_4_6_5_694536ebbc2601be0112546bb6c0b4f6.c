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
#define TEST_FILENAME "/ramfs/test_fuzz.txt"


/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    fpos_t *pos_ptr;
    UINT32 file_operation;
    CHAR filename[32];
    long long pos_value;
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
    /* Local variable definition (optional) */
    static FuzzInput temp;  
    FILE *test_file = NULL;
    fpos_t test_pos;
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.file_operation == 0 && temp.filename[0] == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    if (temp.filename[0] != 0) {
        test_file = fopen(temp.filename, "w+");
    } else {
        test_file = fopen(TEST_FILENAME, "w+");
    }
    
    if (test_file == NULL) {
        /*At any time when ending, the following two lines of code must be executed to notify the test case generator that the current test has ended*/
        FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
        memset(fuzzInput, 0, sizeof(FuzzInput));
        return 0;
    }
    
    /* 写入一些测试数据 */
    fprintf(test_file, "fuzz test data\n");
    fflush(test_file);
    
    /* 获取当前位置 */
    if (fgetpos(test_file, &test_pos) == 0) {
        printf("Initial file position obtained\n");
    }
    
    /* Execution (required, write based on actual situation) */
    /* 重点测试：直接调用fsetpos，传入可能的NULL指针来触发漏洞 */
    printf("Testing fsetpos with pos_ptr=%p\n", temp.pos_ptr);
    int result = fsetpos(test_file, temp.pos_ptr);
    printf("fsetpos result=%d\n", result);
    
    if (test_file != NULL) {
        fclose(test_file);
    }
    
    /* 清理测试文件 */
    if (temp.filename[0] != 0) {
        remove(temp.filename);
    } else {
        remove(TEST_FILENAME);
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
