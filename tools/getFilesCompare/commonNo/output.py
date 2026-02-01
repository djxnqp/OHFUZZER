import json
import os

# 获取当前脚本所在的目录
current_directory = os.path.dirname(os.path.abspath(__file__))

# 定义输出文件路径
output_file_path = os.path.join(current_directory, "output.txt")

# 用于存储所有提取到的内容，最后一次性写入文件
all_content = []

# 遍历当前目录下的所有文件
for filename in os.listdir(current_directory):
    # 只处理 .json 文件
    if filename.endswith(".json"):
        json_file_path = os.path.join(current_directory, filename)
        print(f"正在处理文件: {filename}")

        try:
            # 打开并读取 JSON 文件
            with open(json_file_path, 'r', encoding='utf-8') as f:
                data = json.load(f)

            # 检查 redis_info 是否存在且是列表，并且至少有 6 个元素
            if "redis_info" in data and isinstance(data["redis_info"], list) and len(data["redis_info"]) >= 6:
                redis_info_3 = data["redis_info"][3]  # 对应目标行号
                redis_info_5 = data["redis_info"][5]  # 对应代码内容

                # 格式化标题行，确保 redis_info_3 是整数（如果不是则转换）
                try:
                    target_line = int(redis_info_3)
                except (ValueError, TypeError):
                    target_line = redis_info_3  # 如果转换失败，直接使用原始值

                # 构建标题和内容
                header = f"##################目标行:{target_line}########################"
                # 将代码内容中的转义换行符 \n 替换为实际的换行符
                code_content = redis_info_5.replace("\\n", "\n")

                # 添加到总内容中
                all_content.append(header)
                all_content.append(code_content)
                all_content.append("")  # 每个条目之间添加一个空行分隔

            else:
                print(f"警告: 文件 {filename} 中缺少有效的 redis_info 数据，已跳过。")

        except json.JSONDecodeError:
            print(f"错误: 文件 {filename} 不是有效的 JSON 格式，已跳过。")
        except Exception as e:
            print(f"处理文件 {filename} 时发生未知错误: {str(e)}，已跳过。")

# 将所有内容写入 output.txt
with open(output_file_path, 'w', encoding='utf-8') as f:
    f.write("\n".join(all_content))

print(f"\n处理完成！所有结果已保存到 {output_file_path}")