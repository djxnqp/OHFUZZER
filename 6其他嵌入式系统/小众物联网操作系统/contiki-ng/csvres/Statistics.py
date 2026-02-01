import glob
import os
import csv
from pathlib import Path
from typing import Optional, Union


def get_csv_data_rows(
    csv_filename: Union[str, Path],
    encoding: Optional[str] = None,
    skip_header: bool = True,
    filter_empty_rows: bool = True
) -> Optional[int]:
    """
    统计CSV文件的数据行数（支持灵活配置）

    Args:
        csv_filename: CSV文件路径（相对路径或绝对路径）
        encoding: 文件编码（如"utf-8"、"gbk"），默认自动尝试UTF-8→GBK
        skip_header: 是否跳过表头（第一行），默认True（不统计表头）
        filter_empty_rows: 是否过滤全为空的无效行，默认True

    Returns:
        有效数据行数（int），失败时返回None

    Examples:
        >>> # 统计当前目录下sales.csv的行数（默认配置）
        >>> get_csv_data_rows("sales.csv")
        128

        >>> # 统计GBK编码文件，保留空行，不跳过表头
        >>> get_csv_data_rows("data.csv", encoding="gbk", skip_header=False, filter_empty_rows=False)
        456
    """
    # 转换为Path对象，统一路径处理
    csv_file = Path(csv_filename)

    # 验证文件是否存在
    if not csv_file.exists():
        print(f"❌ 错误：文件不存在 -> {csv_file.resolve()}")
        return None

    # 验证是否为文件（不是文件夹）
    if not csv_file.is_file():
        print(f"❌ 错误：路径不是文件 -> {csv_file.resolve()}")
        return None

    # 验证文件后缀是否为CSV（可选，避免传入非CSV文件）
    if csv_file.suffix.lower() != ".csv":
        print(f"⚠️  警告：文件后缀不是.csv，可能导致读取失败 -> {csv_file.name}")

    # 自动尝试编码（如果用户未指定）
    encodings = [encoding] if encoding else ["utf-8", "gbk"]
    row_count = 0

    for enc in encodings:
        try:
            with open(csv_file, "r", encoding=enc, newline="", errors="ignore") as f:
                reader = csv.reader(f)
                # 跳过表头（如果需要）
                if skip_header:
                    try:
                        next(reader)  # 读取并丢弃第一行（表头）
                    except StopIteration:
                        # 空文件（无任何内容）
                        print(f"ℹ️  提示：文件为空 -> {csv_file.name}")
                        return 0

                # 统计行数（过滤空行如果需要）
                for row in reader:
                    if filter_empty_rows:
                        # 判断是否为有效行（至少一个非空单元格）
                        if any(cell.strip() for cell in row):
                            row_count += 1
                    else:
                        # 不过滤空行，直接计数
                        row_count += 1
            # 编码成功，跳出循环
            break
        except Exception as e:
            # 编码失败，尝试下一个编码（如果有）
            if enc == encodings[-1]:
                print(f"❌ 错误：读取文件失败（编码{enc}）-> {str(e)}")
                return None
            continue

    return row_count


def count_files_in_dir(folder_path):
    """
    统计指定文件夹下的文件数量（不包含子文件夹）
    :param folder_path: 文件夹路径（相对路径或绝对路径）
    :return: 文件数量（int）
    """
    # 验证文件夹是否存在
    if not os.path.isdir(folder_path):
        raise ValueError(f"路径 {folder_path} 不是有效的文件夹")
    
    file_count = 0
    # 遍历文件夹中的所有内容
    for item in os.scandir(folder_path):
        # 判断是否为文件（排除文件夹）
        if item.is_file():
            file_count += 1
    return file_count

# 获取当前文件夹下所有.csv文件（非递归）
csv_files = glob.glob("*.csv")

# 提取文件名（不含路径+不含.csv后缀）
csv_filenames = [os.path.splitext(os.path.basename(file))[0] for file in csv_files]

# 打印结果（示例：['data1', 'report_v2', 'sales_2025']）

total_sum  = 0
ok_sum = 0

print("不带.csv后缀的文件名：")
for name in csv_filenames:
    rawRowNum =  get_csv_data_rows(name + ".csv")
    count = count_files_in_dir(name + "/datasnew/SA-Prompts")
    total_sum = total_sum + rawRowNum
    ok_sum = ok_sum + count
    print(name + "-总数量: " + str(rawRowNum))
    print(name + "-已验证数量:" + str(count))

print("contiki-ng" + "-总数量: " + str(total_sum))
print("contiki-ng"  + "-已验证数量:" + str(ok_sum))