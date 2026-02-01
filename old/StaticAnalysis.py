#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
把调用树 + 分支指令（含完整可读条件）一次性写进 Neo4j
"""
import angr
import pickle
import os
from collections import deque
from neo4j import GraphDatabase, basic_auth
import Documents  # 你的 API 列表

# ---------------- 配置 ----------------
NEO4J_URI = "bolt://124.71.108.141:7687"
NEO4J_USER = "neo4j"
NEO4J_PASS = "jiafei123"
driver = GraphDatabase.driver(NEO4J_URI, auth=basic_auth(NEO4J_USER, NEO4J_PASS))

ELF_PATH = r"D:\my1\out\realview-pbx-a9\Huawei_LiteOS.elf"

# ---------------- 工具函数 ----------------
def addr2name(addr, cfg):
    if addr not in addr2name.cache:
        f = cfg.kb.functions.function(addr=addr)
        addr2name.cache[addr] = f.name if f else f"sub_{addr:x}"
    return addr2name.cache[addr]
addr2name.cache = {}

def guard_to_bytes(g):
    return pickle.dumps(g) if g is not None else b''

def full_guard_str(guard):
    """
    把 Claripy Bool 表达式递归展开成一行可读字符串
    例：t39  →  (r0 == 0)
    """
    if not hasattr(guard, 'shallow_repr'):
        return str(guard)
    s = guard.shallow_repr()
    for child in guard.args:
        child_str = full_guard_str(child)
        s = s.replace(child.shallow_repr(), child_str)
    return s

# ---------------- 核心：收集分支 ----------------
def collect_branches(func_addr, cfg, proj):
    branches = []
    func = cfg.kb.functions.function(addr=func_addr)
    if not func:
        return branches

    for node in func.nodes:
        try:
            block = proj.factory.block(node.addr, size=node.size)
            if not block.capstone.insns:
                continue
            last_insn = block.capstone.insns[-1]
            if not last_insn.insn.mnemonic.startswith('b'):
                continue

            vex = block.vex
            for stmt in vex.statements:
                if stmt.tag != 'Ist_Exit':
                    continue
                dst = stmt.dst.value
                guard = stmt.guard
                if guard is None:
                    continue
                branches.append({
                    'src': node.addr,
                    'dst': dst,
                    'asm': f"{last_insn.insn.mnemonic} {last_insn.insn.op_str}",
                    'guard_bytes': guard_to_bytes(guard),
                    'guard_str': full_guard_str(guard)  # <-- 关键
                })
                break
        except Exception:
            continue
    return branches

# ---------------- 写库 ----------------
def write_whole_tree(tree, cfg, proj):
    with driver.session() as s:
        # 1. 函数节点
        for caller in tree:
            s.run("MERGE (n:Func {addr: $addr}) ON CREATE SET n.name = $name",
                  addr=caller, name=addr2name(caller, cfg))

        # 2. CALL 关系
        for caller, callees in tree.items():
            for callee in callees:
                s.run("MERGE (m:Func {addr: $addr}) ON CREATE SET m.name = $name",
                      addr=callee, name=addr2name(callee, cfg))
                s.run("MATCH (a:Func {addr: $ca}) MATCH (b:Func {addr: $ce}) "
                      "MERGE (a)-[:CALL]->(b)", ca=caller, ce=callee)

        # 3. BRANCH 关系（双字段）
        for caller in tree:
            brs = collect_branches(caller, cfg, proj)
            for b in brs:
                s.run("MERGE (f:Func {addr: $dst}) ON CREATE SET f.name = $n",
                      dst=b['dst'], n=addr2name(b['dst'], cfg))
                s.run("""
                    MATCH (src:Func {addr: $s})
                    MATCH (dst:Func {addr: $d})
                    MERGE (src)-[r:BRANCH {
                        src_addr: $s_a,
                        dst_addr: $d_a,
                        asm: $asm,
                        guard_bytes: $gb,
                        guard_str: $gs
                    }]->(dst)
                """, s=caller, d=b['dst'],
                     s_a=b['src'], d_a=b['dst'],
                     asm=b['asm'],
                     gb=b['guard_bytes'],
                     gs=b['guard_str'])

        call_cnt = sum(len(v) for v in tree.values())
        branch_cnt = sum(len(collect_branches(f, cfg, proj)) for f in tree)
        print(f"[+] 写入完成：{call_cnt} 条 CALL 边，{branch_cnt} 条 BRANCH 边（含可读表达式）")

# ---------------- 其余函数保持原样 ----------------
def print_tree(root_addr, cfg, tree):
    stack = [(root_addr, 0)]
    visited = set()
    while stack:
        addr, depth = stack.pop()
        if addr in visited:
            continue
        visited.add(addr)
        name = addr2name(addr, cfg)
        indent = '  ' * depth
        print(f"{indent}{name} (0x{addr:x})")
        for child in reversed(tree.get(addr, [])):
            stack.append((child, depth + 1))

def storeSystemCallCFG(target):
    print(f"\n>>> 正在处理 API：{target}")
    proj = angr.Project(ELF_PATH, load_options={'auto_load_libs': False})
    cfg = proj.analyses.CFGFast(data_references=True)
    root = cfg.kb.functions.function(name=target)
    if root is None:
        print(f"[!] 找不到函数：{target}")
        missAPIs.append(target)
        return

    tree = {}
    visited = set()
    queue = deque([root.addr])
    while queue:
        caller = queue.popleft()
        if caller in visited:
            continue
        visited.add(caller)
        succs = [s for s in cfg.kb.functions.callgraph.successors(caller) if s != caller]
        tree[caller] = succs
        for s in succs:
            if s not in visited:
                queue.append(s)

    print_tree(root.addr, cfg, tree)
    write_whole_tree(tree, cfg, proj)

# ---------------- 批量入口 ----------------
missAPIs = []

def main():
    datas = [v for v in vars(Documents).values() if isinstance(v, dict)]
    for data in datas[1:]:
        for api in data["APIs"]:
            storeSystemCallCFG(api["api_name"])

    with open('missapi_list.pkl', 'wb') as f:
        pickle.dump(missAPIs, f)
    print("\n缺失 API 列表：", missAPIs)
    driver.close()

if __name__ == "__main__":
    main()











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