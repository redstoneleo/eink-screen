# 墨水屏图片轮播脚本

## 文件说明

### `simple_carousel.py` - 简单轮播
使用本地 `images/product.jpg` 演示不同布局效果（推荐先用这个测试）

**使用方法：**
```bash
# 1. 确保开发板已连接 WiFi 并显示了 http://lilygo.local 地址
# 2. 运行脚本
python scripts/simple_carousel.py
```

**演示布局：**
- 全屏
- 左/右半屏
- 四分屏（左上/右上/左下/右下）
- 居中
- 三分屏（左/中/右）

---

### `image_carousel.py` - 完整轮播
支持本地图片和网络图片，可自定义多张图片和布局

**使用方法：**
```bash
# 1. 安装依赖
pip install requests

# 2. 修改脚本中的 DEVICE_URL（如果 .local 不工作，改用 IP）
# 编辑 image_carousel.py，将 DEVICE_URL 改为实际 IP：
# DEVICE_URL = "http://192.168.1.100/show"

# 3. 运行
python scripts/image_carousel.py
```

**自定义图片：**
编辑 `image_carousel.py` 中的 `IMAGES` 列表：
```python
IMAGES = [
    {
        "url": "images/my_photo.jpg",  # 本地文件
        "x": 0,
        "y": 0,
        "width": 960,
        "height": 540,
        "desc": "我的照片"
    },
    {
        "url": "https://example.com/photo.jpg",  # 网络图片
        "x": 100,
        "y": 50,
        "width": 400,
        "height": 300,
        "desc": "网络图片"
    },
]
```

---

## API 参数说明

### `/show` 接口

**方法 1: POST 二进制数据（推荐）**
```bash
curl -X POST --data-binary @image.jpg \
  "http://lilygo.local/show?x=100&y=50&width=400&height=300"
```

**方法 2: GET 从 SD 卡读取**
```bash
curl "http://lilygo.local/show?path=/image.jpg"
```

**URL 参数：**
- `x`: 显示起始 X 坐标（默认 0）
- `y`: 显示起始 Y 坐标（默认 0）
- `width`: 显示宽度（默认 960）
- `height`: 显示高度（默认 540）

**屏幕规格：**
- 分辨率：960 × 540 像素
- 支持格式：JPEG

---

## 故障排查

### 1. 无法连接到 lilygo.local
```bash
# 方法 A: 查看开发板串口输出，找到实际 IP
# 方法 B: 在路由器管理页面查找设备 IP
# 方法 C: 使用 IP 扫描工具（如 nmap）

# 找到 IP 后，修改脚本中的 DEVICE_URL：
DEVICE_URL = "http://192.168.1.100/show"  # 替换为实际 IP
```

### 2. 图片显示异常
- 确保图片是 JPEG 格式
- 图片不要太大（建议 < 1MB）
- 尺寸参数不要超出屏幕范围（960×540）

### 3. 显示速度慢
- 减小图片文件大小
- 增加 `DELAY_SECONDS` 参数
- 使用有线网络（如果支持）

---

## 高级用法示例

### 多图拼接显示
```python
IMAGES = [
    {"url": "photo1.jpg", "x": 0, "y": 0, "width": 480, "height": 270},
    {"url": "photo2.jpg", "x": 480, "y": 0, "width": 480, "height": 270},
    {"url": "photo3.jpg", "x": 0, "y": 270, "width": 480, "height": 270},
    {"url": "photo4.jpg", "x": 480, "y": 270, "width": 480, "height": 270},
]
# 设置 DELAY_SECONDS = 0.5，快速显示四宫格
```

### 从文件夹批量加载
```python
from pathlib import Path

image_folder = Path("my_photos")
IMAGES = [
    {
        "url": str(img),
        "x": 0, "y": 0,
        "width": 960, "height": 540,
        "desc": img.name
    }
    for img in image_folder.glob("*.jpg")
]
```
