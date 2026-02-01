#!/usr/bin/env python3
import xmltodict
import json
import chardet  # 用于自动检测文件编码

# 第一步：自动检测XML文件的编码
with open('err.xml', 'rb') as f:
    raw_data = f.read()
    result = chardet.detect(raw_data)
    encoding = result['encoding']
    confidence = result['confidence']
    print(f"检测到文件编码：{encoding}（置信度：{confidence:.2f}）")

# 第二步：用检测到的编码读取XML文件
with open('err.xml', 'r', encoding=encoding, errors='ignore') as xml_file:
    xml_content = xml_file.read()

# 第三步：XML转字典
dict_data = xmltodict.parse(xml_content)

# 第四步：字典转JSON（修正文件名不一致问题）
output_file = 'output.json'
with open(output_file, 'w', encoding='utf-8') as json_file:
    json.dump(dict_data, json_file, indent=4, ensure_ascii=False)

print(f"Conversion complete. Output saved to '{output_file}'.")