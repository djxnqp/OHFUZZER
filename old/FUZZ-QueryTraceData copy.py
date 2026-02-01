import subprocess
import re
import random,time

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

# 主函数
def main():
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
    
    print(f"\n=== 步骤2: 生成随机数据 (大小: {fuzzInputSize} 字节) ===")
    success = write_random_data_to_memory(fuzzInputSize)
    
    if success:
        print("模糊测试数据准备完成")
    else:
        print("模糊测试数据准备失败")
    print("等待模糊测试数据消费")
    res1 = parse_gdb_memory_fuzz_data();
    #print(res1)
    while(res1['taskId'] != 0 or res1['stackSize'] != 0  or res1['data3'] != 0  or res1['data4'] != 0):
        time.sleep(1)
        res1 = parse_gdb_memory_fuzz_data();
    print("模糊测试数据已经消费")


# 使用示例
if __name__ == "__main__":
    while(True):
        main()
        time.sleep(3.5)
