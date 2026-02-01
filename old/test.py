import clang.cindex

index = clang.cindex.Index.create()
tu = index.parse(r'D:\my1\components\connectivity\mqtt\MQTTPacket\src\MQTTConnectServer.c')
for node in tu.cursor.get_children():
    print(node.spelling, node.kind)
