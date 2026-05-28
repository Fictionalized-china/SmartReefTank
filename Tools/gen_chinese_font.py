"""
中文字库生成器
生成 16x16 点阵字库 C 数组
输出到 BSP/lcd/lcd_chinese.c
"""
from PIL import Image, ImageFont, ImageDraw
import os

# ---- 所有需要的汉字（去重）----
CHARS = (
    "智能海缸温度pH值位灯光加热补水菜单设置自动手动正常缺水开关选择页面传感器详情关于返回模式控制功能"
    "定时继电测试校准报警配置恢付出厂目标保存上下确认进入调整翻转注意提示主闪存版本构建时钟感"
    "质评分最高低记录中"
)
chars_unique = "".join(sorted(set(CHARS), key=lambda c: CHARS.index(c)))

# ---- 配置 ----
FONT_SIZE = 16
FONT_PATH = "C:/Windows/Fonts/simsun.ttc"  # Windows 宋体
if not os.path.exists(FONT_PATH):
    # 备用字体
    for p in ["C:/Windows/Fonts/msyh.ttc", "C:/Windows/Fonts/simhei.ttf"]:
        if os.path.exists(p):
            FONT_PATH = p
            break

print(f"字体: {FONT_PATH}")
print(f"字符数: {len(chars_unique)}")

font = ImageFont.truetype(FONT_PATH, FONT_SIZE)

# 存储所有位图
bitmaps = []
char_map = {}

for idx, ch in enumerate(chars_unique):
    # 创建图像画布
    img = Image.new("1", (FONT_SIZE, FONT_SIZE), 0)
    draw = ImageDraw.Draw(img)
    draw.text((0, 0), ch, font=font, fill=1)

    # 提取位图数据 (16 行 × 2 列 = 32 字节)
    rows = []
    for y in range(FONT_SIZE):
        row = 0
        for x in range(FONT_SIZE):
            if img.getpixel((x, y)):
                row |= (0x80 >> (x % 8))
            if (x % 8) == 7:
                rows.append(row)
                row = 0

    bitmaps.append(rows)
    char_map[ch] = idx

# ---- 输出 C 文件 ----
out_path = os.path.join(
    os.path.dirname(os.path.abspath(__file__)),
    "..", "BSP", "lcd", "lcd_chinese_data.c"
)

with open(out_path, "w", encoding="utf-8") as f:
    f.write('/* Auto-generated Chinese font 16x16 */\n')
    f.write(f'/* Chars: {len(chars_unique)} */\n')
    f.write('#include "lcd_chinese.h"\n\n')

    # 字符码表
    f.write(f'const uint16_t g_ChineseCodes[{len(chars_unique)}] = {{\n')
    for i, ch in enumerate(chars_unique):
        f.write(f"    0x{ord(ch):04X},  /* '{ch}' */\n")
    f.write('};\n\n')

    # 位图数据 (每字符 32 字节)
    f.write(f'const uint8_t g_ChineseBitmap[{len(chars_unique)}][32] = {{\n')
    for i, (ch, bmp) in enumerate(zip(chars_unique, bitmaps)):
        f.write(f"    /* [{i:3d}] '{ch}' */ {{")
        hex_str = ", ".join(f"0x{b:02X}" for b in bmp)
        f.write(hex_str)
        f.write("},\n")
    f.write('};\n\n')

    # 字符总数
    f.write(f'const uint8_t g_ChineseCount = {len(chars_unique)};\n')

print(f"生成: {out_path}")
print(f"共 {len(chars_unique)} 个汉字，{(len(chars_unique) * 32) / 1024:.1f} KB")

# ---- 输出字符索引表（方便手动查询）----
print("\n字符 → 索引映射:")
for i, ch in enumerate(chars_unique):
    print(f"  {i:3d}: '{ch}' (0x{ord(ch):04X})")
