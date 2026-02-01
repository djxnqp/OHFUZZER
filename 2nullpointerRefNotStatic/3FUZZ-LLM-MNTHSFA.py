import csv
from pathlib import Path
import io
from collections import OrderedDict
from typing import List, Dict, Any
import os,re,time
from openai import OpenAI
import requests
import json
import tempfile
import subprocess
from pathlib import Path
from zai import ZhipuAiClient
import redis
from typing import Tuple, Optional, Any
import re
import sys
import socket
import threading  # 导入线程模块
import random  # 新增这行导入语句
import math
#获取测试日志

HOST = 'localhost'
PORT = 1235
LOGDATA = ""
RECONNECT_DELAY = 1  # 重连间隔（秒），可根据需求调整


def listen_serial():
    global LOGDATA
    while True:  # 外层循环：负责重连逻辑
        try:
            # 尝试建立连接
            with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
                print(f"尝试连接到 {HOST}:{PORT}...")
                s.connect((HOST, PORT))  # 连接服务器（若失败会抛出异常）
                print(f"已成功连接到 {HOST}:{PORT}，开始接收数据...")
                
                # 内层循环：连接成功后持续接收数据
                while True:
                    data = s.recv(1024)
                    if not data:  # 连接被主动断开
                        print("连接已断开，准备重连...")
                        break  # 退出内层循环，回到外层循环尝试重连
                    # 处理接收的数据
                    received = data.decode('utf-8', errors='ignore')
                    LOGDATA += received
                    # 可选：打印实时数据
                    # print(f"接收数据：{received}", end='')
        
        except Exception as e:  # 捕获所有连接/接收过程中的异常（如连接拒绝、超时等）
            print(f"连接/接收失败：{e}，{RECONNECT_DELAY}秒后重试...")
        
        # 重连前等待一段时间（避免频繁重试消耗资源）
        time.sleep(RECONNECT_DELAY)

def clearLog():
    global LOGDATA
    LOGDATA = ""



# 利用deepseek进行参数变异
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
                "content": "您是模糊测试参数生成专家，能够根据用户提供的信息生成相应模糊测试驱动的所需参数，使其能够到达目标"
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
    target = base / "datasnew2" / "SA-Prompts" / file_name
    target.parent.mkdir(parents=True, exist_ok=True)   # 自动建目录
    target.write_text("\n".join(lines), encoding="utf-8")
    print(f"已写入 {target.resolve()}")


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




def remove_leading_zeros(hex_str):
    """删除十六进制字符串前面多余的0，但保留0x前缀和至少一位数字"""
    if hex_str.startswith('0x'):
        digits = hex_str[2:]
        cleaned = digits.lstrip('0')
        if not cleaned:
            cleaned = '0'
        return '0x' + cleaned
    return hex_str

def generate_random_hex_data(size):
    """生成指定长度的随机十六进制数据"""
    # 每个32位字是4字节，所以需要生成 size/4 个随机数
    num_words = (size + 3) // 4  # 向上取整
    random_data = []
    for _ in range(num_words):
        # 生成32位随机数
        random_value = random.randint(0, 0xFFFFFFFF)
        # random_value = 0;
        random_data.append(f"0x{random_value:08x}")
    return random_data


def write_random_data_to_memory(fuzzInputSize):
    """生成随机数据并写入内存地址 0xE0000"""
    # 生成随机数据
    random_data = generate_random_hex_data(fuzzInputSize)
    
    # 构建GDB命令
    gdb_commands = [
        'target remote :1234',
        'set architecture arm',
        'set confirm off',
        'set print elements 0'
    ]
    
    # 写入随机数据到 0xE0000
    for i, data in enumerate(random_data):
        address = f"0x{0xE0000 + i * 4:08x}"  # 每个32位字占4字节
        gdb_commands.append(f'set *(unsigned int *)({address}) = {data}')
    
    gdb_commands.extend(['detach', 'quit'])
    
    # 构建完整的GDB命令
    cmd = ['arm-none-eabi-gdb.exe', '-q']
    for gdb_cmd in gdb_commands:
        cmd.extend(['-ex', gdb_cmd])
    
    print(f"生成 {len(random_data)} 个随机字 (共 {fuzzInputSize} 字节) 写入 0xE0000")
    print(f"随机数据示例: {random_data[:3]}...")  # 显示前3个数据
    
    try:
        result = subprocess.run(cmd, capture_output=True, text=True, timeout=30)
        if result.returncode == 0:
            print("随机数据写入成功")
            return True
        else:
            print(f"GDB命令执行失败: {result.stderr}")
            return False
    except Exception as e:
        print(f"执行GDB命令失败: {e}")
        return False





def parse_gdb_memory_data():
    # 执行GDB命令
    cmd = [
        'arm-none-eabi-gdb.exe',
        '-ex', 'target remote :1234',
        'set architecture arm',
        '-ex', 'set confirm off',
        '-ex', 'set print elements 0',
        '-ex', 'x/2000xw 0xF0000',
        '-ex', 'detach',
        '-ex', 'quit'
    ]
    
    try:
        result = subprocess.run(cmd, capture_output=True, text=True, timeout=30)
        output = result.stdout
    except Exception as e:
        print(f"执行GDB命令失败: {e}")
        return {}
    
    # 提取所有0xf开头的行
    lines = []
    for line in output.split('\n'):
        if line.strip().startswith('0xf'):
            lines.append(line.strip())
    
    if not lines:
        print("未找到0xf开头的数据行")
        return {}
    
    # 解析所有数据
    all_data = []
    for line in lines:
        hex_values = re.findall(r'0x[0-9a-fA-F]+', line)
        if hex_values:
            data_values = hex_values[1:]
            all_data.extend(data_values)
    
    if len(all_data) < 7:
        print("数据不足")
        return {}
    
    # 转换为字典格式
    coverage_dict = {}
    
    # 解析基本字段
    coverage_dict = {
        'structSize': int(all_data[0], 16),
        'fuzzInputSize': int(all_data[1], 16),
        'timestamp': int(all_data[2], 16),
        'covered_func_count': int(all_data[3], 16),
        'total_func_calls': int(all_data[4], 16),
        'edge_count': int(all_data[5], 16),
        'total_edge_calls': int(all_data[6], 16),
        'all_edges': []
    }
    
    print(f"解析到基础数据:")
    print(f"  structSize: {coverage_dict['structSize']} (0x{coverage_dict['structSize']:x})")
    print(f"  fuzzInputSize: {coverage_dict['fuzzInputSize']} (0x{coverage_dict['fuzzInputSize']:x})")
    print(f"  edge_count: {coverage_dict['edge_count']} (0x{coverage_dict['edge_count']:x})")
    
    # 解析边信息
    edge_data_start = 7
    actual_edge_count = 0
    
    for i in range(0, len(all_data) - edge_data_start, 3):
        if i + 2 >= len(all_data):
            break
            
        start_index = edge_data_start + i
        caller = all_data[start_index]
        callee = all_data[start_index + 1]
        count = all_data[start_index + 2]
        
        if caller == '0x00000000' or callee == '0x00000000':
            print(f"在位置 {start_index} 遇到空地址，停止解析")
            break
        
        cleaned_caller = remove_leading_zeros(caller)
        cleaned_callee = remove_leading_zeros(callee)
        
        edge_info = {
            'caller': cleaned_caller,
            'callee': cleaned_callee,
            'count': int(count, 16)
        }
        coverage_dict['all_edges'].append(edge_info)
        actual_edge_count += 1
    
    print(f"实际解析边数量: {actual_edge_count}")
    
    return coverage_dict



def parse_gdb_memory_fuzz_data():
    # 执行GDB命令
    cmd = [
        'arm-none-eabi-gdb.exe',
        '-ex', 'target remote :1234',
        'set architecture arm',
        '-ex', 'set confirm off',
        '-ex', 'set print elements 0',
        '-ex', 'x/4xw 0xE0000',
        '-ex', 'detach',
        '-ex', 'quit'
    ]
    
    try:
        result = subprocess.run(cmd, capture_output=True, text=True, timeout=30)
        output = result.stdout
    except Exception as e:
        print(f"执行GDB命令失败: {e}")
        return {}
    
    # 提取所有0xf开头的行
    lines = []
    for line in output.split('\n'):
        if line.strip().startswith('0xe'):
            lines.append(line.strip())
    
    if not lines:
        print("未找到0xf开头的数据行")
        return {}
    
    # 解析所有数据
    all_data = []
    for line in lines:
        hex_values = re.findall(r'0x[0-9a-fA-F]+', line)
        if hex_values:
            data_values = hex_values[1:]
            all_data.extend(data_values)
  
    # 转换为字典格式
    coverage_dict = {}
    
    # 解析基本字段
    coverage_dict = {
        'taskId': int(all_data[0], 16),
        'stackSize': int(all_data[1], 16),
        'data3': int(all_data[2], 16),
        'data4': int(all_data[2], 16)
    }
    
    return coverage_dict


def print_coverage_data(coverage_dict):
    """打印解析的覆盖率数据"""
    if not coverage_dict:
        print("无有效数据")
        return
    
    print("\n=== 覆盖率数据 ===")
    print(f"structSize: {coverage_dict.get('structSize', 'N/A')}")
    print(f"fuzzInputSize: {coverage_dict.get('fuzzInputSize', 'N/A')}")
    print(f"timestamp: {coverage_dict.get('timestamp', 'N/A')}")
    print(f"covered_func_count: {coverage_dict.get('covered_func_count', 'N/A')}")
    print(f"total_func_calls: {coverage_dict.get('total_func_calls', 'N/A')}")
    print(f"edge_count: {coverage_dict.get('edge_count', 'N/A')}")
    print(f"total_edge_calls: {coverage_dict.get('total_edge_calls', 'N/A')}")
    
    print(f"\n=== 边信息 (前5个) ===")
    edges = coverage_dict.get('all_edges', [])
    for i, edge in enumerate(edges[:5]):
        print(f"all_edges[{i}].caller: {edge['caller']}, "
              f"all_edges[{i}].callee: {edge['callee']}, "
              f"all_edges[{i}].count: {edge['count']}")
    
    if len(edges) > 5:
        print(f"... 还有 {int(coverage_dict.get('edge_count', 'N/A')) - 5} 个边信息")


###############qemu管理########################
import subprocess, uuid
import re

title = f"QEMU_123"
def start_qemu(isTest="-S"):
    global title
    qemu = (r' qemu-system-arm -machine realview-pbx-a9 -smp 4 -m 512M '
            r' -kernel D:\my1\out\realview-pbx-a9\Huawei_LiteOS.bin -nographic '
            r' -monitor telnet:127.0.0.1:5555,server,nowait -gdb tcp::1234 '  + isTest + ' '
            r' -serial tcp::1235,server,nowait ')
    subprocess.Popen(f'start "{title}" cmd /S /K "{qemu}"', shell=True)
    return title

#-serial tcp::1235,server,nowait
def kill_port(port: int):
    """杀掉占用指定 TCP 端口的进程"""
    try:
        # 获取监听该端口的 PID
        out = subprocess.check_output(
            f"netstat -ano | findstr :{port} | findstr LISTENING",
            shell=True, stderr=subprocess.STDOUT
        ).decode()
    except subprocess.CalledProcessError:
        # 没找到监听记录
        return

    pids = {m.group(1) for m in re.finditer(r"LISTENING\s+(\d+)", out)}
    for pid in pids:
        subprocess.run(f"taskkill /PID {pid} /T /F", shell=True)
        print(f"[-] 已杀掉端口 {port} 的进程 PID={pid}")

def stop_qemu():
    global title
    # 1. 先关端口
    for p in (5555, 1234, 1235):
        kill_port(p)

    # 2. 再关窗口
    subprocess.run(f'taskkill /FI "WindowTitle eq {title}" /T /F', shell=True)
    print(f"[-] 已关闭窗口 {title}")

def restart_qemu(status):
    stop_qemu()
    time.sleep(0.1)
    start_qemu(status)
    time.sleep(8)

#######################################


##################断点管理#####################

import re, sys, time,pexpect

from pexpect.popen_spawn import PopenSpawn   # Windows 必备

REMOTE = 'localhost:1234'
ELF    = r'D:/my1/out/realview-pbx-a9/Huawei_LiteOS.elf'

def peek_and_expect(gdb, pattern_list, timeout):
    """
    先打印原始输出，再 expect；
    返回 (idx, match_object, text_before_match)
    """
    # 1. 把缓冲区里已有内容全读出来
    try:
        raw = gdb.read_nonblocking(size=65536, timeout=10)
        print('<<<<<< 原始 GDB 输出 >>>>>>')
        print(raw.decode(errors='ignore'), end='')
        print('<<<<<<<<<<<<<<<<<<<<<<<<<<<')
    except Exception:
        pass

    # 2. 正常 expect
    idx = gdb.expect(pattern_list, timeout=timeout)
    return idx, gdb.match, gdb.before

def gdb_cmd(gdb, c, wait_prompt=True, to=10):
    """发命令，可选是否立即等待 (gdb) 提示符"""
    #if gdb.proc.poll() is not None:
    #    return ""
    gdb.sendline(c)
    #if not wait_prompt:
    #    return ""
    #try:
    #    gdb.expect(r'\(gdb\)', timeout=to)
    #    return gdb.before
    #except pexpect.TIMEOUT:
    #    return ""

def close_gdb_process():
    process_name = "arm-none-eabi-gdb.exe"
    try:
        # 调用taskkill命令强制终止进程：/F表示强制终止，/IM指定进程名
        subprocess.run(
            ["taskkill", "/F", "/IM", process_name],
            check=True,  # 如果命令执行失败（如进程不存在），会抛出CalledProcessError
            stdout=subprocess.PIPE,  # 隐藏命令输出
            stderr=subprocess.PIPE,
            text=True
        )
        print(f"成功关闭进程：{process_name}")
    except subprocess.CalledProcessError as e:
        # 进程不存在时，taskkill会返回错误，这里捕获并提示
        print(f"关闭进程失败：{process_name} 可能未运行（错误信息：{e.stderr.strip()}）")
    except Exception as e:
        print(f"发生未知错误：{str(e)}")

def set_breakpoints_and_run(file_name: str, line_range: str, timeout=30,gdb_setdatas = []):
    start, end = map(int, line_range.split('-'))
    bp_cmds = [f'break {file_name}:{ln}' for ln in range(start, end+1)]
    all_bp  = set(range(1, len(bp_cmds)+1))
    hit_bp  = set()
    ret_set  = set()

    gdb = PopenSpawn(['arm-none-eabi-gdb.exe', '-q', ELF], encoding='latin-1')
    gdb.expect(r'\(gdb\)')
    gdb_cmd(gdb, 'set confirm off')
    gdb_cmd(gdb, 'set print elements 0')
    gdb_cmd(gdb, 'set architecture arm')
    gdb_cmd(gdb, f'target remote {REMOTE}')

    #设置断点
    for c in bp_cmds:
        gdb_cmd(gdb, c)
    
    #设置设置模糊测试初始数据(这个地方，现在是随机，以后需要根据实际情况生成)
    for c in gdb_setdatas:
        gdb_cmd(gdb, c)

    # 第一次运行
    gdb_cmd(gdb, 'continue', wait_prompt=False)

    pattern = [r'Thread \d+ hit Breakpoint (\d+).* at (.+):(\d+)',
               r'Cannot insert breakpoint',
               r'Program received signal',
               pexpect.TIMEOUT]
    
    last_cnt = 0
    history = []  # 保存最近三次的集合状态
    while True:
        try:
            idx = gdb.expect(pattern, timeout=timeout)
            if idx == 0:
                bp_num, fname, line = gdb.match.group(1, 2, 3)
                hit_bp.add(int(bp_num))
                ret_set.add((int(bp_num),fname,int(line)))
                print(f'[+] 命中断点 {bp_num}  {fname}:{line}  (累计 {len(hit_bp)}/{len(all_bp)})')
                history.append(frozenset(ret_set))
                if len(history) > 3:
                    history.pop(0)
                if len(history) == 3 and history[0] == history[1] == history[2]:
                    print(f"连续三次集合状态相同，没有新的命中断点,程序结束。")
                    break

            elif idx in (1, 2):
                print('[-] 调试异常，提前结束')
                break
            else:                       # TIMEOUT
                print('[-] 超时：无新断点触发')
                break

            if hit_bp == all_bp:
                print('[*] 全部断点已命中，结束')
                break
            #if len(hit_bp) == last_cnt:
            #    print('[*] 无新增断')
            #    break
            last_cnt = len(hit_bp)

            # 继续运行，不等提示符
            gdb_cmd(gdb, 'continue', wait_prompt=False)

        except Exception as e:
            print('异常:', e)
            break
    try:
        gdb.sendline('detach')
        gdb.sendline('quit')
        gdb.expect(pexpect.EOF, timeout=5)
        if not gdb.terminated:
            gdb.proc.terminate()
    except pexpect.TIMEOUT:
        # 超时处理
        if not gdb.terminated:
            gdb.proc.terminate()
            print("超时，已强制终止 gdb")
    except pexpect.EOF:
        # 已提前结束，无需处理
        print("gdb 已提前退出")
    except Exception as e:
        # 其他异常
        if not gdb.terminated:
            gdb.proc.kill()  # 极端情况用 kill
            print(f"异常终止：{e}")


    print('[*] gdb 已退出')
    close_gdb_process();
    return ret_set


###############################################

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
        if filename.endswith('.c'):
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


#写文件内容
def writeFileContent(CCode):
    file_path = r"D:\my1\targets\realview-pbx-a9\os_adapt\my_fuzz.c"
    with open(file_path, 'w', encoding='utf-8') as f:
        f.write(CCode)
    print(f"C代码已成功保存到：{file_path}")


#编译
def run_make_and_collect_output():
    target_dir = r"D:\my1"
    
    # 检查目录是否存在
    if not os.path.isdir(target_dir):
        return (-2, f"错误：目录不存在 - {target_dir}")  # 返回错误码和信息
    
    cmd = ["make", "-j12"]
    
    try:
        result = subprocess.run(
            cmd,
            cwd=target_dir,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            encoding="gbk"
        )
        
        stdout_content = result.stdout
        stderr_content = result.stderr
        
        # 检查成功标志
        if "LiteOS build successfully!" in stdout_content:
            return (True, "success")  # 编译成功
        
        # 检查失败标志
        if "LiteOS build failed!" in stdout_content:
            return (False, stderr_content)  # 编译失败，返回stderr
        
        # 未找到任何标志的情况
        return (False, stderr_content)
        
    except FileNotFoundError:
        return (False, "错误：未找到 make 命令，请确保已安装并添加到环境变量")
    except Exception as e:
        return (False, f"执行命令时出错：{str(e)}")

CURRENT_DRIVER_MAX_MUTATION_NUM1 = 5
CURRENT_DRIVER_MAX_MUTATION_NUM = 20

BASE_PATH = r"D:/ubuntushare/LiteOS/"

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



def get_fuzz_info():
    file_path = r"D:\my1\targets\realview-pbx-a9\os_adapt\my_fuzz.c"
    # 读取文件内容
    with open(file_path, 'r', encoding='utf-8') as f:
        content = f.read()
    
    # 1. 提取FuzzInput结构体
    fuzz_input_pattern = r'typedef\s+struct\s*\{.*?\}\s*FuzzInput\s*;'
    # 使用DOTALL让.匹配换行符，确保捕获多行内容
    fuzz_input_match = re.search(fuzz_input_pattern, content, re.DOTALL)
    fuzz_input_str = fuzz_input_match.group(0) if fuzz_input_match else ""
    
    # 2. 提取CreateFuzzTask函数
    create_func_str = ""
    # 匹配函数起始部分（包含属性和函数声明）
    func_start_pattern = r'__attribute__\(\(no_instrument_function\)\)\s+UINT32\s+CreateFuzzTask\(VOID\)\s*{'
    func_start_match = re.search(func_start_pattern, content)
    
    if func_start_match:
        # 获取函数起始位置和第一个{的位置
        start_pos = func_start_match.start()
        first_brace_pos = func_start_match.end() - 1  # 最后一个字符是{
        brace_count = 1  # 已找到一个{，计数初始为1
        current_pos = first_brace_pos + 1  # 从{的下一个位置开始遍历
        content_len = len(content)
        
        # 遍历字符，通过括号计数找到函数结束位置
        while current_pos < content_len and brace_count > 0:
            char = content[current_pos]
            if char == '{':
                brace_count += 1
            elif char == '}':
                brace_count -= 1
            current_pos += 1
        
        # 截取完整函数（从起始位置到最后一个}）
        end_pos = current_pos - 1  # 最后一个}的位置
        create_func_str = content[start_pos:end_pos + 1]
    
    return fuzz_input_str, create_func_str


#判断生成的种子是否符合规范
def is_valid_format(s: str) -> bool:
    """
    判断字符串是否符合规范：由多个'set *(unsigned int *)(0x000eXXXX) = 0xyyyyyyyy'用逗号分隔组成
    
    Args:
        s: 待检查的字符串
        
    Returns:
        符合规范返回True，否则返回False
    """
    # 正则表达式：匹配单个单元 + 后续可能的单元（用逗号分隔）
    pattern = r'^set \*\(unsigned int \*\)\(0x000e[0-9a-fA-F]{4}\) = 0x[0-9a-fA-F]{8}(,set \*\(unsigned int \*\)\(0x000e[0-9a-fA-F]{4}\) = 0x[0-9a-fA-F]{8})*$'
    # 使用fullmatch确保整个字符串完全匹配
    return bool(re.fullmatch(pattern, s))
#提取 c 代码
def extract_c_code(text):
    # 使用正则表达式匹配 ``` 包裹的内容，忽略代码语言标识
    pattern = r"```(?:\w+\n)?(.*?)```"
    code_blocks = re.findall(pattern, text, re.DOTALL)
    return code_blocks


''' 
    1.在这个函数里面，根据ret_set，需要确定是否到达目标点。
    2.如果到达目标点直接返回gdb_setdatas为None即可
    3.如果没有到达目标点需要根据ret_set确定是否当前已经执行到第几行（对于非静态函数，直接取所有行的最大值即可，对于静态函数，需要判断当前执行到静态函数里面，还是执行到非静态函数里面，然后取对应的最大值）
    4.根据3利用get_code_slice 取出相关代码
    4.将已经执行的行号按 1(替换成对应的代码)->2->3类似这样封装路径字符串（后面作为提示词用）
    5.按着PPT的方式计算路径距离，或者利用大模型封装提示词生成变异参数
'''
#根据上下文数据进行参数变异
# 全局变量：模拟退火参数（经验值配置）
CURRENT_SEED = []
CURRENT_TEMPERATURE = None  # 当前温度
SA_ALPHA = 0.95  # 降温系数
SA_T0 = 100.0    # 初始温度
SA_T_MIN = 1e-3  # 最低温度
FAILED_ATTEMPTS = 0  # 连续未到达目标行的次数（终止条件计数器）
MAX_FAILED_ATTEMPTS = 20  # 最大允许未到达次数
def calculate_energy(Edgec, Funcc, LineT, lineC, is_line_covered):
    """
    优化后的能量计算模型（适配lineC > LineT场景）
    权重经验值：we=0.6、wf=0.4、wc=0.7、wd=0.3
    新增：目标行覆盖状态is_line_covered + 距离惩罚系数
    """
    # 公式3：综合覆盖率（限制0-1区间）
    we = 0.6
    wf = 0.4
    coverage = max(0.0, min(1.0, we * Edgec + wf * Funcc))
    
    # 公式2：优化后的距离计算
    if is_line_covered:
        # 目标行已覆盖，距离为0（优先级最高）
        distance = 0.0
    else:
        # 未覆盖目标行：计算绝对距离 + 惩罚系数
        abs_dist = abs(LineT - lineC)
        if lineC > LineT:
            # 超过目标行（路径偏离）：惩罚系数1.5（更难引导）
            distance = abs_dist * 1.5
        else:
            # 未到目标行：惩罚系数1.0（正常引导）
            distance = abs_dist * 1.0
    
    # 公式1：能量计算（能量越低越优）
    wc = 0.7
    wd = 0.3
    energy = wc * (1 - coverage) + wd * distance
    return energy, coverage, distance

def mutate_32bit_value(value):
    """32位无符号整数的轻微变异（邻域生成策略）"""
    mutate_type = random.choice([1, 2, 3])
    if mutate_type == 1:
        # 翻转1-2个bit（轻微扰动）
        num_flips = random.randint(1, 2)
        for _ in range(num_flips):
            bit_pos = random.randint(0, 31)
            value ^= (1 << bit_pos)
    elif mutate_type == 2:
        # 随机替换一个字节
        byte_idx = random.randint(0, 3)
        random_byte = random.randint(0, 0xFF)
        value = (value & ~(0xFF << (byte_idx * 8))) | (random_byte << (byte_idx * 8))
    else:
        # 小幅度加减（-16 ~ +16，避免溢出）
        offset = random.randint(-16, 16)
        value = (value + offset) & 0xFFFFFFFF
    return value

def parse_current_seed():
    """解析CURRENT_SEED，提取地址和32位值"""
    param_pattern = re.compile(r'set \*\(unsigned int \*\)\((0x[0-9a-fA-F]+)\) = (0x[0-9a-fA-F]+)')
    current_params = []
    for cmd in CURRENT_SEED:
        match = param_pattern.match(cmd.strip())
        if match:
            addr = int(match.group(1), 16)
            val = int(match.group(2), 16)
            current_params.append((addr, val))
        else:
            # 解析失败时兜底
            addr = 0xE0000 + len(current_params) * 4
            val = random.randint(0, 0xFFFFFFFF)
            current_params.append((addr, val))
    return current_params


def log_reciprocal_normalize(x, x_max):
    """对数倒数归一化（推荐，无需调参）"""
    ln_xmax = math.log(x_max)
    ln_remaining = math.log(x_max - x + 1)
    return (ln_xmax - ln_remaining) / ln_xmax

def getcoverageInfo1():
    coverage_dict = parse_gdb_memory_data()
    covered_func_count = coverage_dict.get('covered_func_count', 0)
    edge_count = coverage_dict.get('edge_count', 0)
    return (log_reciprocal_normalize(int(covered_func_count), 3165),log_reciprocal_normalize(int(edge_count), 6069))



#根据上下文数据进行参数变异
CURRENT_SEED = []
def getMutationParameters1(fuzzInputSize,ret_set,is_staticfunc,testInfo):
    global CURRENT_SEED
    flagTest1 = False
    if(fuzzInputSize > 800 ):
        flagTest1 = True
    #code = get_code_slice(path, 495, 524)  #获取对应行的代码
    #print(code)
    print(f"最终集合: {ret_set}")
    #第一次随机生成
    if(ret_set == None or flagTest1 == True):
        print("第一次随机生成种子")
        random_data = generate_random_hex_data(fuzzInputSize)
        print(f"生成 {len(random_data)} 个随机字 (共 {fuzzInputSize} 字节) 写入 0xE0000")
        print(f"随机数据示例: {random_data[:]}")  
        gdb_setdatas = []
        for i, data in enumerate(random_data):
            address = f"0x{0xE0000 + i * 4:08x}"  # 每个32位字占4字节
            gdb_setdatas.append(f'set *(unsigned int *)({address}) = {data}')
        CURRENT_SEED = gdb_setdatas
        return   gdb_setdatas
    #根据路径距离计算
    else:
        print("第二次生成种子")
        ret_set = list(ret_set)
        sorted_data = sorted(ret_set, key=lambda x: x[2])
        print(sorted_data)
        if(not is_staticfunc):  #非静态函数
            if(int(sorted_data[-1][-1]) ==  int(testInfo[3])): #到达目标点
                print("到达目标点")
                return None
            else: #计算距离(根据信息生成新的测试种子)
                # random_data = generate_random_hex_data(fuzzInputSize)
                # print(f"生成 {len(random_data)} 个随机字 (共 {fuzzInputSize} 字节) 写入 0xE0000")
                # print(f"随机数据示例: {random_data[:]}")  
                # gdb_setdatas = []
                # for i, data in enumerate(random_data):
                #     address = f"0x{0xE0000 + i * 4:08x}"  # 每个32位字占4字节
                #     gdb_setdatas.append(f'set *(unsigned int *)({address}) = {data}')
                # CURRENT_SEED = gdb_setdatas
                # return   gdb_setdatas
                # print(f"当前测试样例距离目标的距离:{int(testInfo[3]) - int(sorted_data[-1][-1]) }")     

                myfuzz_input_struct, my_fuzz_create_func = get_fuzz_info() #当前my_fuzz.c里面的核心测试函数
                myfuzz_input_struct_size = fuzzInputSize                            #输入结构体大小
                current_seed =  ",".join(CURRENT_SEED)                              #旧种子列表
                issue_func = testInfo[5]                                            #有问题的函数
                target_line = int(testInfo[3])                                      #目标行(需要到这一行)
                current_exec_path = ""                                              #当前的执行路径
                for s in sorted_data:
                    current_exec_path = current_exec_path + " ->"  + " line "  +  str(s[-1])
                #current_exec_path = current_exec_path
                #开始封装提示词
                prompt = f'''
你是模糊测试参数生成专家，能够根据用户提供的信息生成相应模糊测试驱动的所需参数(FuzzInput)，使其能够到达目标(当前测试数据未到达目标行)。
[被测函数信息]
{issue_func}

[测试harness]
{my_fuzz_create_func}

[FuzzInput结构体]
{myfuzz_input_struct}
FuzzInput结构体大小:{myfuzz_input_struct_size} 字节

[当前COVERAGE_DATA_BASE(0x000e0000)指针处的测试数据]
当前gdb在COVERAGE_DATA_BASE(0x000e0000)处写入FuzzInput(总共{myfuzz_input_struct_size}字节)数据为：
{current_seed}

[此数据在被测函数的执行路径(行)]
{current_exec_path}
[需要到达的目标行]
line {target_line}

请生成和{current_seed}一样格式的测试数据(尽量不要是NULL(0)数据,任何脏数据都可以)，使其能够到达目标行。 请记住，返回的格式以及set字节总数量({myfuzz_input_struct_size})要和当前测试数据一样，否则后果很严重。
                '''
                print(prompt)
                res = DoubaoRequest(prompt)
                try:
                    res = extract_c_code(res)[-1].strip()
                except:
                    pass
                res = res.strip()
                while True:
                    flag = is_valid_format(res)
                    #flag = True
                    if(flag):    #生成的种子符合规范
                        print("生成的种子符合规范!")
                        gdb_setdatas = res.split(",")
                        print(gdb_setdatas)
                        #input()
                        return gdb_setdatas
                    else:
                        prompt = f"当前生成的种子{res}不符合规范set *(unsigned int *)(0x000eXXXX) = 0xyyyyyyyy,...,请修改"
                        print(prompt)
                    res = DoubaoRequest(prompt)
                    try:
                        res = extract_c_code(res)[-1].strip()
                    except:
                        pass
                    res = res.strip()
                    #input()



        else:                   #静态函数
            pass



def getMutationParameters(fuzzInputSize, ret_set, is_staticfunc, testInfo):
    global CURRENT_SEED, CURRENT_TEMPERATURE, FAILED_ATTEMPTS
    print(f"最终集合: {ret_set}")
    
    # 第一次随机生成
    if ret_set is None:
        print("第一次随机生成种子")
        random_data = generate_random_hex_data(fuzzInputSize)
        print(f"生成 {len(random_data)} 个随机字 (共 {fuzzInputSize} 字节) 写入 0xE0000")
        print(f"随机数据示例: {random_data[:]}")  
        gdb_setdatas = []
        for i, data in enumerate(random_data):
            address = f"0x{0xE0000 + i * 4:08x}"
            gdb_setdatas.append(f'set *(unsigned int *)({address}) = {data}')
        CURRENT_SEED = gdb_setdatas
        CURRENT_TEMPERATURE = SA_T0
        FAILED_ATTEMPTS = 0  # 初始化失败计数器
        return gdb_setdatas
    
    # 后续生成：先判断终止条件
    else:
        print("\n=== 模拟退火算法生成新种子 ===")
        # 1. 提取testInfo关键信息（容错处理）
        Edgec = testInfo.get('Edgec', 0.0)          # 边覆盖率（0-1）
        Funcc = testInfo.get('Funcc', 0.0)          # 函数覆盖率（0-1）
        LineT = testInfo.get('LineT', 0)            # 目标行号
        lineC = testInfo.get('lineC', 0)            # 当前最深路径行号
        # 新增：目标行是否被覆盖（核心！若无该字段，默认按lineC>=LineT判断）
        is_line_covered =  (lineC == LineT)
        
        # 2. 终止条件判断
        if is_line_covered:
            print(f"✅ 目标行{LineT}已覆盖，触发终止条件")
            FAILED_ATTEMPTS = 0  # 重置计数器（后续重新调用时可复用）
            return None
        #if FAILED_ATTEMPTS >= MAX_FAILED_ATTEMPTS:
        #    print(f"❌ 连续{MAX_FAILED_ATTEMPTS}次未到达目标行{LineT}，触发终止条件")
        #    FAILED_ATTEMPTS = 0  # 重置计数器
        #    return None
        
        # 3. 模拟退火核心逻辑
        if CURRENT_TEMPERATURE is None:
            CURRENT_TEMPERATURE = SA_T0
        
        # 4. 解析当前种子
        current_params = parse_current_seed()
        print(f"当前种子参数数量: {len(current_params)}")
        
        # 5. 计算当前种子能量（使用优化后的模型）
        current_energy, current_cov, current_dist = calculate_energy(
            Edgec, Funcc, LineT, lineC, is_line_covered
        )
        print(f"当前种子 - 覆盖率: {current_cov:.3f}, 目标行覆盖: {is_line_covered}, "
              f"距离（含惩罚）: {current_dist:.1f}, 能量: {current_energy:.3f}")
        
        # 6. 生成邻域解（变异）
        new_params = []
        for addr, val in current_params:
            mutated_val = mutate_32bit_value(val)
            new_params.append((addr, mutated_val))
        
        # 7. 构建新种子的gdb命令
        new_gdb_setdatas = []
        for addr, val in new_params:
            addr_hex = f"0x{addr:08x}"
            val_hex = f"0x{val:08x}"
            new_gdb_setdatas.append(f'set *(unsigned int *)({addr_hex}) = {val_hex}')
        
        # 8. Metropolis准则（接受/拒绝新解）
        estimated_new_energy = current_energy * random.uniform(0.85, 1.15)  # 能量预估
        delta_energy = estimated_new_energy - current_energy
        
        if delta_energy < 0:
            accept = True
            accept_reason = "新解能量更低（更优）"
        else:
            accept_prob = math.exp(-delta_energy / CURRENT_TEMPERATURE)
            accept = random.random() < accept_prob
            accept_reason = f"温度{CURRENT_TEMPERATURE:.2f}，接受概率{accept_prob:.3f}"
        
        # 9. 执行接受/拒绝逻辑
        if accept:
            accepted_gdb = new_gdb_setdatas
            CURRENT_SEED = accepted_gdb
            print(f"接受新种子 - {accept_reason}")
            print(f"新种子示例: {[cmd.split('=')[-1].strip() for cmd in accepted_gdb[:3]]}...")
        else:
            accepted_gdb = CURRENT_SEED
            print(f"拒绝新种子 - {accept_reason}，保持当前种子")
        
        # 10. 温度衰减 + 失败计数器递增
        CURRENT_TEMPERATURE *= SA_ALPHA
        FAILED_ATTEMPTS += 1  # 未到达目标行，计数器+1
        print(f"温度更新为: {CURRENT_TEMPERATURE:.3f}，连续未到达次数: {FAILED_ATTEMPTS}/{MAX_FAILED_ATTEMPTS}")
        
        # 11. 温度重置（避免局部最优）
        if CURRENT_TEMPERATURE < SA_T_MIN:
            CURRENT_TEMPERATURE = SA_T0
            print("温度已低于最小值，重置为初始温度，重新探索搜索空间")
        
        print("=== 模拟退火种子生成完成 ===\n")
        return accepted_gdb

def write_lines_Manualverification(lines: list[str], file_name: str = "text.txt"):
    """写入当前脚本目录下的 data/SA-Prompts/file_name"""
    # 当前脚本所在目录
    base = Path(__file__).parent
    target = base / "datasnew2" / "SA-Manualverification" / file_name
    target.parent.mkdir(parents=True, exist_ok=True)   # 自动建目录
    target.write_text("".join(lines), encoding="utf-8")
    print(f"已写入 {target.resolve()}")


def write_lines_TaskHuang(lines: list[str], file_name: str = "text.txt"):
    """写入当前脚本目录下的 data/SA-Prompts/file_name"""
    # 当前脚本所在目录
    base = Path(__file__).parent
    target = base / "datasnew2" / "SA-Taskhuang" / file_name
    target.parent.mkdir(parents=True, exist_ok=True)   # 自动建目录
    target.write_text("".join(lines), encoding="utf-8")
    print(f"已写入 {target.resolve()}")


def write_json_report(lines: list[str], file_name: str = "text.txt"):
    """写入当前脚本目录下的 data/SA-Prompts/file_name"""
    # 当前脚本所在目录
    base = Path(__file__).parent
    target = base / "datasnew2" / "SA-Report" / file_name
    target.parent.mkdir(parents=True, exist_ok=True)   # 自动建目录
    target.write_text("".join(lines), encoding="utf-8")
    print(f"已写入 {target.resolve()}")


#判断内存是否泄漏
def process_memory_used_size(text):
    """
    处理内存使用文本，提取Total Used Size数值、去重并判断是否递增
    
    参数:
        text (str): 包含内存池信息的文本字符串
        
    返回:
        tuple: (提取的原始数值列表, 去重后的数值列表, 是否递增的布尔值)
    """
    # 1. 提取Total Used Size的数值
    pattern = r'Total Used Size:\s+(\d+)\s+bytes'
    matches = re.findall(pattern, text)
    used_sizes = [int(num) for num in matches]  # 转换为整数列表
    
    # 2. 去重（保持原始出现顺序）
    unique_sizes = []
    seen = set()
    for size in used_sizes:
        if size not in seen:
            seen.add(size)
            unique_sizes.append(size)
    
    # 3. 判断是否递增（空列表或单元素列表默认视为递增）
    if len(unique_sizes) <= 1:
        is_increasing = True
    else:
        is_increasing = all(unique_sizes[i] < unique_sizes[i+1] for i in range(len(unique_sizes)-1))
    
    return used_sizes, unique_sizes, is_increasing



def recordReport(redis_key,status,msg,redis_info,logtemp,other,gdb_setdatas):
    coverage_dict = parse_gdb_memory_data()
    structSize = coverage_dict.get('structSize', 'N/A')
    fuzzInputSize = coverage_dict.get('fuzzInputSize', 'N/A')
    timestamp = coverage_dict.get('timestamp', 'N/A')
    covered_func_count = coverage_dict.get('covered_func_count', 'N/A')
    total_func_calls = coverage_dict.get('total_func_calls', 'N/A')
    edge_count = coverage_dict.get('edge_count', 'N/A')
    total_edge_calls = coverage_dict.get('total_edge_calls', 'N/A')
    res_store_dict = {
        "redis_key" : redis_key,
        "status": status,
        "msg"   : msg,
        "redis_info" : list(redis_info),
        "fuzzInputSize" : fuzzInputSize,
        "covered_func_count" : covered_func_count,
        "total_func_calls" : total_func_calls,
        "edge_count" : edge_count,
        "total_edge_calls" : total_edge_calls,
        "log" : logtemp,
        "other" : other,
        "gdb_setdatas" : gdb_setdatas
    }
    write_json_report([json.dumps(res_store_dict),],redis_key + "#" + status  + ".json");





#根据模式进行判断是否存在缓冲区溢出的问题
CURRENT_ISSUE_MODE = "null_pointer"
SUANFA_MODE = "LLM"  #LLM/MNTH





isOneTime = True 
# 模糊测试循环
def fuzzLoop(redis_key,is_staticfunc,ccode):
    global CURRENT_DRIVER_MAX_MUTATION_NUM,LOGDATA,CURRENT_ISSUE_MODE,isOneTime,SUANFA_MODE,CURRENT_DRIVER_MAX_MUTATION_NUM1
    print("当前redis_key：" + redis_key)
    testInfo =  redis_to_tuple(key=redis_key)
    print("redis_key中的内容:" + str(testInfo))
    restart_qemu("")    #直接运行（只是为了从liteOS生成的驱动中获取fuzzInputSize）
    # 1. 读取覆盖率数据
    print("=== 步骤1: 读取覆盖率数据 ===")
    coverage_data = parse_gdb_memory_data()
    print_coverage_data(coverage_data)
    
    if not coverage_data:
        print("无法读取覆盖率数据，退出")
        return
    # 2. 获取fuzzInputSize并生成随机数据
    fuzzInputSize = coverage_data.get('fuzzInputSize', 0)
    if fuzzInputSize <= 0:
        print("无效的fuzzInputSize，退出")
        return
    
    #重新启动qemu(这个地方是为了动态进行测试，需要暂停，设置完断点和初始化数据后才能运行)
    restart_qemu("-S") 
    print(f"\n=== 步骤2: 设置断点和生成随机数据 (大小: {fuzzInputSize} 字节) ===")
    ret_set = None
    j = 0
    over_test_case = None

    testInfo1 = {
            "Edgec" : 0,
            "Funcc" : 0,
            "LineT" : 0,
            "lineC" : 0
     }

    while True:
        print(f"\n=== 针对驱动{redis_key},进行第{j}次参数变异（当前参数未到达目标),当前模式: {SUANFA_MODE}")

        if SUANFA_MODE == "MNTH":   #当前使用模拟退火算法引导参数变异
            c = getcoverageInfo1()
            #获取覆盖率数据
            testInfo1["Edgec"] = c[1]
            testInfo1["Funcc"] = c[0]

            print("当前的能量计算输入:" + str(testInfo1))
            gdb_setdatas = getMutationParameters(fuzzInputSize,ret_set,is_staticfunc,testInfo1)  
            tryNum = 0 
            if(gdb_setdatas != None):  #还没到达目标
                while True:
                    time.sleep(2)
                    #input()
                    ret_set = set_breakpoints_and_run(testInfo[0], str(testInfo[1]) + "-" + str(testInfo[3]),30,gdb_setdatas)  #获取当前停在哪一行（需要分析里面的数据）
                    ret_set = list(ret_set)
                    if(len(ret_set) > 0):
                        sorted_data = sorted(ret_set, key=lambda x: x[2])
                        testInfo1["LineT"] = int(testInfo[3])  
                        testInfo1["lineC"] = int(sorted_data[-1][-1])

                    #input()
                    if(len(ret_set) == 0):
                        tryNum = tryNum + 1
                        print("设置断点失败，尝试重新设置!")
                    else:
                        isOneTime = False
                        break
                    if(tryNum >= 3):
                        
                        if(isOneTime == False): #liteOS任务卡死
                            print(f"当前测试驱动{redis_key}导致LiteOS任务卡死")
                            write_lines_TaskHuang([ccode,],redis_key + ".c")  #写入手动验证的文件夹里面
                            status = "Confirm_ERROR"
                            msg = f"当前测试驱动{redis_key}导致LiteOS任务卡死"
                            recordReport(redis_key,status,msg,testInfo,LOGDATA,None,gdb_setdatas)
                            SUANFA_MODE = "LLM"
                            return


                        print(f"当前测试驱动{redis_key}不能设置断点，请手动验证!")
                        write_lines_Manualverification([ccode,],redis_key + ".c")  #写入手动验证的文件夹里面
                        status = "Confirm_ERROR"
                        msg = f"无法进行断点设置,请手动验证"
                        recordReport(redis_key,status,msg,testInfo,LOGDATA,None,gdb_setdatas)
                        SUANFA_MODE = "LLM"
                        return
                print("等待模糊测试数据消费")
                try:
                    res1 = parse_gdb_memory_fuzz_data();
                except:
                    print("获取共享内存数据异常1,尝试重新获取")
                print(res1)
                numHeart = 0
                while(res1['taskId'] != 0 or res1['stackSize'] != 0  or res1['data3'] != 0  or res1['data4'] != 0):
                    time.sleep(1)
                    try:
                        res1 = parse_gdb_memory_fuzz_data();
                    except:
                        print("获取共享内存数据异常2,尝试重新获取")
                    numHeart = numHeart + 1
                    print(res1)
                    if(numHeart > 10):
                        break
                print("模糊测试数据已经消费")
                j  = j + 1
                over_test_case = gdb_setdatas
            else:                       #到达目标
                print(f"当前测试用例已经已经到达目标,已经触发空指针解引用")
                SUANFA_MODE = "LLM"
                break
            if(j >= CURRENT_DRIVER_MAX_MUTATION_NUM):
                print(f"当前测试驱动的参数超过最大变异次数:{CURRENT_DRIVER_MAX_MUTATION_NUM}，放弃测试")
                status = "Confirm_ERROR"
                msg = f"当前测试驱动的参数超过最大变异次数:{CURRENT_DRIVER_MAX_MUTATION_NUM}，放弃测试"
                recordReport(redis_key,status,msg,testInfo,LOGDATA,None,over_test_case)
                SUANFA_MODE = "LLM"
                return
            time.sleep(2)
        if SUANFA_MODE == "LLM":   #当前是用LLM引导参数变异
            gdb_setdatas = getMutationParameters1(fuzzInputSize,ret_set,is_staticfunc,testInfo)  
            tryNum = 0 
            if(gdb_setdatas != None):  #还没到达目标
                while True:
                    time.sleep(2)
                    #input()
                    ret_set = set_breakpoints_and_run(testInfo[0], str(testInfo[1]) + "-" + str(testInfo[3]),30,gdb_setdatas)  #获取当前停在哪一行（需要分析里面的数据）
                    #input()
                    if(len(ret_set) == 0):
                        tryNum = tryNum + 1
                        print("设置断点失败，尝试重新设置!")
                    else:
                        isOneTime = False
                        break
                    if(tryNum >= 3):
                        
                        if(isOneTime == False): #liteOS任务卡死
                            print(f"当前测试驱动{redis_key}导致LiteOS任务卡死")
                            write_lines_TaskHuang([ccode,],redis_key + ".c")  #写入手动验证的文件夹里面
                            status = "Confirm_ERROR"
                            msg = f"当前测试驱动{redis_key}导致LiteOS任务卡死"
                            recordReport(redis_key,status,msg,testInfo,LOGDATA,None,gdb_setdatas)
                            SUANFA_MODE = "LLM"
                            return


                        print(f"当前测试驱动{redis_key}不能设置断点，请手动验证!")
                        write_lines_Manualverification([ccode,],redis_key + ".c")  #写入手动验证的文件夹里面
                        status = "Confirm_ERROR"
                        msg = f"无法进行断点设置,请手动验证"
                        recordReport(redis_key,status,msg,testInfo,LOGDATA,None,gdb_setdatas)
                        SUANFA_MODE = "LLM"
                        return
                print("等待模糊测试数据消费")
                try:
                    res1 = parse_gdb_memory_fuzz_data();
                except:
                    print("获取共享内存数据异常1,尝试重新获取")
                print(res1)
                numHeart = 0
                while(res1['taskId'] != 0 or res1['stackSize'] != 0  or res1['data3'] != 0  or res1['data4'] != 0):
                    time.sleep(1)
                    try:
                        res1 = parse_gdb_memory_fuzz_data();
                    except:
                        print("获取共享内存数据异常2,尝试重新获取")
                    numHeart = numHeart + 1
                    print(res1)
                    if(numHeart > 10):
                        break
                print("模糊测试数据已经消费")
                j  = j + 1
                over_test_case = gdb_setdatas
            else:                       #到达目标
                print(f"当前测试用例已经已经到达目标,已经触发空指针解引用")
                SUANFA_MODE = "LLM"
                break
            if(j >= CURRENT_DRIVER_MAX_MUTATION_NUM1):
                #print(f"当前测试驱动的参数超过最大变异次数:{CURRENT_DRIVER_MAX_MUTATION_NUM}，放弃测试")
                #status = "Confirm_ERROR"
                #msg = f"当前测试驱动的参数超过最大变异次数:{CURRENT_DRIVER_MAX_MUTATION_NUM}，放弃测试"
                #recordReport(redis_key,status,msg,testInfo,LOGDATA,None,over_test_case)
                #break
                SUANFA_MODE = "MNTH"
                ret_set = None
                j = 0
                over_test_case = None
                testInfo1 = {
                        "Edgec" : 0,
                        "Funcc" : 0,
                        "LineT" : 0,
                        "lineC" : 0
                }
            time.sleep(2)



    if(CURRENT_ISSUE_MODE == "null_pointer"):  #存储内存泄漏的结果
        status = "Confirm_OK"
        msg = "The null pointer vulnerability has been identified"
        recordReport(redis_key,status,msg,testInfo,LOGDATA,None,over_test_case)
     
if __name__ == "__main__":
    isOneTime 
    num = 0
    filterNum = 0      #53 + 从igammaf开始数
    # 创建线程，目标函数为listen_serial
    serial_thread = threading.Thread(target=listen_serial)
    # 设置为守护线程（主线程退出时，子线程自动结束）
    serial_thread.daemon = True
    # 启动线程
    serial_thread.start()
    
    # 主线程保持运行（否则主线程退出后子线程会被终止）
    base = Path(__file__).parent
    folder_path = base / "datasnew" / "SA-Drivers"
    contents = read_all_txt_files(folder_path)
    for content in contents:
        if num < filterNum: 
            num = num + 1
            continue
        #清理
        clearLog()
        stop_qemu()
        clear_history()
        isOneTime = True
        redis_key = os.path.splitext(content)[0]
        ccode = contents[content]
        writeFileContent(ccode)
        result_code, result_msg = run_make_and_collect_output()
        #print(result_code, result_msg)
        if(result_code):
            print("编译成功，开始进行模糊测试循环")
            fuzzLoop(redis_key,False,ccode)






