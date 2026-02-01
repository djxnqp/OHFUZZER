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
#define HEAP_SIZE 573
#define SMALLEST 1

/*****************************Type Definitions (Required for the test)********************************/
typedef unsigned short ush;
typedef unsigned char uch;
typedef unsigned long ulg;

typedef struct ct_data_s {
    union {
        ush  freq;
        ush  code;
    } fc;
    union {
        ush  dad;
        ush  len;
    } dl;
} ct_data;

typedef struct static_tree_desc_s {
    const ct_data *static_tree;
    int elems;
} static_tree_desc;

typedef struct tree_desc_s {
    ct_data *dyn_tree;
    static_tree_desc *stat_desc;
    int max_code;
} tree_desc;

typedef struct internal_state {
    int level;
    int strategy;
    int last_lit;
    ulg opt_len;
    ulg static_len;
    tree_desc l_desc;
    tree_desc d_desc;
    int heap_len;
    int heap_max;
    int heap[HEAP_SIZE];
    uch depth[HEAP_SIZE];
} deflate_state;

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    int level;
    int data_type;
    int strategy;
    int last_lit;
    ulg opt_len;
    ulg static_len;
    int l_desc_null;
    int d_desc_null;
} FuzzInput;

/*****************************Fuzzing Specific Implementation********************************/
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
void build_tree(deflate_state *s, tree_desc *desc)
{
    if (desc == NULL) {
        printf("NULL desc pointer detected - potential crash point\n");
        return;
    }
    
    printf("build_tree called with desc=%p, stat_desc=%p\n", desc, desc->stat_desc);
}

__attribute__((no_instrument_function))
void _tr_flush_block(deflate_state *s, char *buf, ulg stored_len, int last)
{
    if (s == NULL) {
        printf("NULL state pointer\n");
        return;
    }
    
    if (s->level > 0) {
        printf("Building literal tree...\n");
        build_tree(s, (tree_desc *)(&(s->l_desc)));
        
        printf("Building distance tree...\n");
        build_tree(s, (tree_desc *)(&(s->d_desc)));
    }
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if (temp.level == 0 && temp.data_type == 0) {
        return 0;
    }

    deflate_state *s = (deflate_state *)LOS_MemAlloc(m_aucSysMem0, sizeof(deflate_state));
    if (s == NULL) {
        printf("Memory allocation failed\n");
        FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
        memset(fuzzInput, 0, sizeof(FuzzInput));
        return LOS_NOK;
    }

    memset(s, 0, sizeof(deflate_state));
    s->level = temp.level;
    s->strategy = temp.strategy;
    s->last_lit = temp.last_lit;
    s->opt_len = temp.opt_len;
    s->static_len = temp.static_len;

    if (temp.l_desc_null) {
        s->l_desc.stat_desc = NULL;
    } else {
        s->l_desc.stat_desc = (static_tree_desc *)LOS_MemAlloc(m_aucSysMem0, sizeof(static_tree_desc));
        if (s->l_desc.stat_desc != NULL) {
            s->l_desc.stat_desc->elems = 10;
        }
    }

    if (temp.d_desc_null) {
        s->d_desc.stat_desc = NULL;
    } else {
        s->d_desc.stat_desc = (static_tree_desc *)LOS_MemAlloc(m_aucSysMem0, sizeof(static_tree_desc));
        if (s->d_desc.stat_desc != NULL) {
            s->d_desc.stat_desc->elems = 10;
        }
    }

    printf("Testing _tr_flush_block with potential NULL desc...\n");
    _tr_flush_block(s, NULL, 0, 0);

    if (s->l_desc.stat_desc != NULL) {
        LOS_MemFree(m_aucSysMem0, s->l_desc.stat_desc);
    }
    if (s->d_desc.stat_desc != NULL) {
        LOS_MemFree(m_aucSysMem0, s->d_desc.stat_desc);
    }
    LOS_MemFree(m_aucSysMem0, s);

    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    memset(fuzzInput, 0, sizeof(FuzzInput));
    return LOS_OK;
}

/*****************************Entry Function********************************/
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
