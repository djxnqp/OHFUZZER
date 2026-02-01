import socket
import threading  # 导入线程模块

HOST = 'localhost'
PORT = 1235
LOGDATA = ""  # 全局变量，用于存储接收的数据


def listen_serial():
    global LOGDATA  # 声明使用全局变量LOGDATA，否则会被视为局部变量
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
            s.connect((HOST, PORT))  # 连接服务器
            print(f"已连接到 {HOST}:{PORT}，开始接收数据...")
            while True:
                data = s.recv(1024)  # 接收数据（最多1024字节）
                if not data:  # 若接收为空，说明连接断开
                    print("连接已断开")
                    break
                # 解码数据并追加到全局变量
                received = data.decode('utf-8', errors='ignore')
                LOGDATA += received
                # 可选：打印实时接收的数据（方便调试）
                # print(f"接收数据：{received}", end='')
    except Exception as e:
        print(f"发生错误：{e}")
if __name__ == "__main__":
    # 创建线程，目标函数为listen_serial
    serial_thread = threading.Thread(target=listen_serial)
    # 设置为守护线程（主线程退出时，子线程自动结束）
    serial_thread.daemon = True
    # 启动线程
    serial_thread.start()
    
    # 主线程保持运行（否则主线程退出后子线程会被终止）
    try:
        while True:
            # 这里可以添加主线程的其他逻辑（例如定时打印LOGDATA）
            # 示例：每5秒打印一次累计接收的长度
            import time
            time.sleep(5)
            print(f"当前累计接收数据长度：{len(LOGDATA)} 字符")
    except KeyboardInterrupt:
        print("程序被手动终止")