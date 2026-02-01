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
#include <stdarg.h>
#include <stdio.h>
#include <ctype.h>
#include <stdint.h>
#include <limits.h>
/*****************************Macro Definition Area (Optional)***************************************/
#define COVERAGE_DATA_BASE 0xE0000 // This line of code must be present
#define MAX_FMT_LEN 256
#define MAX_ARG_COUNT 10
#define NL_ARGMAX 9

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    char fmt[MAX_FMT_LEN];
    int fmt_len;
    int arg_count;
    int arg_types[MAX_ARG_COUNT];
    int arg_values[MAX_ARG_COUNT];
    int nl_arg_index;
    int nl_type_value;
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

/* Mock definitions */
typedef union arg {
    int i;
    void *p;
    double f;
} arg;

enum {
    BARE, LPRE, LLPRE, HPRE, HHPRE, ZTPRE, JPRE, NOARG, INT_TYPE
};

#define FLAGMASK 0xFFFFFFFF
#define LEFT_ADJ 0x1
#define ZERO_PAD 0x2
#define ALT_FORM 0x4
#define MARK_POS 0x8
#define PAD_POS 0x10

#define LDBL_MANT_DIG 64
#define STOP 10

static int OOB(char c) { (void)c; return 0; }
static char S_func(char c) { return c; }
static char states[256] = {0};

static void out(FILE *f, const char *s, size_t len) { (void)f; (void)s; (void)len; }
static int getint(const char **s) { (void)s; return 0; }
static char *fmt_x(int i, char *z, int t) { (void)i; (void)t; return z; }
static char *fmt_o(int i, char *z) { (void)i; return z; }
static char *fmt_u(int i, char *z) { (void)i; return z; }
static void pad(FILE *f, char c, int w, int p, int fl) { (void)f; (void)c; (void)w; (void)p; (void)fl; }
static int fmt_fp(FILE *f, double d, int w, int p, int fl, int t) { (void)f; (void)d; (void)w; (void)p; (void)fl; (void)t; return 0; }
static void pop_arg(arg *a, int st, va_list *ap) { (void)a; (void)st; (void)ap; }

__attribute__((no_instrument_function))
static int printf_core(FILE *f, const char *fmt, va_list *ap, union arg *nl_arg, int *nl_type)
{
    char *a, *z, *s=(char *)fmt;
    unsigned l10n=0, fl;
    int w, p;
    union arg arg;
    int argpos;
    unsigned st, ps;
    int cnt=0, l=0;
    size_t i;
    char buf[sizeof(uintmax_t)*3+3+LDBL_MANT_DIG/4];
    const char *prefix;
    int t, pl;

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

        if (isdigit(s[1]) && s[2]=='$') {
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
            if (isdigit(s[1]) && s[2]=='$') {
                l10n=1;
                nl_type[s[1]-'0'] = INT_TYPE;
                w = nl_arg[s[1]-'0'].i;
                s+=3;
            } else if (!l10n) {
                w = f ? va_arg(*ap, int) : 0;
                s++;
            } else goto inval;
            if (w<0) fl|=LEFT_ADJ, w=-w;
        } else {
            const char *temp_s = s;
            w = getint(&temp_s);
            s = (char *)temp_s;
            if (w < 0) goto overflow;
        }

        if (*s=='.' && s[1]=='*') {
            if (isdigit(s[2]) && s[3]=='$') {
                nl_type[s[2]-'0'] = INT_TYPE;
                p = nl_arg[s[2]-'0'].i;
                s+=4;
            } else if (!l10n) {
                p = f ? va_arg(*ap, int) : 0;
                s+=2;
            } else goto inval;
        } else if (*s=='.') {
            s++;
            const char *temp_s = s;
            p = getint(&temp_s);
            s = (char *)temp_s;
        } else {
            p = -1;
        }

        st=0;
        do {
            if (OOB(*s)) goto inval;
            ps=st;
            st=states[st] + S_func(*s++);
        } while (st-1<STOP);
        if (!st) goto inval;

        if (st==NOARG) {
            if (argpos>=0) goto inval;
        } else {
            if (argpos>=0) nl_type[argpos]=st, arg=nl_arg[argpos];
            else if (f) pop_arg(&arg, st, ap);
            else return 0;
        }

        if (!f) continue;

        z = buf + sizeof(buf);
        prefix = "-+   0X0x";
        pl = 0;
        t = s[-1];

        if (ps && (t&15)==3) t&=~32;

        if (fl & LEFT_ADJ) fl &= ~ZERO_PAD;

        switch(t) {
        case 'n':
            switch(ps) {
            case BARE: *(int *)arg.p = cnt; break;  // Line 554 - Target for undefined pointer dereference
            case LPRE: *(long *)arg.p = cnt; break;
            case LLPRE: *(long long *)arg.p = cnt; break;
            case HPRE: *(unsigned short *)arg.p = cnt; break;
            case HHPRE: *(unsigned char *)arg.p = cnt; break;
            case ZTPRE: *(size_t *)arg.p = cnt; break;
            case JPRE: *(uintmax_t *)arg.p = cnt; break;
            }
            continue;
        case 'p':
            t = 'x';
            fl |= ALT_FORM;
        case 'x': case 'X':
            a = fmt_x(arg.i, z, t&32);
            if (arg.i && (fl & ALT_FORM)) prefix+=(t>>4), pl=2;
            if (0) {
        case 'o':
            a = fmt_o(arg.i, z);
            } if (0) {
        case 'd': case 'i':
            pl=1;
            if (arg.i>INTMAX_MAX) {
                arg.i=-arg.i;
            } else if (fl & MARK_POS) {
                prefix++;
            } else if (fl & PAD_POS) {
                prefix+=2;
            } else pl=0;
        case 'u':
            a = fmt_u(arg.i, z);
            }
            if (!arg.i && !p) {
                a=z;
                break;
            }
            p = (p > (z - a + !arg.i)) ? p : (z - a + !arg.i);
            break;
        case 'c':
            a=z-1;
            *(a)=arg.i;
            p=1;
            fl &= ~ZERO_PAD;
            break;
        case 's':
            a = arg.p ? arg.p : "(null)";
            z = a + strnlen(a, p<0 ? INT_MAX : p);
            if (p<0 && *z) goto overflow;
            p = z-a;
            fl &= ~ZERO_PAD;
            break;
        }

        if (p < z-a) p = z-a;
        if (p > INT_MAX-pl) goto overflow;
        if (w < pl+p) w = pl+p;
        if (w > INT_MAX-cnt) goto overflow;

        pad(f, ' ', w, pl+p, fl);
        out(f, prefix, pl);
        pad(f, '0', w, pl+p, fl^ZERO_PAD);
        pad(f, '0', p, z-a, 0);
        out(f, a, z-a);
        pad(f, ' ', w, pl+p, fl^LEFT_ADJ);

        l = w;
    }

    if (f) return cnt;
    if (!l10n) return 0;

    for (i=1; i<=NL_ARGMAX && nl_type[i]; i++)
        pop_arg(nl_arg+i, nl_type[i], ap);
    for (; i<=NL_ARGMAX && !nl_type[i]; i++);
    if (i<=NL_ARGMAX) goto inval;
    return 1;

inval:
    errno = EINVAL;
    return -1;
overflow:
    errno = EOVERFLOW;
    return -1;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    FILE *f = NULL;
    va_list ap;
    union arg nl_arg[MAX_ARG_COUNT];
    int nl_type[MAX_ARG_COUNT] = {0};
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.fmt_len == 0 || temp.fmt[0] == '\0')
    {
        return 0;
    }

    /* Parameter initialization */
    memset(nl_arg, 0, sizeof(nl_arg));
    memset(nl_type, 0, sizeof(nl_type));
    
    /* Set up the vulnerable condition - create an undefined pointer for nl_arg */
    if (temp.nl_arg_index >= 0 && temp.nl_arg_index < MAX_ARG_COUNT) {
        nl_arg[temp.nl_arg_index].p = (void *)(uintptr_t)temp.arg_values[temp.nl_arg_index];
        nl_type[temp.nl_arg_index] = temp.nl_type_value;
    }

    /* Execution - trigger the vulnerability at line 554 */
    printf_core(f, temp.fmt, &ap, nl_arg, nl_type);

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
