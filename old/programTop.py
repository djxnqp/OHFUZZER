import win32gui
import win32con
import win32api
import time
import sys
import ctypes
from ctypes import windll, byref, c_ulong

# 检查并请求管理员权限
def is_admin():
    try:
        return windll.shell32.IsUserAnAdmin()
    except:
        return False

def run_as_admin():
    windll.shell32.ShellExecuteW(
        None, "runas", sys.executable, " ".join(sys.argv), None, 1
    )

# 获取系统错误码
def get_last_error():
    error_code = windll.kernel32.GetLastError()
    if error_code == 0:
        return "无错误"
    try:
        buf = ctypes.create_unicode_buffer(256)
        windll.kernel32.FormatMessageW(
            win32con.FORMAT_MESSAGE_FROM_SYSTEM | win32con.FORMAT_MESSAGE_IGNORE_INSERTS,
            None, error_code, 0, buf, 256, None
        )
        return f"错误码 {error_code}：{buf.value.strip()}"
    except:
        return f"错误码 {error_code}（无详细描述）"

def find_sogou_browser():
    """超级兼容的窗口查找：模糊匹配+调试输出"""
    candidate_windows = []  # 存储所有候选窗口（用于调试）
    target_keywords = ["Sogou", "搜狗"]  # 模糊匹配关键词
    #target_keywords = ["Code", "Visual Studio Code"]  # 模糊匹配关键词
    
    def enum_windows_callback(hwnd, extra):
        # 核心：只要求窗口可见（取消其他严格限制）
        if win32gui.IsWindowVisible(hwnd):
            window_title = win32gui.GetWindowText(hwnd) or "（无标题）"
            window_class = win32gui.GetClassName(hwnd)
            parent_hwnd = win32gui.GetParent(hwnd)
            
            # 模糊匹配：类名或标题包含任一关键词
            match = any(keyword in window_title or keyword in window_class for keyword in target_keywords)
            if match:
                # 记录窗口信息（句柄、标题、类名、父句柄）
                candidate_windows.append({
                    "hwnd": hwnd,
                    "title": window_title,
                    "class": window_class,
                    "parent_hwnd": parent_hwnd
                })
        return True  # 必须返回True，否则会终止枚举
    
    # 枚举所有顶层窗口（包括子窗口，但通过IsWindowVisible过滤）
    win32gui.EnumWindows(enum_windows_callback, None)
    
    # 调试输出：显示所有找到的候选窗口
    print(f"\n🔍 调试：找到 {len(candidate_windows)} 个候选窗口：")
    for i, win_info in enumerate(candidate_windows, 1):
        print(f"  候选{i}：句柄={win_info['hwnd']} | 标题={win_info['title']} | 类名={win_info['class']} | 父句柄={win_info['parent_hwnd']}")
    
    if not candidate_windows:
        return None
    
    # 优先选择：最顶层的窗口（避免后台窗口）
    def get_window_z_order(hwnd):
        """获取窗口的Z序（层级，值越小越靠上）"""
        return win32gui.GetWindow(hwnd, win32con.GW_HWNDPREV)
    
    # 按Z序排序，取最顶层的窗口（第一个元素）
    candidate_windows.sort(key=lambda x: get_window_z_order(x["hwnd"]) or 0)
    target_win = candidate_windows[0]
    return target_win["hwnd"], target_win["title"], target_win["class"]

def set_always_on_top(hwnd, enable=True):
    if not hwnd:
        return False, "窗口句柄为空"
    
    try:
        windll.kernel32.SetLastError(0)
        # 强制设置：添加SWP_NOOWNERZORDER确保层级生效
        win32gui.SetWindowPos(
            hwnd,
            win32con.HWND_TOPMOST if enable else win32con.HWND_NOTOPMOST,
            0, 0, 0, 0,
            win32con.SWP_NOMOVE | win32con.SWP_NOSIZE | win32con.SWP_NOACTIVATE | win32con.SWP_NOOWNERZORDER
        )
        error_info = get_last_error()
        return True, f"操作成功（{error_info}）"
    except Exception as e:
        error_info = get_last_error()
        return False, f"API调用异常：{str(e)} | {error_info}"

def is_window_valid(hwnd):
    return (
        hwnd is not None 
        and win32gui.IsWindow(hwnd) 
        and win32gui.IsWindowVisible(hwnd)
    )

def main():
    # 检查管理员权限
    if not is_admin():
        print("⚠️ 当前未以管理员身份运行，窗口置顶可能失败！")
        print("是否需要重新以管理员身份启动脚本？（y/n）")
        choice = input().strip().lower()
        if choice == "y":
            run_as_admin()
            sys.exit(0)
        else:
            print("⚠️ 继续以普通权限运行，若置顶失败请重试管理员模式")
    
    print("=== 搜狗浏览器置顶工具（超级兼容版）===")
    print("1. 正在查找搜狗浏览器窗口（模糊匹配模式）...")
    
    # 查找窗口（带调试输出）
    result = find_sogou_browser()
    if not result:
        hwnd = None
    else:
        hwnd, window_title, window_class = result
    
    if not hwnd:
        print("\n❌ 错误：未找到任何包含「Sogou」或「搜狗」关键词的可见窗口！")
        print("终极排查步骤：")
        print("  1. 确认搜狗浏览器已启动且窗口完全可见（不要最小化）")
        print("  2. 关闭其他名称含「搜狗」的软件（如搜狗输入法、搜狗壁纸）")
        print("  3. 若浏览器在任务栏显示，右键「最大化」后重试")
        print("  4. 尝试重启搜狗浏览器（可能进程残留导致窗口不可见）")
        input("按Enter退出...")
        sys.exit(1)
    
    print(f"\n✅ 成功匹配目标窗口：")
    print(f"  - 标题：{window_title}")
    print(f"  - 句柄：{hwnd}")
    print(f"  - 类名：{window_class}")
    print("2. 正在设置窗口总在最前...")
    
    # 设置置顶
    success, msg = set_always_on_top(hwnd, enable=True)
    if success:
        print(f"✅ 置顶设置成功！{msg}")
        print("提示：")
        print("  - 打开其他软件（如记事本、微信）测试是否能遮挡浏览器")
        print("  - 脚本运行期间将持续保活置顶状态")
        print("  - 按Ctrl+C退出脚本（自动取消置顶）")
        print("\n按Ctrl+C退出脚本...")
    else:
        print(f"❌ 置顶设置失败！{msg}")
        print("终极解决建议：")
        print("  1. 必须以管理员身份重新运行脚本（最关键）")
        print("  2. 关闭搜狗浏览器「设置→高级→硬件加速」")
        print("  3. 关闭360安全卫士、火绒等安全软件（可能拦截API）")
        print("  4. 重启电脑后重试（清除系统资源占用）")
        input("按Enter退出...")
        sys.exit(1)
    
    # 持续保活
    try:
        while True:
            time.sleep(1)
            if not is_window_valid(hwnd):
                print("\n⚠️  警告：浏览器窗口已关闭/隐藏！")
                print("正在重新查找...")
                result = find_sogou_browser()
                if not result:
                    print("❌ 未找到搜狗浏览器，脚本退出")
                    input("按Enter退出...")
                    sys.exit(1)
                hwnd, new_title, new_cls = result
                print(f"✅ 重新匹配窗口：{new_title}")
                set_always_on_top(hwnd, enable=True)
    except KeyboardInterrupt:
        print("\n\n🛑 正在取消置顶...")
        success, msg = set_always_on_top(hwnd, enable=False)
        print(f"✅ 脚本退出：{'已取消置顶' if success else '取消置顶失败（重启浏览器恢复）'}")

if __name__ == "__main__":
    main()