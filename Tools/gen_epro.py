"""
Generate epro for LCEDA Pro - corrected format
"""
import zipfile, json, os, io

pcb_json_path = r"D:\HUTAO\Project\2026\STM32\SmartReefTank\Project\SmartReefTank\Hardware\PCB\SmartReefTank_PCB.json"
epro_path = r"D:\HUTAO\Project\2026\STM32\SmartReefTank\Project\SmartReefTank\Hardware\PCB\SmartReefTank.epro"

with open(pcb_json_path, "r", encoding="utf-8") as f:
    pcb_data = json.load(f)

# Fix pcb data: add docType header if missing
pcb_data["head"]["docType"] = "3"
pcb_data["head"]["c_para"] = pcb_data["head"].get("c_para", {})
pcb_data["head"]["xF"] = "mm"

# Project metadata for LCEDA Pro
checklist = [
    {"name": "DRC检查", "status": False, "color": "#FF0000"},
    {"name": "网络检查", "status": False, "color": "#FF0000"},
    {"name": "间距检查", "status": False, "color": "#FF0000"},
    {"name": "丝印检查", "status": False, "color": "#FF0000"},
    {"name": "封装检查", "status": False, "color": "#FF0000"},
]

project_json = {
    "docType": "5",
    "canvas": "CA",
    "name": "SmartReefTank",
    "head": {
        "c_para": {
            "checkList": checklist,
            "BOM": [],
            "prefer": {
                "unit": "mm",
                "gridSize": 2.54,
                "gridType": "line",
                "showGrid": 1
            }
        },
        "xF": "mm",
        "thumb": ""
    },
    "files": {
        "Schematic": {"list": []},
        "PCB": {"list": [
            {"name": "SmartReefTank_PCB", "fileName": "board",
             "head": pcb_data["head"].get("head", {})}
        ]}
    },
    "description": "Smart Reef Tank PCB v3.0 - 99x99mm 2-layer",
    "version": "v6.5.1"
}

# Write epro zip
with zipfile.ZipFile(epro_path, "w", zipfile.ZIP_DEFLATED) as zf:
    zf.writestr("project.json", json.dumps(project_json, ensure_ascii=False, indent=2))

    # Board file goes in board subfolder
    board_data = json.dumps(pcb_data, ensure_ascii=False, indent=2)
    zf.writestr("board", board_data)

print(f"epro generated: {epro_path}")
print(f"Size: {os.path.getsize(epro_path)} bytes")
print()
print("=== 使用步骤 ===")
print("1. 打开 嘉立创EDA专业版")
print("2. 文件 → 打开 → 浏览")
print("3. 右下角文件类型选「所有文件(*.*)」")
print("4. 选择 SmartReefTank.epro")
print()
print("=== 如果仍然失败, 用 JSON 导入 ===")
print("1. 打开 嘉立创EDA专业版")
print("2. 文件 → 新建 → PCB")
print("3. 文件 → 导入 → JSON")
print("4. 选择 Hardware/PCB/SmartReefTank_PCB.json")
