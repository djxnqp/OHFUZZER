import Documents, pickle
import os
from pathlib import Path
from typing import List

def files_with_prefix(dir_path: str, prefix: str) -> List[Path]:
    """
    返回 dir_path 下所有以 prefix 开头的文件路径（含子目录）
    例: files_with_prefix(r"datas\SA-Graph", "LOS_CurrNanosec")
    """
    folder = Path(dir_path)
    # 如果只要当前目录，把 rglob 换成 glob
    return [p for p in folder.rglob(f"{prefix}*") if p.is_file()]

def write_lines(lines: list[str], file_name: str = "text.txt"):
    """写入当前脚本目录下的 data/SA-Prompts/file_name"""
    # 当前脚本所在目录
    base = Path(__file__).parent
    target = base / "datas" / "SA-Prompts" / file_name
    target.parent.mkdir(parents=True, exist_ok=True)   # 自动建目录
    target.write_text("\n".join(lines), encoding="utf-8")
    print(f"已写入 {target.resolve()}")



if __name__ == "__main__":
    missAPIs = []   
    with open('missapi_list.pkl', 'rb') as f:
        missAPIs = pickle.load(f)                 #加载已经缺失的API列表
    datas = [v for v in vars(Documents).values() if isinstance(v, dict)]
    for data in datas[1:]:
        for api in data["APIs"]:
            if api["api_name"] not in missAPIs:    #存在这个API
                API_TARGET = api["api_name"] 
                paths = files_with_prefix(r"datas\SA-Graph", API_TARGET + "_")
                for path in paths:
                    file_path = Path(path)
                    content = file_path.read_text(encoding="utf-8")
                    file_name =  file_path.stem + "_prompt" + ".txt"  
                    promptStr = f'''你是一个LiteOS模糊测试驱动生成专家，现在需要测试{API_TARGET}接口，你能够根据相关文档生成能直接运行在LiteOS上的C语言代码，生成的模糊测试驱动尽可能覆盖更多的路径以尽可能的发现潜在漏洞。相关文档定义如下:
[使用场景]
{data["usage_scenario"]}
[注意事项]
{data["announcements"]}
[参考API]
{data["APIs"]}
[开发步骤]
{data["development_process"]}
[示例代码]
{data["examples"]}
[此API函数调用图的其中一条路径描述]
注:1.<<<函数调用关系描述>>>  2.(地址)
{content}
                '''

                    write_lines([promptStr,],file_name);
                    


               

