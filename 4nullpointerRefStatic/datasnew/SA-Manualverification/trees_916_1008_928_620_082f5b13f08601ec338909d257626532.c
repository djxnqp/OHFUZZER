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

/*****************************Type Definitions (Required for the function)********************************/
typedef unsigned short ush;
typedef unsigned char uch;
typedef unsigned long ulg;

typedef struct ct_data_s {
    union {
        ush  freq;       /* frequency count */
        ush  code;       /* bit string */
    } fc;
    union {
        ush  dad;        /* father node in Huffman tree */
        ush  len;        /* length of bit string */
    } dl;
} ct_data;

#define Freq fc.freq
#define Code fc.code
#define Dad  dl.dad
#define Len  dl.len

typedef struct tree_desc_s {
    ct_data *dyn_tree;           /* the dynamic tree */
    const ct_data *static_tree;  /* corresponding static tree or NULL */
    int     max_code;            /* largest code with non zero frequency */
} tree_desc;

typedef struct deflate_state_s {
    ct_data dyn_ltree[HEAP_SIZE]; /* literal and length tree */
    ct_data dyn_dtree[2*HEAP_SIZE+1]; /* distance tree */
    ct_data bl_tree[2*HEAP_SIZE+1];  /* Huffman tree for bit lengths */

    int heap[2*HEAP_SIZE+1];      /* heap used to build the Huffman trees */
    int heap_len;               /* number of elements in the heap */
    int heap_max;               /* element of largest frequency */

    uch depth[2*HEAP_SIZE+1];   /* depth of each subtree */

    ulg opt_len;                /* bit length of current block with optimal trees */
    ulg static_len;             /* bit length of current block with static trees */
    int strategy;               /* compression strategy */
    int level;                   /* compression level */
} deflate_state;

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    int desc_null;              /* Control whether desc is NULL */
    int static_tree_null;       /* Control whether static_tree is NULL */
    int elems_value;           /* Value for elems field */
    int freq_values[HEAP_SIZE]; /* Frequency values for tree nodes */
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

/* Dummy functions to satisfy linker */
__attribute__((no_instrument_function))
void pqdownheap(deflate_state *s, ct_data *tree, int n) {
    (void)s; (void)tree; (void)n;
}

__attribute__((no_instrument_function))
void pqremove(deflate_state *s, ct_data *tree, int n) {
    (void)s; (void)tree; (void)n;
}

__attribute__((no_instrument_function))
void gen_bitlen(deflate_state *s, tree_desc *desc) {
    (void)s; (void)desc;
}

__attribute__((no_instrument_function))
void gen_codes(ct_data *tree, int max_code, int *bl_count) {
    (void)tree; (void)max_code; (void)bl_count;
}

/* The actual build_tree function with potential NULL dereference */
__attribute__((no_instrument_function))
void build_tree(deflate_state * s, tree_desc * desc)
{
    ct_data *tree         = desc->dyn_tree;
    const ct_data *stree  = desc->static_tree;  /* Line 620 - potential NULL dereference */
    int elems             = 10; /* Fixed value for testing */
    int n, m;
    int max_code = -1;
    int node;

    s->heap_len = 0, s->heap_max = HEAP_SIZE;

    for (n = 0; n < elems; n++) {
        if (tree[n].Freq != 0) {
            s->heap[++(s->heap_len)] = max_code = n;
            s->depth[n] = 0;
        } else {
            tree[n].Len = 0;
        }
    }

    while (s->heap_len < 2) {
        node = s->heap[++(s->heap_len)] = (max_code < 2 ? ++max_code : 0);
        tree[node].Freq = 1;
        s->depth[node] = 0;
        s->opt_len--; if (stree) s->static_len -= stree[node].Len;
    }
    desc->max_code = max_code;

    for (n = s->heap_len/2; n >= 1; n--) pqdownheap(s, tree, n);

    node = elems;
    do {
        pqremove(s, tree, n);
        m = s->heap[SMALLEST];

        s->heap[--(s->heap_max)] = n;
        s->heap[--(s->heap_max)] = m;

        tree[node].Freq = tree[n].Freq + tree[m].Freq;
        s->depth[node] = (uch)((s->depth[n] >= s->depth[m] ? s->depth[n] : s->depth[m]) + 1);
        tree[n].Dad = tree[m].Dad = (ush)node;

        s->heap[SMALLEST] = node++;
        pqdownheap(s, tree, SMALLEST);

    } while (s->heap_len >= 2);

    s->heap[--(s->heap_max)] = s->heap[SMALLEST];

    gen_bitlen(s, desc);
    gen_codes(tree, max_code, (int*)s->bl_tree);
}

/* Simulated _tr_flush_block function that calls build_tree */
__attribute__((no_instrument_function))
void _tr_flush_block(deflate_state * s, char* buf, ulg stored_len, int last)
{
    (void)buf; (void)stored_len; (void)last;
    
    if (s->level > 0) {
        /* This is the call that triggers the vulnerability - line 928 */
        tree_desc l_desc;
        l_desc.dyn_tree = s->dyn_ltree;
        l_desc.static_tree = NULL; /* This can be NULL to trigger the bug */
        
        build_tree(s, &l_desc);
        
        tree_desc d_desc;
        d_desc.dyn_tree = s->dyn_dtree;
        d_desc.static_tree = NULL;
        
        build_tree(s, &d_desc);
    }
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    deflate_state *s;
    tree_desc *desc;
    
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if(temp.desc_null == 0 && temp.static_tree_null == 0 && temp.elems_value == 0) {
        return 0;
    }
    
    s = (deflate_state *)LOS_MemAlloc(m_aucSysMem0, sizeof(deflate_state));
    if (s == NULL) {
        FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
        memset(fuzzInput, 0, sizeof(FuzzInput));
        return LOS_NOK;
    }
    memset(s, 0, sizeof(deflate_state));
    
    if (temp.desc_null) {
        desc = NULL;
    } else {
        desc = (tree_desc *)LOS_MemAlloc(m_aucSysMem0, sizeof(tree_desc));
        if (desc == NULL) {
            LOS_MemFree(m_aucSysMem0, s);
            FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
            memset(fuzzInput, 0, sizeof(FuzzInput));
            return LOS_NOK;
        }
        memset(desc, 0, sizeof(tree_desc));
        
        desc->dyn_tree = s->dyn_ltree;
        if (temp.static_tree_null) {
            desc->static_tree = NULL; /* This will trigger the NULL dereference */
        } else {
            desc->static_tree = s->dyn_dtree; /* Use a valid pointer */
        }
    }
    
    s->level = 1;
    for (int i = 0; i < HEAP_SIZE; i++) {
        s->dyn_ltree[i].Freq = temp.freq_values[i % HEAP_SIZE];
    }
    
    _tr_flush_block(s, NULL, 0, 0);
    
    if (desc != NULL) {
        LOS_MemFree(m_aucSysMem0, desc);
    }
    LOS_MemFree(m_aucSysMem0, s);
    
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
