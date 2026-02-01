import Documents, pickle
import os
from pathlib import Path
import json

def dump_dicts(data_dict: dict[str, dict], out_dir: str = "datas/SA-Documents"):
    root = Path(out_dir)
    root.mkdir(parents=True, exist_ok=True)
    for var_name, var_value in data_dict.items():
        print(var_value)
        file_path = root / f"{var_name}.json"
        file_path.write_text(
            str(var_value),
            encoding="utf-8"
            #indent = 4
        )
    print(f"已写入 {len(data_dict)} 个文件到 {root.resolve()}")

missAPIs = []   
with open('missapi_list.pkl', 'rb') as f:
    missAPIs = pickle.load(f)                 #加载已经缺失的API列表

data_dict: dict[str, dict] = {
    name: obj
    for name, obj in vars(Documents).items()
    if isinstance(obj, dict)
}

dump_dicts(data_dict)