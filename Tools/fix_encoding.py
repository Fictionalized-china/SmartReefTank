"""中文 UTF-8 → \\xHH 转义转换器 v2"""
import os, re

DIR = r"D:\HUTAO\Project\2026\STM32\SmartReefTank\Project\SmartReefTank"
FILES = [
    "App/ui/home.c",
    "App/ui/sensor.c",
    "App/ui/setting.c",
    "App/ui/about.c",
]

for rel_path in FILES:
    path = os.path.join(DIR, rel_path)
    if not os.path.exists(path):
        continue

    with open(path, 'rb') as f:
        raw = f.read()

    # 逐字节处理：所有 0x80+ 的字节转为字符串中的 \xHH
    # 在字符串外的中文注释也会被转为可读的转义形式
    result = []
    for b in raw:
        if b >= 0x80:
            result.append(f"\\x{b:02X}".encode('ascii'))
        else:
            result.append(bytes([b]))

    out = b''.join(result)

    if out != raw:
        with open(path, 'wb') as f:
            f.write(out)
        print(f"OK: {rel_path}")
    else:
        print(f"--: {rel_path}")
