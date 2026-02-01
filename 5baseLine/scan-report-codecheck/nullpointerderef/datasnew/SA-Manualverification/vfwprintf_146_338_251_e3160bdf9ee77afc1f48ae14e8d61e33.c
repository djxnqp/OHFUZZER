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
#include <stdio.h>
#include <stdarg.h>
#include <ctype.h>
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define FLAGMASK 0xFFFFFFFF
#define LEFT_ADJ 0x1
#define ALT_FORM 0x2
#define MARK_POS 0x4
#define PAD_POS 0x8
#define ZERO_PAD 0x10
#define INT_MAX 0x7FFFFFFF
#define NL_ARGMAX 9
#define STOP 0x8
#define NOARG 0x10
#define BARE 0x0
#define LPRE 0x1
#define LLPRE 0x2
#define HPRE 0x3
#define HHPRE 0x4
#define ZTPRE 0x5
#define JPRE 0x6
#define INT_TYPE 0x7

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)
static int states[256];

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    wchar_t fmt[256];
    int nl_type[NL_ARGMAX+1];
    int arg_pos;
    int arg_type;
    void *undefined_ptr;
} FuzzInput;

typedef union {
    int i;
    void *p;
    double f;
} arg_union;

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
static int my_iswdigit(wchar_t c) {
    return (c >= L'0' && c <= L'9');
}

__attribute__((no_instrument_function))
static int OOB(wchar_t c) {
    return 0;
}

__attribute__((no_instrument_function))
static int getint(wchar_t **s) {
    return 0;
}

__attribute__((no_instrument_function))
static void out(FILE *f, wchar_t *a, int l) {
    // Dummy implementation
}

__attribute__((no_instrument_function))
static void pop_arg(arg_union *arg, int st, va_list *ap) {
    // Dummy implementation
}

__attribute__((no_instrument_function))
static int wprintf_core(FILE *f, const wchar_t *fmt, va_list *ap, arg_union *nl_arg, int *nl_type) {
    wchar_t *a, *z, *s=(wchar_t *)fmt;
    unsigned l10n=0, fl;
    int w, p, xp;
    arg_union arg;
    int argpos;
    unsigned st_val, ps;
    int cnt=0, l=0;
    int i;
    int t;

    for (;;) {
        if (l > INT_MAX - cnt) goto overflow;
        cnt += l;
        if (!*s) break;

        for (a=s; *s && *s!='%'; s++);
        for (z=s; s[0]=='%' && s[1]=='%'; z++, s+=2);
        if (z-a > INT_MAX-cnt) goto overflow;
        l = z-a;
        if (f) out(f, a, l);
        if (l) continue;

        if (my_iswdigit(s[1]) && s[2]=='$') {
            l10n=1;
            argpos = s[1]-'0';
            s+=3;
        } else {
            argpos = -1;
            s++;
        }

        for (fl=0; (unsigned)*s-' '<32 && (FLAGMASK&(1U<<(*s-' '))); s++)
            fl |= 1U<<(*s-' ');

        if (*s=='*') {
            if (my_iswdigit(s[1]) && s[2]=='$') {
                l10n=1;
                nl_type[s[1]-'0'] = INT_TYPE;
                w = nl_arg[s[1]-'0'].i;
                s+=3;
            } else if (!l10n) {
                w = f ? va_arg(*ap, int) : 0;
                s++;
            } else goto inval;
            if (w<0) fl|=LEFT_ADJ, w=-w;
        } else if ((w=getint(&s))<0) goto overflow;

        if (*s=='.' && s[1]=='*') {
            if (iswdigit(s[2]) && s[3]=='$') {
                nl_type[s[2]-'0'] = INT_TYPE;
                p = nl_arg[s[2]-'0'].i;
                s+=4;
            } else if (!l10n) {
                p = f ? va_arg(*ap, int) : 0;
                s+=2;
            } else goto inval;
            xp = (p>=0);
        } else if (*s=='.') {
            s++;
            p = getint(&s);
            xp = 1;
        } else {
            p = -1;
            xp = 0;
        }

        st_val=0;
        do {
            if (OOB(*s)) goto inval;
            ps=st_val;
            st_val=states[st_val]; // Simplified state machine
            s++;
        } while (st_val-1<STOP);
        if (!st_val) goto inval;

        if (st_val==NOARG) {
            if (argpos>=0) goto inval;
        } else {
            if (argpos>=0) nl_type[argpos]=st_val, arg=nl_arg[argpos];
            else if (f) pop_arg(&arg, st_val, ap);
            else return 0;
        }

        if (!f) continue;
        t = s[-1];
        if (ps && (t&15)==3) t&=~32;

        switch (t) {
        case 'n':
            switch(ps) {
            case BARE: *(int *)arg.p = cnt; break; // Line 251 - target for undefined pointer dereference
            case LPRE: *(long *)arg.p = cnt; break;
            case LLPRE: *(long long *)arg.p = cnt; break;
            case HPRE: *(unsigned short *)arg.p = cnt; break;
            case HHPRE: *(unsigned char *)arg.p = cnt; break;
            case ZTPRE: *(size_t *)arg.p = cnt; break;
            case JPRE: *(uintmax_t *)arg.p = cnt; break;
            }
            continue;
        }
        
        if (xp && p<0) goto overflow;
        
        switch (t|32) {
        case 'a': case 'e': case 'f': case 'g':
            break;
        case 'd': case 'i': case 'o': case 'u': case 'x': case 'p':
            break;
        }
    }

    if (f) return cnt;
    if (!l10n) return 0;

    for (i=1; i<=NL_ARGMAX && nl_type[i]; i++)
        pop_arg(nl_arg+i, nl_type[i], ap);
    for (; i<=NL_ARGMAX && !nl_type[i]; i++);
    if (i<=NL_ARGMAX) return -1;
    return 1;

inval:
    return -1;
overflow:
    return -1;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    FILE *f = NULL;
    va_list ap;
    arg_union nl_arg[NL_ARGMAX+1];

    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    if(temp.fmt[0] == 0) {
        return 0;
    }

    printf("Testing wprintf_core with format: %ls\n", temp.fmt);
    
    // Initialize states array
    for(int i = 0; i < 256; i++) {
        states[i] = 1;
    }
    
    // Set up the test case to trigger the undefined pointer dereference at line 251
    if(temp.arg_pos >= 0 && temp.arg_pos <= NL_ARGMAX) {
        temp.nl_type[temp.arg_pos] = BARE;
        nl_arg[temp.arg_pos].p = temp.undefined_ptr; // This will be the undefined pointer
    }

    // Call the vulnerable function
    int result = wprintf_core(f, temp.fmt, &ap, nl_arg, temp.nl_type);
    printf("wprintf_core returned: %d\n", result);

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
