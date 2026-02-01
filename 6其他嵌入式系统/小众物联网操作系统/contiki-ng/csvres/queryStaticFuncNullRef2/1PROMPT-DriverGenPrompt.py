import subprocess
import re
import random,time
import csv
from pathlib import Path
import io
from collections import OrderedDict
from typing import List, Dict, Any
import os,re,time
from openai import OpenAI
import requests
import json,time
import tempfile
import subprocess
import os
from pathlib import Path
from zai import ZhipuAiClient
import json
import redis
from typing import Tuple, Optional, Any
import hashlib


BASE_PATH = r"D:/ubuntushare/system/system/contiki-ng/"


#从文件中提取相关代码
def get_code_slice(file_path: str, start_line: int, end_line: int) -> str:
    """
    读取 C 文件中 [start_line, end_line] 区间的代码（含两端）。
    行号从 1 开始计数；若 start_line == end_line 则只返回该行。
    失败时抛 IOError / ValueError，方便调用方捕获。
    """
    if start_line < 1 or end_line < start_line:
        raise ValueError("start_line 必须 ≥1，且 end_line ≥ start_line")
    
    with open(file_path, encoding="utf-8", errors="ignore") as f:
        # 用 enumerate 直接跳过前面无用的行，效率足够
        lines = []
        for cur, line in enumerate(f, 1):      # cur 从 1 开始
            if cur > end_line:                 # 已经读到结束行之后
                break
            if cur >= start_line:              # 进入目标区间
                lines.append(line.rstrip("\n") + "      //line " + str(cur))   # 去掉末尾换行，方便后期处理
        # 文件可能太短
        actual_lines = len(lines)
        needed = end_line - start_line + 1
        if actual_lines < needed:
            raise ValueError(
                f"文件只有 {start_line + actual_lines - 1} 行，"
                f"无法取到 {end_line} 行"
            )
    # 按原样拼接返回，调用方想加回车可自行 "\n".join
    return "\n".join(lines)

def tuple_to_redis(
    key: str,
    data: Tuple[Any, ...],
    store_type: str = "json",
    host: str = "localhost",
    port: int = 6379,
    password: Optional[str] = None,
    db: int = 0
) -> None:
    """
    将Python元组存储到Redis中（自动管理连接，用完关闭）
    
    参数:
        key: str - 存储的键名
        data: Tuple - 要存储的元组（需为可序列化类型）
        store_type: str - 存储方式，可选"json"（默认，支持复杂结构）或"list"（适合简单元组）
        host: str - Redis服务器地址（默认localhost）
        port: int - Redis端口（默认6379）
        password: Optional[str] - Redis密码（默认None）
        db: int - 数据库编号（默认0）
    
    异常:
        TypeError: 当data不是元组时抛出
        ValueError: 当store_type不合法或序列化失败时抛出
        redis.exceptions.RedisError: 连接或操作Redis失败时抛出
    """
    if not isinstance(data, tuple):
        raise TypeError("参数data必须是元组类型")
    
    # 创建Redis连接
    r = redis.Redis(
        host=host,
        port=port,
        password=password,
        db=db,
        decode_responses=False  # 保持bytes类型，内部处理解码
    )
    
    try:
        if store_type == "json":
            # 复杂元组：JSON序列化
            try:
                json_str = json.dumps(data, ensure_ascii=False)
                r.set(key, json_str)
            except Exception as e:
                raise ValueError(f"JSON序列化失败: {str(e)}")
        
        elif store_type == "list":
            # 简单元组：Redis List类型
            r.delete(key)  # 先清空已有数据
            for item in data:
                try:
                    item_str = str(item)
                    r.rpush(key, item_str)
                except Exception as e:
                    raise ValueError(f"元素转换为字符串失败: {str(e)}")
        
        else:
            raise ValueError("store_type必须是'json'或'list'")
    
    finally:
        # 确保连接关闭
        r.close()


def redis_to_tuple(
    key: str,
    store_type: str = "json",
    host: str = "localhost",
    port: int = 6379,
    password: Optional[str] = None,
    db: int = 0
) -> Optional[Tuple[Any, ...]]:
    """
    从Redis中读取元组数据（自动管理连接，用完关闭）
    
    参数:
        key: str - 要读取的键名
        store_type: str - 存储方式（需与存储时一致），可选"json"或"list"
        host: str - Redis服务器地址（默认localhost）
        port: int - Redis端口（默认6379）
        password: Optional[str] - Redis密码（默认None）
        db: int - 数据库编号（默认0）
    
    返回:
        Optional[Tuple] - 读取到的元组（键不存在时返回None）
    
    异常:
        ValueError: 当store_type不合法或反序列化失败时抛出
        redis.exceptions.RedisError: 连接或操作Redis失败时抛出
    """
    # 创建Redis连接
    r = redis.Redis(
        host=host,
        port=port,
        password=password,
        db=db,
        decode_responses=False
    )
    
    try:
        if store_type == "json":
            json_str = r.get(key)
            if not json_str:
                return None
            try:
                return tuple(json.loads(json_str))
            except Exception as e:
                raise ValueError(f"JSON反序列化失败: {str(e)}")
        
        elif store_type == "list":
            list_data = r.lrange(key, 0, -1)  # 获取所有元素
            if not list_data:
                return None
            
            result = []
            for item_bytes in list_data:
                item_str = item_bytes.decode("utf-8")
                # 还原原始类型
                if item_str.lower() == "true":
                    result.append(True)
                elif item_str.lower() == "false":
                    result.append(False)
                elif item_str.lower() == "none":
                    result.append(None)
                else:
                    try:
                        result.append(int(item_str))
                    except ValueError:
                        try:
                            result.append(float(item_str))
                        except ValueError:
                            result.append(item_str)
            return tuple(result)
        
        else:
            raise ValueError("store_type必须是'json'或'list'")
    
    finally:
        # 确保连接关闭
        r.close()


#提取 c 代码
def extract_c_code(text):
    # 使用正则表达式匹配 ``` 包裹的内容，忽略代码语言标识
    pattern = r"```(?:\w+\n)?(.*?)```"
    code_blocks = re.findall(pattern, text, re.DOTALL)
    return code_blocks


def DoubaoRequest(prompt):
    num1 = 0;
    while True:
        try:
            client = OpenAI(
                api_key = "ca363394-7399-4fe6-b6af-056338f3b93e",
                base_url = "https://ark.cn-beijing.volces.com/api/v3"
            )

            # Non-streaming:
            print("----- standard request -----")
            completion = client.chat.completions.create(
                model = "doubao-seed-1-6-lite-251015",  # your model endpoint ID
                messages = [
                    {"role": "system", "content": "你是一位C语言程序漏洞研判专家，能够根据用户提供的潜在漏洞描述判断给定函数指定行是否存在漏洞"},
                    {"role": "user", "content": prompt},
                ],
                reasoning_effort="medium"
            )
            return completion.choices[0].message.content;
        except:
            num1 = num1 + 1
            if(num1 > 10):
                return None;
            print("获取msg异常")
            time.sleep(0.1)
            continue
def write_lines(lines: list[str], file_name: str = "text.txt"):
    """写入当前脚本目录下的 data/SA-Prompts/file_name"""
    # 当前脚本所在目录
    base = Path(__file__).parent
    target = base / "datasnew" / "SA-Prompts" / file_name
    target.parent.mkdir(parents=True, exist_ok=True)   # 自动建目录
    target.write_text("\n".join(lines), encoding="utf-8")
    print(f"已写入 {target.resolve()}")


#生成驱动
def generateFuzzDriverAndGenerte(prompt):
    a = DoubaoRequest(prompt)
    print(a)
    return a
    #codes = extract_c_code(a.reasoning_content)
    #if len(codes) > 0:
    #    for  code in codes:
    #        print(code)
        #save_c_file(file_path.stem,codes[0]);

#csv文件去重
def open_dedup_csv_reader(
    file_path: str,
    exclude_cols: List[str],
    delimiter: str = ',',
    encoding: str = 'utf-8'
) -> csv.DictReader:
    """
    打开 CSV 文件，排除 exclude_cols 后对其余列去重（保留首次出现行）。
    返回新的 csv.DictReader，键名与 csv.DictReader 解析结果完全一致，
    可安全地使用 row['malloc']、row['caller_headerfile'] 等访问。
    """
    with open(file_path, newline='', encoding=encoding) as f:
        # 让 csv 自己解析第一行，得到“官方”键名（引号已去掉）
        reader = csv.DictReader(f, delimiter=delimiter)
        official_fieldnames = reader.fieldnames        # 例如 ['malloc', 'unsafe_info', ...]
        # 去重
        seen = OrderedDict()
        for row in reader:
            key = tuple(row[c] for c in official_fieldnames if c not in exclude_cols)
            if key not in seen:
                seen[key] = row

    # 写回内存，用官方键名
    output = io.StringIO()
    writer = csv.DictWriter(output, fieldnames=official_fieldnames, delimiter=delimiter)
    writer.writeheader()
    writer.writerows(seen.values())
    output.seek(0)
    return csv.DictReader(output, delimiter=delimiter)


def calc_str_hash(input_str, algorithm="sha256", encoding="utf-8"):
    """
    计算字符串的哈希值
    :param input_str: 输入字符串
    :param algorithm: 哈希算法（支持 md5/sha1/sha224/sha256/sha384/sha512/blake2b/blake2s）
    :param encoding: 字符串编码（默认 utf-8）
    :return: 十六进制哈希字符串
    """
    # 验证算法有效性
    if algorithm not in hashlib.algorithms_available:
        raise ValueError(f"不支持的算法：{algorithm}，可用算法：{sorted(hashlib.algorithms_available)}")
    
    # 1. 创建哈希对象
    hash_obj = hashlib.new(algorithm)
    # 2. 更新字节流（字符串需先编码）
    hash_obj.update(input_str.encode(encoding))
    # 3. 获取十六进制哈希值（也可用 digest() 获取字节流）
    return hash_obj.hexdigest()


#1.验证非静态函数内存泄漏
def queryNotFreeMalloc2_notstatic():
    global BASE_PATH
    path = r"C:\Users\36132\Desktop\信工所研究\liteOS文档\dadapreprogress\6其他嵌入式系统\小众物联网操作系统\contiki-ng\csvres\queryStaticFuncNullRef2.csv"          # 文件路径
    # dedup_reader = open_dedup_csv_reader(
    #     path,
    #     exclude_cols=["col4"]          # 可传多列，如 ["col4", "func_info"] 除过这些列，进行去重
    # )
    dedup_reader = None
    f = open(path, newline='', encoding='utf-8') 
    # 让 csv 自己解析第一行，得到“官方”键名（引号已去掉）
    dedup_reader = csv.DictReader(f, delimiter=',')
    for row in dedup_reader:
        caller_headerfile = row["caller_headerfile"].rsplit('/', 1)[-1] 
        caller_func_info = row["first_func_info"]
        caller_func_block_start_line = row["first_func_block_start_line"]
        caller_func_block_end_line = row["first_func_block_end_line"]
        caller_func_path = row["first_func_path"]
        notStaticFunc_CallPoint = row["notStaticFunc_CallPoint"]
        staticMethod_func_info = row["staticMethod_func_info"]
        staticMethod_func_block_start_line = row["staticMethod_func_block_start_line"]
        staticMethod_func_block_end_line = row["staticMethod_func_block_end_line"]
        static_func_path = row["staticMethod_func_path"]
        focusLine = row["focusLine"]
        unsafe_info = row["bug_info"]


        caller_func_content = get_code_slice(BASE_PATH + caller_func_path,int(caller_func_block_start_line), int(caller_func_block_end_line))
        staticMethod_func_content = get_code_slice(BASE_PATH + static_func_path,int(staticMethod_func_block_start_line), int(staticMethod_func_block_end_line))
    
        
        prompt = f'''
你是一位C语言程序漏洞研判专家，能够根据潜在漏洞的描述（如下所示）判断给定函数指定行是否存在漏洞。如果存在漏洞，请返回“有漏洞”。如果不存在漏洞，只需返回“无漏洞”，无需添加任何其他内容。
[被测函数定义]
{staticMethod_func_info}
{staticMethod_func_content}
此函数可能存在的漏洞:{unsafe_info}
[调用函数定义]
{caller_func_info}
{caller_func_content}
调用函数在第{notStaticFunc_CallPoint}行调用了被测函数

[潜在漏洞描述]
调用函数在第{notStaticFunc_CallPoint}行调用了被测函数后，可能会触发被测函数的潜在漏洞:{unsafe_info}.其中,静态方法(被测函数)解引用所在的行为第{focusLine}行.

你只需要关注潜在漏洞描述中指定行是否存在漏洞(重点是判断是否能够通过调用函数触发被测函数的潜在漏洞)，如果存在漏洞，请返回“有漏洞”,如果不存在漏洞，只需返回“无漏洞”,不需要关注其他行，否则后果很严重。
'''
        print(prompt)
        #input()
        #判断是否存在漏洞
        vres = generateFuzzDriverAndGenerte(prompt)
        #print(vres)
        #input()
        #vres = "有漏洞"
        if "无漏洞" not in vres: #不存在漏洞开始封装提示词
            prompt1 = f'''
你是一位C语言模糊测试驱动程序生成专家，能够根据漏洞的描述（如下所示）生成用于验证相应漏洞的驱动程序(重点是生成下面调用函数的驱动，间接测试被测函数)，请返回生成的C语言模糊测试驱动程序，你的返回只包含c程序，不包含任何其他内容，否则后果很严重。
[被测函数定义]
{staticMethod_func_info}
{staticMethod_func_content}
此函数可能存在的漏洞:{unsafe_info}
[调用函数定义]
{caller_func_info}
{caller_func_content}
调用函数在第{notStaticFunc_CallPoint}行调用了被测函数
[潜在漏洞描述]
调用函数在第{notStaticFunc_CallPoint}行调用了被测函数后，可能会触发被测函数的潜在漏洞:{unsafe_info}.其中,静态方法(被测函数)解引用所在的行为第{focusLine}行.
[注意事项]
生成的验证漏洞程序只需要关注潜在漏洞描述中指定行是否存在漏洞(重点是生成调用函数的驱动，用于判断是否能够通过调用函数触发被调用函数的潜在漏洞)，不需要关注其他行，否则后果很严重。
[调用函数的头文件]
{caller_headerfile}
[模糊测试驱动模板]
为了将生成的模糊测试驱动程序集成到 LiteOS 项目中并成功编译，生成的模糊测试驱动程序模板如下：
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
typedef struct {{
   ...        
}} FuzzInput;


/*****************************Fuzzing Specific Implementation (Write one or more functions based on the actual situation (must have __attribute__((no_instrument_function))), must have functions UINT32 CreateFuzzTask(VOID) and void print_memory_pool_info(VOID *pool, const char *pool_name), as defined below)********************************/

/*Return the function `void print_memory_pool_info(VOID *pool, const char *pool_name)` without making any modifications or optimizations, and return it as it is.*/
__attribute__((no_instrument_function))
void print_memory_pool_info(VOID *pool, const char *pool_name)
{{
    UINT32 ret;
    LOS_MEM_POOL_STATUS status = {{0}};
    
    if (pool == NULL) {{
        pool = m_aucSysMem0; 
    }}
    
    ret = LOS_MemInfoGet(pool, &status);
    if (ret != LOS_OK) {{
        printf("Get memory info failed for pool %s\\n", pool_name);
        return;
    }}
    
    printf("=== Memory Pool: %s ===\\n", pool_name);
    printf("Total Used Size:    %u bytes\\n", status.uwTotalUsedSize);
    printf("Total Free Size:    %u bytes\\n", status.uwTotalFreeSize);
    printf("Max Free Node Size: %u bytes\\n", status.uwMaxFreeNodeSize);
    printf("Used Node Number:   %u\\n", status.uwUsedNodeNum);
    printf("Free Node Number:   %u\\n", status.uwFreeNodeNum);
    
    UINT32 totalSize = status.uwTotalUsedSize + status.uwTotalFreeSize;
    if (totalSize > 0) {{
        printf("Memory Usage:       %.2f%%\\n", 
               (float)status.uwTotalUsedSize * 100 / totalSize);
    }}
    
#ifdef LOSCFG_MEM_TASK_STAT
    printf("Usage Water Line:   %u bytes\\n", status.uwUsageWaterLine);
#endif
    printf("\\n");
}}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{{
    /* Local variable definition (optional) */
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    ...
    /* Parameter initialization (usually present, write based on actual situation) */
    ...
    
    /* Execution (required, write based on actual situation) */
    ...

    /*At any time when ending, the following two lines of code must be executed to notify the test case generator that the current test has ended*/
    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    memset(fuzzInput, 0, sizeof(FuzzInput));
    return LOS_OK;
}}

/*****************************Entry Function (This must be present, and the code must be as follows, without any changes)********************************/
__attribute__((no_instrument_function))
uint32_t fuzz_main(void)
{{
   FUZZ_INPUT_SIZE = sizeof(FuzzInput);   
   while (1) {{
        CreateFuzzTask();
        print_memory_pool_info(m_aucSysMem0, "System Main Pool");
        LOS_TaskDelay(1000);      
   }}
   return 1;
}}

[示例代码如下]
下面的示例是测试LOS_TaskCreate函数的模糊测试驱动
/*****************************Header File Area (Generally required, all the following header files are included)***************************************/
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
#define MAX_TASK_NAME_LEN  16
#define RAMFS_PATH1 "/ramfs"
#define RAMFS_SIZE1 (2 * 102400000)

/*****************************Global Variable Definition Area (Optional)********************************/
uint32_t FUZZ_INPUT_SIZE;// (This line of code must be present)

/*****************************Fuzzing Test Input Structure (This must be present, and the structure name must be FuzzInput)********************************/
typedef struct {{
    UINT32 taskId;          
    UINT32 stackSize;       
    UINT16 taskPriority;    
    UINT32 *stackAddr;      
    CHAR *taskName;         
    UINT32 nameLen;        
    VOID *taskArgs;         
}} FuzzInput;



/*****************************Fuzzing Specific Implementation (Write one or more functions based on the actual situation (must have __attribute__((no_instrument_function))), must have functions UINT32 CreateFuzzTask(VOID) and void print_memory_pool_info(VOID *pool, const char *pool_name), as defined below)********************************/

/*Return the function `void print_memory_pool_info(VOID *pool, const char *pool_name)` without making any modifications or optimizations, and return it as it is.*/
__attribute__((no_instrument_function))
void print_memory_pool_info(VOID *pool, const char *pool_name)
{{
    UINT32 ret;
    LOS_MEM_POOL_STATUS status = {{0}};
    
    if (pool == NULL) {{
        pool = m_aucSysMem0; 
    }}
    
    ret = LOS_MemInfoGet(pool, &status);
    if (ret != LOS_OK) {{
        printf("Get memory info failed for pool %s\\n", pool_name);
        return;
    }}
    
    printf("=== Memory Pool: %s ===\\n", pool_name);
    printf("Total Used Size:    %u bytes\\n", status.uwTotalUsedSize);
    printf("Total Free Size:    %u bytes\\n", status.uwTotalFreeSize);
    printf("Max Free Node Size: %u bytes\\n", status.uwMaxFreeNodeSize);
    printf("Used Node Number:   %u\\n", status.uwUsedNodeNum);
    printf("Free Node Number:   %u\\n", status.uwFreeNodeNum);
    
    UINT32 totalSize = status.uwTotalUsedSize + status.uwTotalFreeSize;
    if (totalSize > 0) {{
        printf("Memory Usage:       %.2f%%\\n", 
               (float)status.uwTotalUsedSize * 100 / totalSize);
    }}
    
#ifdef LOSCFG_MEM_TASK_STAT
    printf("Usage Water Line:   %u bytes\\n", status.uwUsageWaterLine);
#endif
    printf("\\n");
}}

__attribute__((no_instrument_function))
static VOID *FuzzTaskEntry(UINT32 arg)
{{ 
    FuzzInput *config = (FuzzInput *)arg;
    
    if (config != NULL) {{
        printf("FuzzTask[%s] testing...\\n", config->taskName ? config->taskName : "unknown");
        
        for (int i = 0; i < 3; i++) {{
            printf("Fuzzing iteration %d\\n", i);
            LOS_TaskDelay(300);  
        }}
        
        printf("FuzzTask[%s] completed, self-deleting...\\n", config->taskName ? config->taskName : "unknown");
    }}
    
    LOS_TaskDelete(LOS_CurTaskIDGet());
    /*At any time when ending, the following two lines of code must be executed to notify the test case generator that the current test has ended*/
    FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
    memset(fuzzInput, 0, sizeof(FuzzInput));
    
    return NULL;
}}

__attribute__((no_instrument_function))
UINT32 CreateFuzzTask(VOID)
{{
    /* Local variable definition (optional) */
    UINT32 ret;
    TSK_INIT_PARAM_S taskParam = {0};
    static FuzzInput temp;  
    
    /* Extract the test case from shared memory (This line of code must be present and cannot be changed) */
    memcpy(&temp, (void *)COVERAGE_DATA_BASE, sizeof(FuzzInput));

    /* If no test case is generated, return (required code must be present, write based on actual situation) */
    if(temp.taskId == 0 && temp.stackSize == 0)
    {{
        return 0;
    }}
    
    /* Parameter initialization (usually present, write based on actual situation) */
    CHAR taskName[MAX_TASK_NAME_LEN] = "FuzzTask";
    if (temp.taskName != NULL && temp.nameLen > 0) {{
        UINT32 copyLen = (temp.nameLen < MAX_TASK_NAME_LEN - 1) ? temp.nameLen : MAX_TASK_NAME_LEN - 1;
        memcpy(taskName, temp.taskName, copyLen);
        taskName[copyLen] = '\0';
    }}
    printf("Fuzz task created: %s (ID: %u)\\n", taskName, temp.taskId);

    taskParam.pfnTaskEntry = (TSK_ENTRY_FUNC)FuzzTaskEntry;
    taskParam.usTaskPrio = temp.taskPriority;
    taskParam.pArgs = (VOID *)&temp; 
    taskParam.uwStackSize = temp.stackSize;
    taskParam.pcName = taskName;
    taskParam.uwResved = LOS_TASK_STATUS_DETACHED; 
    
    /* Execution (required, write based on actual situation) */
    ret = LOS_TaskCreate(&temp.taskId, &taskParam);
    if (ret != LOS_OK) {{
        printf("Create fuzz task failed: 0x%X\\n", ret);
        /*At any time when ending, the following two lines of code must be executed to notify the test case generator that the current test has ended*/
        FuzzInput *fuzzInput = (FuzzInput *)COVERAGE_DATA_BASE;
        memset(fuzzInput, 0, sizeof(FuzzInput));

        return ret;
    }}
    return LOS_OK;
}}

/*****************************Entry Function (This must be present, and the code must be as follows, without any changes)********************************/
__attribute__((no_instrument_function))
uint32_t fuzz_main(void)
{{
   FUZZ_INPUT_SIZE = sizeof(FuzzInput);   
   while (1){{
        CreateFuzzTask();
        print_memory_pool_info(m_aucSysMem0, "System Main Pool");
        LOS_TaskDelay(1000);      
   }}
   return 1;
}}


            ''' 
            #print(prompt1)
            #input()

            test_str = unsafe_info + caller_func_info + caller_func_path + caller_headerfile + staticMethod_func_info + str(focusLine) + str(notStaticFunc_CallPoint) + caller_func_content + staticMethod_func_content
            test_str = calc_str_hash(test_str, "md5")
            #print(prompt1)
            keyTemp = os.path.splitext(os.path.basename(caller_func_path))[0] + "_"+ str(caller_func_block_start_line) + "_" + str(caller_func_block_end_line) + "_" + str(notStaticFunc_CallPoint) + "_" + str(focusLine) + "_" + test_str
            write_lines([prompt1,],keyTemp + ".txt")  #将可疑漏洞驱动生成提示词放在提示词里面
            
            #将相关数据存储到redis里面，后面再用
            complex_tuple = (os.path.basename(caller_func_path),int(caller_func_block_start_line),int(caller_func_block_end_line),int(notStaticFunc_CallPoint),int(staticMethod_func_block_start_line),int(staticMethod_func_block_end_line),int(focusLine),caller_func_path,caller_func_info + "\n" + caller_func_content,staticMethod_func_info + "\n" + staticMethod_func_content,os.path.basename(static_func_path))
            tuple_to_redis(
                key=keyTemp,
                data=complex_tuple,
                store_type="json"
                # 如需连接远程Redis，可添加参数：host="192.168.1.100", password="xxx"
            )
        else:
            print(vres)
        
        #input()


    # 使用示例
if __name__ == "__main__":
    queryNotFreeMalloc2_notstatic()
    # while(True):
    #     sourcecodelist,startLineList,endLineList,focusPoint,notStaticFuncCallPoint = queryNotFreeMalloc2_static()       #从CSV里面获取想要的数据
    #     prompt  = getPrompt(sourcecodelist,startLineList,endLineList,focusPoint,notStaticFuncCallPoint)                 #生成提示词
    #     generateFuzzDriverAndGenerte(prompt)  #生成驱动(这个地方需要进行编译和修复,直到最后生成bin文件)
    #     fuzzLoop()
    #     time.sleep(3.5)
