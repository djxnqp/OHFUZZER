import os,re,time
from openai import OpenAI
import requests
import json,time
import tempfile
import subprocess
import os
from pathlib import Path

def save_c_file(file_name: str, c_str: str, root_dir: str = r"datas\DG-Qwen32b") -> Path:
    root = Path(root_dir)
    root.mkdir(parents=True, exist_ok=True)          # 自动建目录
    if not file_name.endswith(".c"):
        file_name += ".c"
    file_path = root / file_name
    file_path.write_text(c_str, encoding="utf-8")
    return file_path

def Qwen3Request(prompt):
    num1 = 0;
    while True:
        try:
            client = OpenAI(
                api_key = "sk-mh8uQAAl6ipWUkrN9DZ1ull4iI4ppt8GstgkNUFRwg34dmYq",
                base_url = "https://api.suanli.cn/v1"
            )

            # Non-streaming:
            print("----- standard request -----")
            completion = client.chat.completions.create(
                model = "Qwen3-32B",  # your model endpoint ID
                messages = [
                    {"role": "system", "content": "您是LiteOS模糊测试驱动生成方面的专家，能够根据用户提供的信息生成相应的模糊测试驱动"},
                    {"role": "user", "content": prompt},
                ],
            )
            return completion.choices[0].message.content;
        except:
            num1 = num1 + 1
            if(num1 > 10):
                return None;
            print("获取msg异常")
            time.sleep(0.1)
            continue
#提取 c 代码
def extract_c_code(text):
    # 使用正则表达式匹配 ``` 包裹的内容，忽略代码语言标识
    pattern = r"```(?:\w+\n)?(.*?)```"
    code_blocks = re.findall(pattern, text, re.DOTALL)
    return code_blocks


folder = Path(r"datas\SA-Prompts")
for file_path in folder.iterdir():
    if file_path.is_file():
        content = file_path.read_text(encoding="utf-8")
        a = Qwen3Request(content)
        codes = extract_c_code(a)
        if len(codes) > 0:
            print(codes[0])
            save_c_file(file_path.stem,codes[0]);


