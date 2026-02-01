#D:\my1\out\realview-pbx-a9\Huawei_LiteOS.elf
import angr
from collections import deque
from neo4j import GraphDatabase, basic_auth  # 1.7.x driver
import Documents  
import pickle

NEO4J_URI = "bolt://124.71.108.141:7687"
NEO4J_USER = "neo4j"
NEO4J_PASS = "jiafei123"

driver = GraphDatabase.driver(NEO4J_URI,
                              auth=basic_auth(NEO4J_USER, NEO4J_PASS))


missAPIs = []

def addr2name(addr,cfg):
    """地址→函数名（缓存到本地 dict，避免反复查 CFG）"""
    if addr not in addr2name.cache:
        f = cfg.kb.functions.function(addr=addr)
        addr2name.cache[addr] = f.name if f else "sub_{:x}".format(addr)
    return addr2name.cache[addr]
addr2name.cache = {}

def write_whole_tree(tree,cfg):
    """把 tree 一次性写入 Neo4j 3.3-"""
    with driver.session() as s:
        # 1) 清空旧图（可选）
        #s.run("MATCH (n) DETACH DELETE n")

        # 2) 创建所有节点（MERGE 保证唯一）
        for caller in tree:
            s.run("MERGE (n:Func {addr: $addr}) "
                  "ON CREATE SET n.name = $name",
                  addr=caller, name=addr2name(caller,cfg))

        # 3) 创建所有 CALL 关系
        for caller, callees in tree.items():
            for callee in callees:
                # 先保证子节点存在
                s.run("MERGE (m:Func {addr: $addr}) "
                      "ON CREATE SET m.name = $name",
                      addr=callee, name=addr2name(callee,cfg))
                # 再创建单向边
                s.run("MATCH (caller:Func {addr: $ca}) "
                      "MATCH (callee:Func {addr: $ce}) "
                      "MERGE (caller)-[:CALL]->(callee)",
                      ca=caller, ce=callee)
        print("[+] 写入完成，共 {} 条边".format(sum(len(v) for v in tree.values())))

# 4. 打印树（按层缩进，方便肉眼检查）
def print_tree(root_addr,cfg,tree):
    """
    非递归深度优先打印调用树
    栈元素：(addr, depth)
    """
    stack = [(root_addr, 0)]
    visited_in_stack = set()      # 防止同一分支重复展开

    while stack:
        addr, depth = stack.pop()
        if addr in visited_in_stack:          # 遇到环直接跳过
            continue
        visited_in_stack.add(addr)

        func = cfg.kb.functions.function(addr=addr)
        name = func.name if func else f'sub_{addr:x}'
        indent = '  ' * depth
        print(f'{indent}{name} (0x{addr:x})')

        # 把子节点倒序压栈，保证打印顺序仍是正序
        for child in reversed(tree.get(addr, [])):
            stack.append((child, depth + 1))


def storeSystemCallCFG(target):
    global missAPIs
    # 1. 加载二进制
    proj = angr.Project(r"D:\my1\out\realview-pbx-a9\Huawei_LiteOS.elf",
                        load_options={'auto_load_libs': False})
    cfg = proj.analyses.CFGFast(data_references=True)

    # 2. 拿到目标函数
    root = cfg.kb.functions.function(name=target)
    if root is None:
        print(f'[!] 找不到函数：{target}')
        missAPIs.append(target)
        #exit()
        return

    # 3. BFS 展开调用树，直到叶子
    tree = {}          # 父 -> [子1, 子2, ...]
    visited = set()    # 避免循环调用导致的死循环
    queue = deque([root.addr])

    while queue:
        caller_addr = queue.popleft()
        if caller_addr in visited:
            continue
        visited.add(caller_addr)

        # 当前函数所有直接调用
        succs = list(cfg.kb.functions.callgraph.successors(caller_addr))
        # 去掉自己调自己的尾递归
        succs = [s for s in succs if s != caller_addr]
        tree[caller_addr] = succs

        # 继续往下走
        for s in succs:
            if s not in visited:
                queue.append(s)
    print(f'调用树（从 {target} 到叶子）：')
    print_tree(root.addr,cfg,tree)
    write_whole_tree(tree,cfg)
   


datas = [v for v in vars(Documents).values() if isinstance(v, dict)]
#print(datas[1])
for data in datas[1:]:
    apis = data["APIs"]
    for api in apis:
        target = api["api_name"]
        storeSystemCallCFG(target)

driver.close()

with open('missapi_list.pkl', 'wb') as f:
    pickle.dump(missAPIs, f)

with open('missapi_list.pkl', 'rb') as f:
    lst_loaded = pickle.load(f)

print(lst_loaded)      













#python 读取信息
# from neo4j import GraphDatabase, basic_auth
# # 连接信息（与你写入时一致）
# NEO4J_URI = "bolt://124.71.108.141:7687"
# NEO4J_USER = "neo4j"
# NEO4J_PASS = "jiafei123"

# driver = GraphDatabase.driver(NEO4J_URI,
#                               auth=basic_auth(NEO4J_USER, NEO4J_PASS))

# def query_call_chains():
#     """
#     查询从 LOS_TaskCreateOnly 到所有叶子节点的完整调用链
#     返回 List[List[节点名字]]，每条链按根→叶顺序
#     """
#     with driver.session() as s:
#         # 与浏览器里那条语句等价，但把路径拆成节点集合
#         result = s.run(
#             """
#             MATCH p=(root:Func {name:"LOS_TaskCreateOnly"})-[:CALL*]->(leaf)
#             WHERE NOT (leaf)-[:CALL]->()
#             RETURN [n in nodes(p) | n.name] AS chain
#             """
#         )
#         chains = [record["chain"] for record in result]
#         return chains

# def print_chains(chains):
#     for idx, c in enumerate(chains, 1):
#         print(f"Chain {idx}: " + " -> ".join(c))

# if __name__ == "__main__":
#     chains = query_call_chains()
#     print(f"共找到 {len(chains)} 条调用链")
#     print_chains(chains)

# driver.close()