
from neo4j import GraphDatabase
import Documents, pickle
import os
from pathlib import Path

def write_lines(lines: list[str], file_name: str = "text.txt"):
    """写入当前脚本目录下的 data/SA-Graph/file_name"""
    # 当前脚本所在目录
    base = Path(__file__).parent
    target = base / "datas" / "SA-Graph" / file_name
    target.parent.mkdir(parents=True, exist_ok=True)   # 自动建目录
    target.write_text("\n".join(lines), encoding="utf-8")
    print(f"已写入 {target.resolve()}")


# ========== 连接信息 ==========
URI      = "bolt://124.71.108.141:7687"
USER     = "neo4j"
PASSWORD = "jiafei123"

driver = GraphDatabase.driver(URI, auth=(USER, PASSWORD))

# ========== Cypher：根到叶子的完整路径 ==========
QUERY = """
MATCH path = (root:Func {name: $rootName})-[:CALL*..]->(leaf:Func)
WHERE NOT (leaf)-[:CALL]->()
RETURN [n IN nodes(path) | n.name]               AS names,
       [n IN nodes(path) | n.addr]               AS addrs,
       [r IN relationships(path) | r.call_asm_single] AS bls,
       [r IN relationships(path) | r.asm]            AS asm_ctx
"""

# ========== 核心：拼接成指定格式 ==========
def get_all_paths(root_name: str) -> list[str]:
    with driver.session() as sess:
        records = sess.run(QUERY, rootName=root_name)
        paths = []
        for rec in records:
            names   = rec["names"]      # List[str]
            addrs   = rec["addrs"]
            bls     = rec["bls"]        # List[str]
            asm_ctx = rec["asm_ctx"]    # List[str]
            path_parts = []
            for i in range(len(names) - 1):
                caller = names[i]
                callee = names[i + 1]
                bl_single = bls[i].strip()
                ctx_single = asm_ctx[i].strip()
                path_parts.append(
                    f'{caller}(0x{addrs[i]:x}) \n<<<跳转指令: {bl_single},跳转指令上下文: {ctx_single}>>>\n'
                )
            # 最后叶子函数
            path_parts.append(f'{names[-1]}(0x{addrs[-1]:x})')
            paths.append("  ".join(path_parts))
        return paths

# ========== 运行 & 打印 ==========
if __name__ == "__main__":
    missAPIs = []   
    with open('missapi_list.pkl', 'rb') as f:
        missAPIs = pickle.load(f)                 #加载已经缺失的API列表
    
    datas = [v for v in vars(Documents).values() if isinstance(v, dict)]
    for data in datas[1:]:
        for api in data["APIs"]:
            #storeSystemCallCFG(api["api_name"])
            #dealList = []
            if api["api_name"] not in missAPIs:  #存在这个API
                paths = get_all_paths(api["api_name"] ) 
                #paths = get_all_paths()
                print(f"共 {len(paths)} 条完整路径：\n")
                #dealList.append(f"共 {len(paths)} 条完整路径：\n")
                for idx, p in enumerate(paths, 1):
                    print(f"########第{idx:03d} 条路径:########\n{p}")
                    #dealList.append(f"########第{idx:03d} 条路径:########\n{p}")
                    write_lines([p,],api["api_name"] + f"_{idx:03d}"  + ".txt") 

driver.close()