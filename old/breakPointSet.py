#!/usr/bin/env python3
import re, sys, time,pexpect

from pexpect.popen_spawn import PopenSpawn   # Windows 必备

REMOTE = 'localhost:1234'
ELF    = r'D:/my1/out/realview-pbx-a9/Huawei_LiteOS.elf'

def peek_and_expect(gdb, pattern_list, timeout):
    """
    先打印原始输出，再 expect；
    返回 (idx, match_object, text_before_match)
    """
    # 1. 把缓冲区里已有内容全读出来
    try:
        raw = gdb.read_nonblocking(size=65536, timeout=10)
        print('<<<<<< 原始 GDB 输出 >>>>>>')
        print(raw.decode(errors='ignore'), end='')
        print('<<<<<<<<<<<<<<<<<<<<<<<<<<<')
    except Exception:
        pass

    # 2. 正常 expect
    idx = gdb.expect(pattern_list, timeout=timeout)
    return idx, gdb.match, gdb.before

def gdb_cmd(gdb, c, wait_prompt=True, to=10):
    """发命令，可选是否立即等待 (gdb) 提示符"""
    if gdb.proc.poll() is not None:
        return ""
    gdb.sendline(c)
    if not wait_prompt:
        return ""
    try:
        gdb.expect(r'\(gdb\)', timeout=to)
        return gdb.before
    except pexpect.TIMEOUT:
        return ""

def set_breakpoints_and_run(file_name: str, line_range: str, timeout=30):
    start, end = map(int, line_range.split('-'))
    bp_cmds = [f'break {file_name}:{ln}' for ln in range(start, end+1)]
    all_bp  = set(range(1, len(bp_cmds)+1))
    hit_bp  = set()
    ret_set  = set()

    gdb = PopenSpawn(['arm-none-eabi-gdb.exe', '-q', ELF], encoding='utf-8')
    gdb.expect(r'\(gdb\)')

    gdb_cmd(gdb, 'set confirm off')
    gdb_cmd(gdb, 'set print elements 0')
    gdb_cmd(gdb, 'set architecture arm')
    gdb_cmd(gdb, f'target remote {REMOTE}')

    for c in bp_cmds:
        gdb_cmd(gdb, c)

    # 第一次运行
    gdb_cmd(gdb, 'continue', wait_prompt=False)

    pattern = [r'Thread \d+ hit Breakpoint (\d+).* at (.+):(\d+)',
               r'Cannot insert breakpoint',
               r'Program received signal',
               pexpect.TIMEOUT]
    
    last_cnt = 0
    history = []  # 保存最近三次的集合状态
    while True:
        try:
            idx = gdb.expect(pattern, timeout=timeout)
            if idx == 0:
                bp_num, fname, line = gdb.match.group(1, 2, 3)
                hit_bp.add(int(bp_num))
                ret_set.add((int(bp_num),fname,int(line)))
                print(f'[+] 命中断点 {bp_num}  {fname}:{line}  (累计 {len(hit_bp)}/{len(all_bp)})')
                history.append(frozenset(ret_set))
                if len(history) > 3:
                    history.pop(0)
                if len(history) == 3 and history[0] == history[1] == history[2]:
                    print(f"连续三次集合状态相同，程序结束。最终集合: {ret_set}")
                    break

            elif idx in (1, 2):
                print('[-] 调试异常，提前结束')
                break
            else:                       # TIMEOUT
                print('[-] 超时：无新断点触发')
                break

            if hit_bp == all_bp:
                print('[*] 全部断点已命中，结束')
                break
            #if len(hit_bp) == last_cnt:
            #    print('[*] 无新增断')
            #    break
            last_cnt = len(hit_bp)

            # 继续运行，不等提示符
            gdb_cmd(gdb, 'continue', wait_prompt=False)

        except Exception as e:
            print('异常:', e)
            break
    gdb.sendline('detach')
    gdb.sendline('quit')
    print('[*] gdb 已正常退出')
if __name__ == '__main__':
    set_breakpoints_and_run("my_fuzz.c", "63-102")