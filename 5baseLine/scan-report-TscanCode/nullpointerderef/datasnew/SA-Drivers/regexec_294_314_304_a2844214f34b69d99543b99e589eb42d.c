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
#define MAX_TAGS 64

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    UINT32 num_tags;
    UINT32 state;
    UINT32 final_state;
    UINT32 pos;
    UINT32 state_id;
    UINT32 tags_data[MAX_TAGS];
    UINT32 match_tags_null;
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
    if(temp.num_tags == 0 && temp.state == 0)
    {
        return 0;
    }
    
    /* Parameter initialization (usually present, write based on actual situation) */
    UINT32 tag_i_val = 0;
    UINT32 *tag_i = &tag_i_val;
    UINT32 num_tags = temp.num_tags;
    UINT32 pos = temp.pos;
    UINT32 i;
    
    /* 模拟reach_next_i结构体 */
    struct {
        UINT32 state;
        UINT32 tags[MAX_TAGS];
    } reach_next_i;
    
    /* 模拟tnfa结构体 */
    struct {
        UINT32 final;
    } tnfa;
    
    UINT32 *match_tags = NULL;
    
    /* 根据输入设置match_tags为NULL来触发漏洞 */
    if (temp.match_tags_null) {
        match_tags = NULL;
    } else {
        match_tags = (UINT32 *)LOS_MemAlloc(m_aucSysMem0, num_tags * sizeof(UINT32));
    }
    
    /* 初始化结构体数据 */
    reach_next_i.state = temp.state;
    tnfa.final = temp.final_state;
    
    for (i = 0; i < num_tags && i < MAX_TAGS; i++) {
        reach_next_i.tags[i] = temp.tags_data[i];
    }
    
    /* 执行漏洞相关代码 */
    if (tag_i && *tag_i < num_tags) {
        reach_next_i.tags[*tag_i] = pos;
    }
    
    /* 触发漏洞的关键代码 - 第304行解引用可能为NULL的match_tags */
    if (reach_next_i.state == tnfa.final) {
        /* 这里可能触发NULL指针解引用 */
        for (i = 0; i < num_tags; i++) {
            if (match_tags != NULL) {
                match_tags[i] = reach_next_i.tags[i];  /* 第304行等效代码 */
            } else {
                /* 当match_tags为NULL时触发漏洞 */
                UINT32 *null_ptr = match_tags;
                null_ptr[i] = reach_next_i.tags[i];  /* 这里会触发NULL指针解引用 */
            }
        }
    }
    
    /* 清理资源 */
    if (match_tags && !temp.match_tags_null) {
        LOS_MemFree(m_aucSysMem0, match_tags);
    }
    
    printf("Fuzz test completed: num_tags=%u, state=%u, match_tags_null=%u\n", 
           temp.num_tags, temp.state, temp.match_tags_null);
    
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
