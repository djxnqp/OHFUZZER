import re
import sys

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
from subprocess import TimeoutExpired

#检查生成的驱动是否符合模板
def validate_c_template(c_code):
    """
    验证C代码是否符合指定的模糊测试模板
    返回值: (是否有效, 错误信息列表)
    """
    errors = []
    
    # 1. 检查头文件区域
    required_headers = [
        '#include "my_fuzz.h"',
        '#include "los_task.h"',
        '#include <string.h>',
        '#include "los_ramfs.h"',
        '#include "cJSON.h"',
        '#include <unistd.h>',
        '#include <crypt.h>',
        '#include <wchar.h>',
        '#include "los_memory.h"',
        '#include "los_sys.h"'
    ]
    
    # 提取所有#include行
    includes = re.findall(r'#include\s+["<].*?[">]', c_code)
    
    # 检查是否包含所有必需的头文件
    for header in required_headers:
        if header not in includes:
            errors.append(f"缺少必需的头文件: {header}")
    
    # 2. 检查宏定义
    if not re.search(r'#define\s+COVERAGE_DATA_BASE\s+0xE0000', c_code):
        errors.append("缺少必需的宏定义: #define COVERAGE_DATA_BASE 0xE0000")
    
    # 3. 检查全局变量
    if not re.search(r'uint32_t\s+FUZZ_INPUT_SIZE\s*;', c_code):
        errors.append("缺少必需的全局变量: uint32_t FUZZ_INPUT_SIZE;")
    
    # 4. 检查FuzzInput结构体
    if not re.search(r'typedef\s+struct\s*\{[^\}]*\}\s*FuzzInput\s*;', c_code, re.DOTALL):
        errors.append("缺少必需的FuzzInput结构体定义")
    
    # 5. 检查print_memory_pool_info函数
    if not re.search(
        r'__attribute__\(\(no_instrument_function\)\)\s+void\s+print_memory_pool_info\s*\(VOID\s*\*\s*pool\s*,\s*const\s+char\s*\*\s*pool_name\s*\)\s*\{',
        c_code
    ):
        errors.append("缺少print_memory_pool_info函数定义或定义格式不正确")
    
    # 6. 检查CreateFuzzTask函数
    if not re.search(
        r'__attribute__\(\(no_instrument_function\)\)\s+UINT32\s+CreateFuzzTask\s*\(VOID\)\s*\{',
        c_code
    ):
        errors.append("缺少CreateFuzzTask函数定义或定义格式不正确")
    
    # 检查CreateFuzzTask函数中是否包含必需的代码行
    if not re.search(r'memcpy\(&temp,\s*\(void\s*\*\)COVERAGE_DATA_BASE,\s*sizeof\(FuzzInput\)\);', c_code):
        errors.append("CreateFuzzTask函数中缺少必需的memcpy语句")
    
    # 检查是否有结束测试的代码
    if not re.search(r'FuzzInput\s*\*\s*fuzzInput\s*=\s*\(FuzzInput\s*\*\)COVERAGE_DATA_BASE;', c_code):
        errors.append("CreateFuzzTask函数中缺少FuzzInput指针定义")
    
    if not re.search(r'memset\(fuzzInput,\s*0,\s*sizeof\(FuzzInput\)\);', c_code):
        errors.append("CreateFuzzTask函数中缺少必需的memset语句")
    
    # 7. 检查fuzz_main函数
    expected_fuzz_main = r'__attribute__\(\(no_instrument_function\)\)\s+uint32_t\s+fuzz_main\s*\(void\)\s*\{[^}]*FUZZ_INPUT_SIZE\s*=\s*sizeof\(FuzzInput\);[^}]*while\s*\(\s*1\s*\)\s*\{[^}]*CreateFuzzTask\(\s*\);[^}]*print_memory_pool_info\(m_aucSysMem0,\s*"System Main Pool"\);[^}]*LOS_TaskDelay\(\s*1000\s*\);[^}]*\}[^}]*return\s+1\s*;[^}]*\}'
    
    if not re.search(expected_fuzz_main, c_code, re.DOTALL):
        errors.append("fuzz_main函数缺失或内容不符合要求")
    
    return len(errors) == 0, errors

# 定义全局历史对话列表，自动累积所有对话记录
global_history = []
def DoubaoRequest(prompt):
    # 声明使用全局变量（必须写，否则会被当成局部变量）
    global global_history
    num1 = 0
    while True:
        try:
            client = OpenAI(
                api_key="ca363394-7399-4fe6-b6af-056338f3b93e",
                base_url="https://ark.cn-beijing.volces.com/api/v3"
            )

            # 构造完整消息：系统提示 + 全局历史 + 当前用户输入
            system_msg = {
                "role": "system", 
                "content": "您是LiteOS模糊测试驱动生成方面的专家，能够根据用户提供的信息生成相应的模糊测试驱动"
            }
            messages = [system_msg] + global_history + [{"role": "user", "content": prompt}]

            print("----- standard request -----")
            completion = client.chat.completions.create(
                model="deepseek-v3-1-terminus",
                messages=messages,
                reasoning_effort="medium"
            )
            response_content = completion.choices[0].message.content
            
            # 直接更新全局历史：添加当前对话（用户输入+模型回复）
            global_history.append({"role": "user", "content": prompt})
            global_history.append({"role": "assistant", "content": response_content})
            
            # 只需返回模型回复（历史已存在全局变量中）
            return response_content
        
        except Exception as e:
            num1 += 1
            if num1 > 10:
                print("重试次数过多，请求失败")
                return None
            print(f"获取msg异常: {str(e)}")
            time.sleep(0.1)
            continue

# 可选：添加清空历史的函数（需要时调用）
def clear_history():
    global global_history
    global_history = []


def write_lines(lines: list[str], file_name: str = "text.txt"):
    """写入当前脚本目录下的 data/SA-Prompts/file_name"""
    # 当前脚本所在目录
    base = Path(__file__).parent
    target = base / "datasnew" / "SA-Prompts" / file_name
    target.parent.mkdir(parents=True, exist_ok=True)   # 自动建目录
    target.write_text("\n".join(lines), encoding="utf-8")
    print(f"已写入 {target.resolve()}")

#提取 c 代码
def extract_c_code(text):
    # 使用正则表达式匹配 ``` 包裹的内容，忽略代码语言标识
    pattern = r"```(?:\w+\n)?(.*?)```"
    code_blocks = re.findall(pattern, text, re.DOTALL)
    return code_blocks

#生成驱动
def generateFuzzDriver(prompt):
    a = DoubaoRequest(prompt)
    #print(a)
    #print(extract_c_code(a)[-1])
    return extract_c_code(a)[-1]
    #codes = extract_c_code(a.reasoning_content)
    #if len(codes) > 0:
    #    for  code in codes:
    #        print(code)
        #save_c_file(file_path.stem,codes[0]);


# def run_make_and_collect_output():
#     target_dir = r"D:\my1"
    
#     # 检查目录是否存在
#     if not os.path.isdir(target_dir):
#         return (-2, f"错误：目录不存在 - {target_dir}")  # 返回错误码和信息
    
#     cmd = ["make", "-j12"]
    
#     try:
#         result = subprocess.run(
#             cmd,
#             cwd=target_dir,
#             stdout=subprocess.PIPE,
#             stderr=subprocess.PIPE,
#             text=True,
#             encoding="gbk"
#         )
        
#         stdout_content = result.stdout
#         stderr_content = result.stderr
        
#         # 检查成功标志
#         if "LiteOS build successfully!" in stdout_content:
#             return (True, "success")  # 编译成功
        
#         # 检查失败标志
#         if "LiteOS build failed!" in stdout_content:
#             return (False, stderr_content)  # 编译失败，返回stderr
        
#         # 未找到任何标志的情况
#         return (False, stderr_content)
        
#     except FileNotFoundError:
#         return (False, "错误：未找到 make 命令，请确保已安装并添加到环境变量")
#     except Exception as e:
#         return (False, f"执行命令时出错：{str(e)}")




def run_make_and_collect_output():
    target_dir = r"D:\my1"
    
    # 检查目录是否存在
    if not os.path.isdir(target_dir):
        return (-2, f"错误：目录不存在 - {target_dir}")  # 返回错误码和信息
    
    cmd = ["make", "-j12"]
    
    try:
        # 移除 text=True 和 encoding="gbk"，用字节流读取（避免提前解码报错）
        result = subprocess.run(
            cmd,
            cwd=target_dir,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE
        )
        
        # 安全解码函数：优先UTF-8，失败用GBK，最后忽略错误（核心修复编码问题）
        def safe_decode(byte_data):
            if not byte_data:
                return ""
            try:
                return byte_data.decode("utf-8")
            except UnicodeDecodeError:
                return byte_data.decode("gbk", errors="ignore")
        
        # 解码输出（确保是字符串，不会为None）
        stdout_content = safe_decode(result.stdout)
        stderr_content = safe_decode(result.stderr)
        
        # 检查成功标志
        if "LiteOS build successfully!" in stdout_content:
            return (True, "success")  # 编译成功
        
        # 检查失败标志
        if "LiteOS build failed!" in stdout_content:
            return (False, stderr_content)  # 编译失败，返回stderr
        
        # 未找到任何标志的情况：返回stderr（确保是字符串）
        return (False, stderr_content or "未检测到明确编译结果，无错误输出")
        
    except FileNotFoundError:
        return (False, "错误：未找到 make 命令，请确保已安装并添加到环境变量")
    except Exception as e:
        # 确保异常返回时第二个参数是字符串（避免None）
        return (False, f"执行命令时出错：{str(e)}")

#读取某个文件夹下所有文件的内容
def read_all_txt_files(folder_path):
    """
    读取指定文件夹下所有txt文件的内容
    
    参数:
        folder_path: 文件夹路径
        
    返回:
        字典，键为文件名，值为文件内容
    """
    # 检查文件夹是否存在
    if not os.path.exists(folder_path):
        print(f"错误: 文件夹 '{folder_path}' 不存在")
        return {}
    
    # 检查是否是一个文件夹
    if not os.path.isdir(folder_path):
        print(f"错误: '{folder_path}' 不是一个文件夹")
        return {}
    
    txt_contents = {}
    
    # 遍历文件夹中的所有文件
    for filename in os.listdir(folder_path):
        # 检查文件是否以.txt结尾
        if filename.endswith('.txt'):
            file_path = os.path.join(folder_path, filename)
            
            # 确保是文件而不是子文件夹
            if os.path.isfile(file_path):
                try:
                    # 读取文件内容
                    with open(file_path, 'r', encoding='utf-8') as file:
                        content = file.read()
                        txt_contents[filename] = content
                        print(f"已读取文件: {filename}")
                except UnicodeDecodeError:
                    # 尝试其他编码
                    try:
                        with open(file_path, 'r', encoding='gbk') as file:
                            content = file.read()
                            txt_contents[filename] = content
                            print(f"已读取文件: {filename} (使用gbk编码)")
                    except Exception as e:
                        print(f"读取文件 {filename} 时出错: {str(e)}")
                except Exception as e:
                    print(f"读取文件 {filename} 时出错: {str(e)}") 
    return txt_contents


def write_lines(lines: list[str], file_name: str = "text.txt"):
    """写入当前脚本目录下的 data/SA-Prompts/file_name"""
    # 当前脚本所在目录
    base = Path(__file__).parent
    target = base / "datasnew" / "SA-Drivers" / file_name
    target.parent.mkdir(parents=True, exist_ok=True)   # 自动建目录
    target.write_text("".join(lines), encoding="utf-8")
    print(f"已写入 {target.resolve()}")



#生成代码包括修复
def codeGen(CFilename,CCode):
    trynum = 0
    #将代码保存到D:\my1\targets\realview-pbx-a9\os_adapt\my_fuzz.c
    file_path = r"D:\my1\targets\realview-pbx-a9\os_adapt\my_fuzz.c"

    with open(file_path, 'w', encoding='utf-8') as f:
        f.write(CCode)
    print(f"C代码已成功保存到：{file_path}")

    #编译和运行
    result_code, result_msg = run_make_and_collect_output()
    print(result_code, result_msg)
    if(not result_code):
        result = "代码编译存在如下错误,请返回修复好的代码.\n" + result_msg
        print("代码存在错误,进行修复")
        while True:
            if(trynum > 5):
                print("经过5次尝试不能修复驱动，放弃.")
                break

            CCode = generateFuzzDriver(result)
            is_valid, errors = validate_c_template(CCode)
            if is_valid:
                print("修复后的C代码符合模板要求,继续编译.")
                with open(file_path, 'w', encoding='utf-8') as f:
                    f.write(CCode)
                print(f"C代码已成功保存到：{file_path}")

                result_code, result_msg = run_make_and_collect_output()
                print(result_code, result_msg)
                if(result_code):
                    print("经过修复,C代码格式和语法都正确,已存储2!")  #存储起来CCode
                    write_lines([CCode,],CFilename)
                    break
                else:
                    result = "代码编译存在如下错误,请返回修复好的代码.\n" + result_msg
            else:
                print("C代码不符合模板要求,继续修复.")
                result = "代码格式存在如下错误，请返回修复好的代码.\n" + '\n'.join(errors)
            trynum = trynum + 1;
    else:
        print("C代码格式和语法都正确,已存储1!")
        write_lines([CCode,],CFilename)
        
        

currentNum = 0

num = 0
filterNum = 211
base = Path(__file__).parent
target = base / "datasnew" / "SA-Prompts" 
filecontents  = read_all_txt_files(target)
for key in filecontents.keys():
    currentNum = currentNum + 1
    print(f"当前要生成第{currentNum}驱动:{key}")
    if num < filterNum: 
        num = num + 1
        continue
    clear_history()                          #有新的提示词，要清空聊天历史     
    contenttemp = filecontents[key]
    CFilename =  os.path.splitext(key)[0] + ".c"
    CCode = generateFuzzDriver(contenttemp)
    is_valid, errors = validate_c_template(CCode)
    if not is_valid:
        print("C代码不符合模板要求,开始修复")
        result = '\n'.join(errors)
        #开始修复模板问题
        while True:
            CCode = generateFuzzDriver(result)
            is_valid, errors = validate_c_template(CCode)
            result = "代码格式存在如下错误，请返回修复好的代码.\n" + '\n'.join(errors)
            if is_valid:
                print("经过修复,C代码符合模板要求!")
                break
            else:
                print("C代码不符合模板要求,继续修复.")
    print("C代码符合模板要求!")
    codeGen(CFilename,CCode)
    

    #input()
