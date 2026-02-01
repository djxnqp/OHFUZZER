import re

def get_fuzz_info(file_path):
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


# 示例用法
if __name__ == "__main__":
    file_path = r"D:\my1\targets\realview-pbx-a9\os_adapt\my_fuzz.c"
    fuzz_input, create_func = get_fuzz_info(file_path)
    
    print("FuzzInput结构体：\n")
    print(fuzz_input)
    print("\n\nCreateFuzzTask函数：\n")
    print(create_func)