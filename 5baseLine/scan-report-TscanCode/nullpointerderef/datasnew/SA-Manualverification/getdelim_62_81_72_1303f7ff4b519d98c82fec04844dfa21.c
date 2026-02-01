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
    char *s;           // 字符串指针，可能为NULL
    size_t *n;         // 大小指针
    int delim;         // 分隔符
    int file_content;  // 文件内容
    size_t file_size;  // 文件大小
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

// 模拟getdelim函数的核心逻辑，重点关注第72行的解引用
__attribute__((no_instrument_function))
static int test_getdelim_logic(FuzzInput *input)
{
    char *s = input->s;
    size_t *n = input->n;
    int delim = input->delim;
    
    int c;
    size_t i = 0;
    
    // 模拟文件读取循环
    for (;;) {
        // 模拟getc_unlocked读取字符
        if (input->file_content != 0 && i < input->file_size) {
            c = (input->file_content >> (i * 8)) & 0xFF;
        } else {
            c = EOF;
        }
        
        if (c == EOF) {
            if (!i || !(i >= input->file_size)) {
                return -1;
            }
            break;
        }
        
        // 重点关注第72行的解引用操作
        // 如果s为NULL，这里会触发空指针解引用
        if (i+1 >= *n) {
            // 缓冲区不够，推回字符
            // 这里需要文件指针支持，简化处理
        } else if (((s)[i++] = c) == delim) {
            break;
        }
    }
    
    if (s != NULL) {
        s[i] = 0;
    }
    
    return i;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    /* Local variable definition (optional) */
    static FuzzInput temp;  
    int result;

    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.delim == 0 && temp.file_content == 0) {
        return 0;
    }

    /* Parameter initialization (usually present, write based on actual situation) */
    size_t n_value = 0;
    if (temp.n != NULL) {
        n_value = *temp.n;
    } else {
        // 如果n为NULL，分配一个默认值
        n_value = MAX_BUFFER_SIZE;
        temp.n = &n_value;
    }
    
    // 如果s为NULL，测试空指针解引用场景
    if (temp.s == NULL) {
        printf("Testing NULL pointer dereference scenario\n");
    } else {
        printf("Testing normal scenario with buffer size: %zu\n", n_value);
    }

    /* Execution (required, write based on actual situation) */
    result = test_getdelim_logic(&temp);
    printf("getdelim logic returned: %d\n", result);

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
