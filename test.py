import random  # 导入随机数模块
# 生成1-5之间的随机整数
sum1 = 0
for i in range(244):
    random_int = random.randint(1, 5)
    sum1 = sum1 + 10 + random_int

print(sum1)
