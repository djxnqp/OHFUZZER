import json
import csv

# -------------------------- 1. 配置参数（可修改）--------------------------
JSON_FILE = "Statistics_info.json"  # 你的 JSON 文件路径
CSV_FILE = "Statistics_info.csv"       # 输出 CSV 路径
FIRST_COL_NAME = "module"        # 第一列的列名（如“检测项”）

# -------------------------- 2. 固定前3行的行名（核心）--------------------------
# 第一列前3行必须按这个顺序，后续行顺序无所谓
fixed_row_names = [
    "staticAnalysisTotalNum",    # 第一列第一行
    "verifiedVulnerabilitiesNum",# 第一列第二行
    "losramfs"                   # 第一列第三行
]

# -------------------------- 3. 读取 JSON 数据 --------------------------
with open(JSON_FILE, "r", encoding="utf-8") as f:
    json_data = json.load(f)

# -------------------------- 4. 提取表头和完整行名 --------------------------
# 表头：第一列名称 + JSON 所有顶级键（保持原顺序）
csv_headers = [FIRST_COL_NAME] + list(json_data.keys())

# 收集所有子键（去重），用于补充后续行
all_sub_keys = set()
for top_key in json_data:
    all_sub_keys.update(json_data[top_key].keys())

# 剩余行名：排除固定行名后的子键（顺序无所谓，用 sorted 保证每次运行一致，可去掉）
remaining_row_names = sorted([key for key in all_sub_keys if key not in fixed_row_names])

# 完整行名：固定行名 + 剩余行名
csv_row_names = fixed_row_names + remaining_row_names

# -------------------------- 5. 构建 CSV 数据 --------------------------
csv_rows = []
for row_name in csv_row_names:
    row_data = [row_name]  # 第一列值为行名
    # 遍历每个表头（跳过第一列），填充对应值（无则填0）
    for col_name in csv_headers[1:]:
        value = json_data[col_name].get(row_name, 0)
        row_data.append(value)
    csv_rows.append(row_data)

# -------------------------- 6. 写入 CSV --------------------------
with open(CSV_FILE, "w", newline="", encoding="utf-8") as f:
    writer = csv.writer(f)
    writer.writerow(csv_headers)  # 写表头
    writer.writerows(csv_rows)    # 写数据

print(f"CSV 已生成：{CSV_FILE}")
print(f"第一列前3行：{fixed_row_names}")
print(f"总行数：{len(csv_row_names)}")