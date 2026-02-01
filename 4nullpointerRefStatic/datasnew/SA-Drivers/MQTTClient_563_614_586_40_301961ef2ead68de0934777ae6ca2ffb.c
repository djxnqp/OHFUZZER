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

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {
    int timer_null;          // 控制timer是否为NULL
    int client_valid;        // 控制MQTTClient结构是否有效
    int buf_size;            // 缓冲区大小
    int packet_length;       // 数据包长度
    int timeout_ms;          // 超时时间
    int keep_alive;          // 保活间隔
} FuzzInput;

// 模拟Timer结构
typedef struct {
    int dummy;
} Timer;

// 模拟ipstack结构
typedef struct {
    int (*mqttwrite)(void *, unsigned char *, int, int);
} IPStack;

// 模拟MQTTClient结构
typedef struct {
    IPStack *ipstack;
    unsigned char *buf;
    int buf_size;
    unsigned char *readbuf;
    int readbuf_size;
    int isconnected;
    int keepAliveInterval;
    int cleansession;
    int command_timeout_ms;
    int ping_outstanding;
    void *last_sent;
    void *last_received;
} MQTTClient;

// 模拟MQTTPacket_connectData结构
typedef struct {
    int keepAliveInterval;
    int cleansession;
} MQTTPacket_connectData;

// 模拟MQTTConnackData结构
typedef struct {
    int rc;
    int sessionPresent;
} MQTTConnackData;

// 模拟的Timer函数声明
__attribute__((no_instrument_function))
int TimerIsExpired(Timer *timer);

__attribute__((no_instrument_function))
int TimerLeftMS(Timer *timer);

__attribute__((no_instrument_function))
void TimerCountdownMS(Timer *timer, int timeout);

// 简化的sendPacket函数声明
__attribute__((no_instrument_function))
int sendPacket(MQTTClient *c, int length, Timer *timer);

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

// 模拟的Timer函数实现
__attribute__((no_instrument_function))
int TimerIsExpired(Timer *timer)
{
    if (timer == NULL) {
        return 1; // NULL timer视为已过期
    }
    return 0;
}

__attribute__((no_instrument_function))
int TimerLeftMS(Timer *timer)
{
    if (timer == NULL) {
        return 0; // NULL timer返回0
    }
    return 1000;
}

__attribute__((no_instrument_function))
void TimerCountdownMS(Timer *timer, int timeout)
{
    if (timer != NULL) {
        // 模拟计时器设置
    }
}

// 简化的sendPacket函数实现
__attribute__((no_instrument_function))
int sendPacket(MQTTClient *c, int length, Timer *timer)
{
    int rc = -1;
    int sent = 0;

    // 漏洞点：timer在解引用前未进行NULL检查
    while (sent < length && !TimerIsExpired(timer))  // 第38行，可能解引用NULL指针
    {
        // 第40行：可能解引用NULL timer
        if (c->ipstack && c->ipstack->mqttwrite) {
            rc = c->ipstack->mqttwrite(c->ipstack, &c->buf[sent], length, TimerLeftMS(timer));
        } else {
            rc = -1;
        }
        if (rc < 0) {
            break;
        }
        sent += rc;
    }
    
    if (sent == length) {
        rc = 0;
    } else {
        rc = -1;
    }
    return rc;
}

// 简化的MQTTConnectWithResults函数，用于测试sendPacket
__attribute__((no_instrument_function))
int test_MQTTConnectWithResults(MQTTClient *c, MQTTPacket_connectData *options, MQTTConnackData *data, Timer *timer)
{
    Timer connect_timer;
    int rc = -1;
    MQTTPacket_connectData default_options = {0};
    int len = 0;

    if (c == NULL) {
        return -1;
    }

    if (c->isconnected) {
        goto exit;
    }

    // 这里模拟TimerInit和TimerCountdownMS
    if (timer != NULL) {
        connect_timer = *timer;
    } else {
        // 如果传入的timer为NULL，这里会使用未初始化的connect_timer
        // 模拟漏洞场景
    }

    TimerCountdownMS(&connect_timer, c->command_timeout_ms);

    if (options == 0) {
        options = &default_options;
    }

    c->keepAliveInterval = options->keepAliveInterval;
    c->cleansession = options->cleansession;
    
    // 模拟序列化连接包
    len = c->buf_size > 0 ? c->buf_size / 2 : 10;
    
    // 关键调用：测试sendPacket函数，可能传入NULL timer
    rc = sendPacket(c, len, timer);  // 第586行的调用
    
    if (rc != 0) {
        goto exit;
    }

    // 简化后续处理
    rc = 0;

exit:
    if (rc == 0) {
        c->isconnected = 1;
        c->ping_outstanding = 0;
    }

    return rc;
}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{
    static FuzzInput temp;
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if (temp.buf_size == 0 && temp.packet_length == 0) {
        return 0;
    }

    /* Parameter initialization (usually present, write based on actual situation) */
    MQTTClient client;
    MQTTPacket_connectData options;
    MQTTConnackData data;
    Timer timer;
    IPStack ipstack;
    
    // 根据模糊输入设置参数
    memset(&client, 0, sizeof(MQTTClient));
    memset(&options, 0, sizeof(MQTTPacket_connectData));
    memset(&data, 0, sizeof(MQTTConnackData));
    memset(&timer, 0, sizeof(Timer));
    memset(&ipstack, 0, sizeof(IPStack));
    
    // 设置客户端参数
    client.buf_size = temp.buf_size > 0 ? temp.buf_size : 1024;
    client.buf = (unsigned char *)LOS_MemAlloc(m_aucSysMem0, client.buf_size);
    client.readbuf_size = 1024;
    client.readbuf = (unsigned char *)LOS_MemAlloc(m_aucSysMem0, client.readbuf_size);
    client.command_timeout_ms = temp.timeout_ms > 0 ? temp.timeout_ms : 5000;
    client.isconnected = 0;
    client.ipstack = &ipstack;
    
    // 设置选项
    options.keepAliveInterval = temp.keep_alive > 0 ? temp.keep_alive : 60;
    
    // 设置IP栈的mqttwrite函数
    ipstack.mqttwrite = NULL; // 设置为NULL模拟基本功能
    
    /* Execution (required, write based on actual situation) */
    printf("Testing MQTTConnectWithResults with timer_null=%d\n", temp.timer_null);
    
    // 关键测试：根据模糊输入决定是否传入NULL timer
    Timer *timer_ptr = temp.timer_null ? NULL : &timer;
    
    int result = test_MQTTConnectWithResults(&client, &options, &data, timer_ptr);
    
    printf("MQTTConnectWithResults returned: %d\n", result);
    
    // 清理内存
    if (client.buf != NULL) {
        LOS_MemFree(m_aucSysMem0, client.buf);
    }
    if (client.readbuf != NULL) {
        LOS_MemFree(m_aucSysMem0, client.readbuf);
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
